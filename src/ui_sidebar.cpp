#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "imgui.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
const char *kPayloadLibrary = "PDF_LIB";
const char *kPayloadItem = "SETLIST_ITEM";
const char *kPayloadSetlist = "SETLIST";

// Modal requests, consumed by DrawModals() inside the sidebar window.
int g_requestDeleteSetlist = -1;
int g_requestClearSetlist = -1;
int g_requestRenameFolder = -1;
int g_requestDeleteFolder = -1;
// When a folder is created from "Move to > New Folder...", move this setlist in.
int g_pendingMoveSetlist = -1;
// When a setlist is created from a folder's menu, put it in this folder.
std::string g_newSetlistFolder;

char ToLowerAscii(char c)
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool FuzzyMatch(const char *text, const char *query)
{
    if (!query || query[0] == '\0')
        return true;
    if (!text)
        return false;
    while (*text && *query)
    {
        if (ToLowerAscii(*text) == ToLowerAscii(*query))
            query++;
        text++;
    }
    return *query == '\0';
}

ImU32 Col(const ImVec4 &c) { return ImGui::GetColorU32(c); }

/** Small rounded label drawn from the right edge; returns its width. */
float DrawChip(ImDrawList *dl, float rightX, float y, float rowH,
               const char *text, const ImVec4 &color)
{
    const ImVec2 ts = ImGui::CalcTextSize(text);
    const float w = ts.x + 14.0f;
    const float h = ts.y + 4.0f;
    const ImVec2 min(rightX - w, y + (rowH - h) * 0.5f);
    dl->AddRectFilled(min, ImVec2(min.x + w, min.y + h),
                      Col(ImVec4(color.x, color.y, color.z, 0.18f)), h * 0.5f);
    dl->AddText(ImVec2(min.x + 7.0f, min.y + 2.0f), Col(color), text);
    return w;
}

Setlist *SelectedSetlist(AppContext &ctx)
{
    if (ctx.ui.selectedSetlistIndex < 0)
        return nullptr;
    return ctx.setlists.GetSetlist(
        static_cast<size_t>(ctx.ui.selectedSetlistIndex));
}

// -----------------------------------------------------------------------------
// Library tab
// -----------------------------------------------------------------------------

void DrawLibraryTab(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    PdfLibrary &library = ctx.library;
    static char search[128] = "";
    const float h = ImGui::GetFrameHeight();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;

    if (!library.IsLoaded())
    {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const ImVec2 c(p.x + avail.x * 0.5f, p.y + avail.y * 0.32f);
        DrawIcon(dl, Icon::Folder, c, 40.0f, Col(ImVec4(1, 1, 1, 0.25f)));

        const char *title = "No folder open";
        const char *body = "Choose a folder that contains your PDFs.";
        ImVec2 ts = ImGui::CalcTextSize(title);
        dl->AddText(ImVec2(c.x - ts.x * 0.5f, c.y + 34.0f), Col(Theme::Text),
                    title);
        ImVec2 bs = ImGui::CalcTextSize(body);
        dl->AddText(ImVec2(c.x - bs.x * 0.5f, c.y + 34.0f + ts.y + 6.0f),
                    Col(Theme::TextDim), body);
        const float bw = IconLabelButtonWidth("Open Folder");
        ImGui::SetCursorScreenPos(
            ImVec2(c.x - bw * 0.5f, c.y + 34.0f + ts.y + bs.y + 24.0f));
        if (IconLabelButton("##libOpen", Icon::Folder, "Open Folder", true))
            OpenLibraryFolder(ctx);
        return;
    }

    // Header: folder name + one labeled menu button
    const float rowX = ImGui::GetCursorPosX();
    const float rowW = ImGui::GetContentRegionAvail().x;
    const float folderBtnW = IconLabelButtonWidth("Folder");
    const ImVec2 hp = ImGui::GetCursorScreenPos();
    const std::string folder = library.GetFolderName();
    PushTitleFont(1.05f);
    TextClipped(ImGui::GetWindowDrawList(),
                ImVec2(hp.x, hp.y + (h - ImGui::GetTextLineHeight()) * 0.5f),
                rowW - folderBtnW - spacing - 4.0f, Col(Theme::Text),
                folder.c_str());
    PopTitleFont();
    ImGui::SameLine(rowX + rowW - folderBtnW);
    if (IconLabelButton("##libFolder", Icon::Folder, "Folder", false, h))
        ImGui::OpenPopup("##folderMenu");
    if (ImGui::BeginPopup("##folderMenu"))
    {
        if (ImGui::MenuItem("Choose Folder..."))
            OpenLibraryFolder(ctx);
        if (ImGui::MenuItem("Refresh"))
            RefreshLibrary(ctx);
        ImGui::EndPopup();
    }

    ImGui::TextDisabled("%zu PDFs", library.GetFileCount());
    SearchField("##libSearch", "Search PDFs", search, sizeof(search),
                ImGui::GetContentRegionAvail().x);
    ImGui::Spacing();

    const float hintH = ImGui::GetTextLineHeight() + 10.0f;
    ImGui::BeginChild("##libList",
                      ImVec2(0, (std::max)(40.0f, ImGui::GetContentRegionAvail().y - hintH)),
                      ImGuiChildFlags_None);
    const auto &files = library.GetFiles();
    Setlist *target = SelectedSetlist(ctx);
    const bool dragging = ImGui::GetDragDropPayload() != nullptr;
    const float rowH = h * 1.05f;
    bool any = false;

    for (size_t i = 0; i < files.size(); i++)
    {
        const PdfEntry &entry = files[i];
        if (!FuzzyMatch(entry.filename.c_str(), search))
            continue;
        any = true;

        ImGui::PushID(static_cast<int>(i));
        const bool isOpen = ctx.viewer.GetFilepath() == entry.fullPath;
        const ImVec2 rowMin = ImGui::GetCursorScreenPos();
        const float rowW2 = ImGui::GetContentRegionAvail().x;
        const ImVec2 rowMax(rowMin.x + rowW2, rowMin.y + rowH);

        ImGui::SetNextItemAllowOverlap();
        const bool clicked = ImGui::Selectable("##row", isOpen, 0, ImVec2(0, rowH));
        const ImVec2 afterRow = ImGui::GetCursorScreenPos();

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
        {
            const int index = static_cast<int>(i);
            ImGui::SetDragDropPayload(kPayloadLibrary, &index, sizeof(index));
            ImGui::TextUnformatted(DisplayName(entry.filename).c_str());
            ImGui::EndDragDropSource();
        }

        const bool rowHovered = !dragging && ImGui::IsWindowHovered() &&
                                ImGui::IsMouseHoveringRect(rowMin, rowMax);
        const bool showPlus = rowHovered && target;

        const std::string name = DisplayName(entry.filename);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        TextClipped(dl,
                    ImVec2(rowMin.x + 10.0f,
                           rowMin.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f),
                    rowW2 - 20.0f - (showPlus ? rowH : 0.0f),
                    Col(isOpen ? Theme::AccentHover : Theme::Text),
                    name.c_str());

        if (ImGui::BeginPopupContextItem("##libCtx"))
        {
            if (ImGui::MenuItem("Open"))
                OpenLibraryFile(ctx, i);
            if (ImGui::BeginMenu("Add to setlist",
                                 ctx.setlists.GetSetlistCount() > 0))
            {
                for (size_t s = 0; s < ctx.setlists.GetSetlistCount(); s++)
                {
                    const Setlist *sl = ctx.setlists.GetSetlist(s);
                    if (ImGui::MenuItem(
                            (sl->GetName() + "##sl" + std::to_string(s)).c_str()))
                    {
                        ctx.setlists.InsertItem(s, sl->GetItemCount(), name,
                                                entry.fullPath);
                        MarkSetlistsDirty(ui);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::EndPopup();
        }

        // Showing a song always works, even while the "+" button is visible.
        if (clicked)
            OpenLibraryFile(ctx, i);

        if (showPlus)
        {
            ImGui::SetCursorScreenPos(ImVec2(rowMax.x - rowH, rowMin.y));
            if (IconButton("##add", Icon::Plus,
                           ("Add to " + target->GetName()).c_str(), false, rowH))
            {
                ctx.setlists.InsertItem(
                    static_cast<size_t>(ui.selectedSetlistIndex),
                    target->GetItemCount(), name, entry.fullPath);
                ui.selectedItemIndex = static_cast<int>(target->GetItemCount()) - 1;
                MarkSetlistsDirty(ui);
            }
            ImGui::SetCursorScreenPos(afterRow);
        }
        else if (rowHovered)
        {
            TooltipIfHovered(entry.fullPath.c_str());
        }
        ImGui::PopID();
    }

    if (files.empty())
        ImGui::TextDisabled("No PDF files in this folder.");
    else if (!any)
        ImGui::TextDisabled("No PDFs match your search.");
    ImGui::EndChild();

    {
        const std::string hint =
            target ? "Click + on a song to add it to " + target->GetName()
                   : "Select a setlist to add songs to it.";
        const ImVec2 hp2 = ImGui::GetCursorScreenPos();
        TextClipped(ImGui::GetWindowDrawList(), ImVec2(hp2.x, hp2.y + 4.0f),
                    ImGui::GetContentRegionAvail().x, Col(Theme::TextDim),
                    hint.c_str());
    }
}

// -----------------------------------------------------------------------------
// Setlists tab: list of setlists
// -----------------------------------------------------------------------------

/** "Move to" submenu: No Folder, each folder, New Folder... */
void MoveToMenu(AppContext &ctx, int setlistIndex)
{
    Setlist *sl = ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex));
    if (!sl || !ImGui::BeginMenu("Move to"))
        return;

    if (ImGui::MenuItem("No Folder", nullptr, sl->GetFolder().empty()))
    {
        ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(setlistIndex), "");
        MarkSetlistsDirty(ctx.ui);
    }
    for (const SetlistFolder &f : ctx.setlists.GetFolders())
    {
        if (ImGui::MenuItem((f.name + "##mv").c_str(), nullptr,
                            sl->GetFolder() == f.name))
        {
            ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(setlistIndex),
                                             f.name);
            MarkSetlistsDirty(ctx.ui);
        }
    }
    ImGui::Separator();
    if (ImGui::MenuItem("New Folder..."))
    {
        g_pendingMoveSetlist = setlistIndex;
        ctx.ui.newFolderRequested = true;
    }
    ImGui::EndMenu();
}

/** One setlist row. `indent` pushes it under a folder. */
void DrawSetlistCard(AppContext &ctx, int idx, float indent, bool showFolder)
{
    AppUiState &ui = ctx.ui;
    Setlist *sl = ctx.setlists.GetSetlist(static_cast<size_t>(idx));
    if (!sl)
        return;

    const float cardH = ImGui::GetTextLineHeight() * 2.0f + 22.0f;
    ImGui::PushID(idx);
    if (indent > 0.0f)
        ImGui::Indent(indent);

    const bool isLive = ctx.setlists.IsActive() &&
                        ctx.setlists.GetActiveSetlistIndex() == idx;
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 max(min.x + w, min.y + cardH);

    const bool selected = ui.selectedSetlistIndex == idx;
    const bool clicked = ImGui::Selectable(
        "##card", selected, ImGuiSelectableFlags_AllowDoubleClick,
        ImVec2(0, cardH));
    const bool dbl = ImGui::IsItemHovered() &&
                     ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

    // Drag this setlist to a folder.
    if (ImGui::BeginDragDropSource())
    {
        ImGui::SetDragDropPayload(kPayloadSetlist, &idx, sizeof(idx));
        ImGui::TextUnformatted(sl->GetName().c_str());
        ImGui::EndDragDropSource();
    }
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload(kPayloadLibrary))
        {
            const int libIdx = *static_cast<const int *>(pl->Data);
            const auto &files = ctx.library.GetFiles();
            if (libIdx >= 0 && libIdx < static_cast<int>(files.size()))
            {
                ctx.setlists.InsertItem(
                    static_cast<size_t>(idx), sl->GetItemCount(),
                    DisplayName(files[static_cast<size_t>(libIdx)].filename),
                    files[static_cast<size_t>(libIdx)].fullPath);
                MarkSetlistsDirty(ui);
            }
        }
        else if (const ImGuiPayload *pl2 =
                     ImGui::AcceptDragDropPayload(kPayloadSetlist))
        {
            // Dropping on a card puts the dragged setlist in this card's folder.
            const int from = *static_cast<const int *>(pl2->Data);
            if (from != idx &&
                ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(from),
                                                 sl->GetFolder()))
                MarkSetlistsDirty(ui);
        }
        ImGui::EndDragDropTarget();
    }

    ImDrawList *dl = ImGui::GetWindowDrawList();
    float chipW = 0.0f;
    if (isLive)
        chipW = DrawChip(dl, max.x - 10.0f, min.y,
                         ImGui::GetTextLineHeight() + 20.0f, "LIVE",
                         Theme::Live) + 8.0f;
    TextClipped(dl, ImVec2(min.x + 12.0f, min.y + 9.0f), w - 24.0f - chipW,
                Col(Theme::Text), sl->GetName().c_str());

    std::string sub = std::to_string(sl->GetItemCount()) +
                      (sl->GetItemCount() == 1 ? " song" : " songs");
    if (showFolder && !sl->GetFolder().empty())
        sub = sl->GetFolder() + "  ·  " + sub;
    TextClipped(dl,
                ImVec2(min.x + 12.0f,
                       min.y + 9.0f + ImGui::GetTextLineHeight() + 3.0f),
                w - 24.0f, Col(Theme::TextDim), sub.c_str());

    if (ImGui::BeginPopupContextItem("##slCtx"))
    {
        if (ImGui::MenuItem("Open"))
        {
            ui.selectedSetlistIndex = idx;
            ui.selectedItemIndex = -1;
            ui.setlistEditorOpen = true;
        }
        if (ImGui::MenuItem("Play", nullptr, false, sl->GetItemCount() > 0))
        {
            ui.selectedSetlistIndex = idx;
            PlaySetlist(ctx, idx, 0);
        }
        if (ImGui::MenuItem("Duplicate"))
        {
            int copy = ctx.setlists.DuplicateSetlist(static_cast<size_t>(idx));
            if (copy >= 0)
            {
                ui.selectedSetlistIndex = copy;
                ui.selectedItemIndex = -1;
                MarkSetlistsDirty(ui);
            }
        }
        MoveToMenu(ctx, idx);
        ImGui::Separator();
        if (ImGui::MenuItem("Delete..."))
            g_requestDeleteSetlist = idx;
        ImGui::EndPopup();
    }

    if (dbl && sl->GetItemCount() > 0)
    {
        ui.selectedSetlistIndex = idx;
        PlaySetlist(ctx, idx, 0);
    }
    else if (clicked)
    {
        ui.selectedSetlistIndex = idx;
        ui.selectedItemIndex = -1;
        ui.setlistEditorOpen = true;
    }

    if (indent > 0.0f)
        ImGui::Unindent(indent);
    ImGui::PopID();
}

/** A collapsible folder header; also a drop target for setlists. */
void DrawFolderRow(AppContext &ctx, int fi, int count)
{
    const SetlistFolder &folder = ctx.setlists.GetFolders()[static_cast<size_t>(fi)];
    const float rowH = ImGui::GetFrameHeight() * 1.05f;

    ImGui::PushID("folder");
    ImGui::PushID(fi);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;

    const bool clicked = ImGui::Selectable("##folder", false, 0, ImVec2(0, rowH));
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload(kPayloadSetlist))
        {
            const int from = *static_cast<const int *>(pl->Data);
            if (ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(from),
                                                 folder.name))
            {
                ctx.setlists.SetFolderExpanded(static_cast<size_t>(fi), true);
                MarkSetlistsDirty(ctx.ui);
            }
        }
        ImGui::EndDragDropTarget();
    }

    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float cy = min.y + rowH * 0.5f;
    DrawIcon(dl, folder.expanded ? Icon::Down : Icon::Next,
             ImVec2(min.x + 12.0f, cy), 13.0f, Col(Theme::TextDim));
    DrawIcon(dl, Icon::Folder, ImVec2(min.x + 34.0f, cy), 16.0f,
             Col(Theme::Text));
    const std::string countText = std::to_string(count);
    const float countW = ImGui::CalcTextSize(countText.c_str()).x;
    dl->AddText(ImVec2(min.x + w - 10.0f - countW,
                       min.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f),
                Col(Theme::TextDim), countText.c_str());
    TextClipped(dl,
                ImVec2(min.x + 52.0f,
                       min.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f),
                w - 52.0f - countW - 20.0f, Col(Theme::Text),
                folder.name.c_str());

    if (clicked)
    {
        ctx.setlists.SetFolderExpanded(static_cast<size_t>(fi), !folder.expanded);
        MarkSetlistsDirty(ctx.ui);
    }

    if (ImGui::BeginPopupContextItem("##folderCtx"))
    {
        if (ImGui::MenuItem("New Setlist Here..."))
        {
            g_newSetlistFolder = folder.name;
            ctx.ui.newSetlistRequested = true;
        }
        if (ImGui::MenuItem("Rename..."))
            g_requestRenameFolder = fi;
        ImGui::Separator();
        if (ImGui::MenuItem("Delete Folder..."))
            g_requestDeleteFolder = fi;
        ImGui::EndPopup();
    }
    ImGui::PopID();
    ImGui::PopID();
}

void DrawSetlistListView(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    static char search[64] = "";
    const float h = ImGui::GetFrameHeight();

    // Header: title + "New" menu
    const float rowX = ImGui::GetCursorPosX();
    const float rowW = ImGui::GetContentRegionAvail().x;
    const float newW = ImGui::CalcTextSize("New").x + 44.0f;
    ImGui::AlignTextToFramePadding();
    PushTitleFont(1.05f);
    ImGui::TextUnformatted("Setlists");
    PopTitleFont();
    ImGui::SameLine(rowX + rowW - newW);
    if (DropdownButton("##newMenuBtn", "New", newW, h))
        ImGui::OpenPopup("##newMenu");
    if (ImGui::BeginPopup("##newMenu"))
    {
        if (ImGui::MenuItem("New Setlist..."))
        {
            g_newSetlistFolder.clear();
            ui.newSetlistRequested = true;
        }
        if (ImGui::MenuItem("New Folder..."))
        {
            g_pendingMoveSetlist = -1;
            ui.newFolderRequested = true;
        }
        ImGui::EndPopup();
    }

    SearchField("##slSearch", "Search setlists", search, sizeof(search),
                ImGui::GetContentRegionAvail().x);
    ImGui::Spacing();

    ImGui::BeginChild("##slList", ImVec2(0, 0), ImGuiChildFlags_None);
    const bool searching = search[0] != '\0';
    const int setlistCount = static_cast<int>(ctx.setlists.GetSetlistCount());
    bool any = false;

    if (searching)
    {
        // Flat results across all folders.
        for (int idx = 0; idx < setlistCount; idx++)
        {
            const Setlist *sl = ctx.setlists.GetSetlist(static_cast<size_t>(idx));
            if (!sl || !FuzzyMatch(sl->GetName().c_str(), search))
                continue;
            any = true;
            DrawSetlistCard(ctx, idx, 0.0f, true);
        }
    }
    else
    {
        const auto &folders = ctx.setlists.GetFolders();
        for (int fi = 0; fi < static_cast<int>(folders.size()); fi++)
        {
            const std::string folderName = folders[static_cast<size_t>(fi)].name;
            int count = 0;
            for (int idx = 0; idx < setlistCount; idx++)
                count += ctx.setlists.GetSetlist(static_cast<size_t>(idx))
                                 ->GetFolder() == folderName
                             ? 1
                             : 0;

            any = true;
            DrawFolderRow(ctx, fi, count);
            if (!ctx.setlists.GetFolders()[static_cast<size_t>(fi)].expanded)
                continue;

            if (count == 0)
            {
                ImGui::Indent(22.0f);
                ImGui::TextDisabled("Drag setlists here");
                ImGui::Unindent(22.0f);
            }
            for (int idx = 0; idx < setlistCount; idx++)
            {
                if (ctx.setlists.GetSetlist(static_cast<size_t>(idx))->GetFolder() ==
                    folderName)
                    DrawSetlistCard(ctx, idx, 14.0f, false);
            }
        }

        for (int idx = 0; idx < setlistCount; idx++)
        {
            if (ctx.setlists.GetSetlist(static_cast<size_t>(idx))->GetFolder().empty())
            {
                any = true;
                DrawSetlistCard(ctx, idx, 0.0f, false);
            }
        }
    }

    // Trailing area: drop target to take a setlist out of its folder.
    {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const ImVec2 zp = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(avail.x, (std::max)(avail.y, 48.0f)));
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload(kPayloadSetlist))
            {
                const int from = *static_cast<const int *>(pl->Data);
                if (ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(from), ""))
                    MarkSetlistsDirty(ui);
            }
            ImGui::EndDragDropTarget();
        }

        const ImGuiPayload *dragged = ImGui::GetDragDropPayload();
        if (dragged && dragged->IsDataType(kPayloadSetlist))
        {
            const int from = *static_cast<const int *>(dragged->Data);
            const Setlist *fromSl =
                ctx.setlists.GetSetlist(static_cast<size_t>((std::max)(0, from)));
            if (fromSl && !fromSl->GetFolder().empty())
            {
                const char *msg = "Drop here to take it out of its folder";
                const ImVec2 ts = ImGui::CalcTextSize(msg);
                ImDrawList *dl = ImGui::GetWindowDrawList();
                dl->AddRect(ImVec2(zp.x + 2.0f, zp.y + 4.0f),
                            ImVec2(zp.x + avail.x - 2.0f, zp.y + 44.0f),
                            Col(ImVec4(1, 1, 1, 0.18f)), 8.0f, 0, 1.5f);
                TextClipped(dl, ImVec2(zp.x + (avail.x - (std::min)(ts.x, avail.x - 16.0f)) * 0.5f,
                                       zp.y + 24.0f - ts.y * 0.5f),
                            avail.x - 16.0f, Col(Theme::TextDim), msg);
            }
        }
    }

    if (setlistCount == 0 && ctx.setlists.GetFolders().empty())
        ImGui::TextDisabled("No setlists yet. Use New to create one.");
    else if (searching && !any)
        ImGui::TextDisabled("No setlists match your search.");
    ImGui::EndChild();
}

// -----------------------------------------------------------------------------
// Setlists tab: editor for one setlist
// -----------------------------------------------------------------------------

void DrawSetlistEditor(AppContext &ctx, Setlist &sl)
{
    AppUiState &ui = ctx.ui;
    const int sli = ui.selectedSetlistIndex;
    const float h = ImGui::GetFrameHeight();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const bool isLive = ctx.setlists.IsActive() &&
                        ctx.setlists.GetActiveSetlistIndex() == sli;

    // Back + name
    std::string backLabel = sl.GetFolder().empty() ? "Setlists" : sl.GetFolder();
    if (backLabel.size() > 22)
        backLabel = backLabel.substr(0, 20) + "...";
    if (IconLabelButton("##back", Icon::Back, backLabel.c_str(), false, h))
    {
        ui.setlistEditorOpen = false;
        return;
    }
    ImGui::SetNextItemWidth(-1.0f);
    std::string name = sl.GetName();
    PushTitleFont(1.1f);
    if (InputTextStd("##slName", name))
    {
        sl.SetName(name);
        MarkSetlistsDirty(ui);
    }
    PopTitleFont();

    ImGui::Spacing();

    // Actions
    ImGui::BeginDisabled(sl.GetItemCount() == 0);
    if (IconLabelButton("##play", Icon::Play, "Play setlist", true, h))
        PlaySetlist(ctx, sli, 0);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (IconButton("##more", Icon::More, "More actions", false, h))
        ImGui::OpenPopup("##setlistMore");
    bool duplicated = false;
    if (ImGui::BeginPopup("##setlistMore"))
    {
        if (ImGui::MenuItem("Duplicate Setlist"))
        {
            int copy = ctx.setlists.DuplicateSetlist(static_cast<size_t>(sli));
            if (copy >= 0)
            {
                ui.selectedSetlistIndex = copy;
                ui.selectedItemIndex = -1;
                MarkSetlistsDirty(ui);
                duplicated = true;
            }
        }
        MoveToMenu(ctx, sli);
        if (ImGui::MenuItem("Clear Songs...", nullptr, false,
                            sl.GetItemCount() > 0))
            g_requestClearSetlist = sli;
        ImGui::Separator();
        if (ImGui::MenuItem("Delete Setlist..."))
            g_requestDeleteSetlist = sli;
        ImGui::EndPopup();
    }
    if (duplicated)
        return;

    ImGui::Spacing();
    SectionLabel("SONGS");

    // Song list
    ImGui::BeginChild("##songs", ImVec2(0, 0), ImGuiChildFlags_None);
    const float rowH = h * 1.2f;
    bool removeSelected = false;

    for (size_t i = 0; i < sl.GetItemCount(); i++)
    {
        const SetlistItem &item = sl.GetItems()[i];
        ImGui::PushID(static_cast<int>(i));

        const bool selected = ui.selectedItemIndex == static_cast<int>(i);
        const bool playing = isLive &&
                             ctx.setlists.GetActiveItemIndex() == static_cast<int>(i);
        const ImVec2 min = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        const ImVec2 max(min.x + w, min.y + rowH);

        const bool clicked = ImGui::Selectable(
            "##row", selected, ImGuiSelectableFlags_AllowDoubleClick,
            ImVec2(0, rowH));
        const bool dbl = ImGui::IsItemHovered() &&
                         ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

        // Drag source / drop target
        if (ImGui::BeginDragDropSource())
        {
            const int from = static_cast<int>(i);
            ImGui::SetDragDropPayload(kPayloadItem, &from, sizeof(from));
            ImGui::TextUnformatted(DisplayName(item.name).c_str());
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload(kPayloadItem))
            {
                const int from = *static_cast<const int *>(pl->Data);
                if (from != static_cast<int>(i) &&
                    ctx.setlists.MoveItem(static_cast<size_t>(sli),
                                          static_cast<size_t>(from), i))
                {
                    ui.selectedItemIndex = static_cast<int>(i);
                    MarkSetlistsDirty(ui);
                }
            }
            else if (const ImGuiPayload *pl2 =
                         ImGui::AcceptDragDropPayload(kPayloadLibrary))
            {
                const int libIdx = *static_cast<const int *>(pl2->Data);
                const auto &files = ctx.library.GetFiles();
                if (libIdx >= 0 && libIdx < static_cast<int>(files.size()) &&
                    ctx.setlists.InsertItem(
                        static_cast<size_t>(sli), i,
                        DisplayName(files[static_cast<size_t>(libIdx)].filename),
                        files[static_cast<size_t>(libIdx)].fullPath))
                {
                    ui.selectedItemIndex = static_cast<int>(i);
                    MarkSetlistsDirty(ui);
                }
            }
            ImGui::EndDragDropTarget();
        }

        // Drawing
        ImDrawList *dl = ImGui::GetWindowDrawList();
        if (playing)
        {
            dl->AddRectFilled(min, ImVec2(min.x + 3.0f, max.y),
                              Col(Theme::Live), 2.0f);
        }
        DrawIcon(dl, Icon::Grip, ImVec2(min.x + 14.0f, min.y + rowH * 0.5f),
                 14.0f, Col(ImVec4(1, 1, 1, 0.30f)));
        const std::string num = std::to_string(i + 1);
        dl->AddText(ImVec2(min.x + 28.0f,
                           min.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f),
                    Col(Theme::TextDim), num.c_str());
        const float nameX = min.x + 28.0f + ImGui::CalcTextSize("00").x + 8.0f;

        float right = max.x - 8.0f;
        if (item.bpm > 0)
            right -= DrawChip(dl, right, min.y, rowH,
                              std::to_string(item.bpm).c_str(), Theme::Live) + 4.0f;
        if (!item.key.empty())
            right -= DrawChip(dl, right, min.y, rowH, item.key.c_str(),
                              Theme::Accent) + 4.0f;
        TextClipped(dl,
                    ImVec2(nameX, min.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f),
                    right - nameX - 4.0f,
                    Col(playing ? Theme::Live : Theme::Text),
                    DisplayName(item.name).c_str());

        if (ImGui::IsItemHovered() && !ImGui::GetDragDropPayload())
            TooltipIfHovered(item.fullPath.c_str());

        if (ImGui::BeginPopupContextItem("##songCtx"))
        {
            ui.selectedItemIndex = static_cast<int>(i);
            if (ImGui::MenuItem("Play from here"))
                PlaySetlist(ctx, sli, static_cast<int>(i));
            ImGui::Separator();
            if (ImGui::MenuItem("Move to top", nullptr, false, i > 0))
            {
                ctx.setlists.MoveItem(static_cast<size_t>(sli), i, 0);
                ui.selectedItemIndex = 0;
                MarkSetlistsDirty(ui);
            }
            if (ImGui::MenuItem("Move to bottom", nullptr, false,
                                i + 1 < sl.GetItemCount()))
            {
                ctx.setlists.MoveItem(static_cast<size_t>(sli), i,
                                      sl.GetItemCount() - 1);
                ui.selectedItemIndex = static_cast<int>(sl.GetItemCount()) - 1;
                MarkSetlistsDirty(ui);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Remove"))
                removeSelected = true;
            ImGui::EndPopup();
        }

        if (dbl)
            PlaySetlist(ctx, sli, static_cast<int>(i));
        else if (clicked)
            ui.selectedItemIndex = static_cast<int>(i);

        ImGui::PopID();
        if (removeSelected)
            break; // list changed under us; finish below
    }

    // Trailing drop zone / empty state
    {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float zoneH = (std::max)(avail.y, h * 2.5f);
        const ImVec2 zp = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(avail.x, zoneH));

        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload(kPayloadItem))
            {
                const int from = *static_cast<const int *>(pl->Data);
                if (sl.GetItemCount() > 0 &&
                    from != static_cast<int>(sl.GetItemCount()) - 1 &&
                    ctx.setlists.MoveItem(static_cast<size_t>(sli),
                                          static_cast<size_t>(from),
                                          sl.GetItemCount() - 1))
                {
                    ui.selectedItemIndex = static_cast<int>(sl.GetItemCount()) - 1;
                    MarkSetlistsDirty(ui);
                }
            }
            else if (const ImGuiPayload *pl2 =
                         ImGui::AcceptDragDropPayload(kPayloadLibrary))
            {
                const int libIdx = *static_cast<const int *>(pl2->Data);
                const auto &files = ctx.library.GetFiles();
                if (libIdx >= 0 && libIdx < static_cast<int>(files.size()) &&
                    ctx.setlists.InsertItem(
                        static_cast<size_t>(sli), sl.GetItemCount(),
                        DisplayName(files[static_cast<size_t>(libIdx)].filename),
                        files[static_cast<size_t>(libIdx)].fullPath))
                {
                    ui.selectedItemIndex = static_cast<int>(sl.GetItemCount()) - 1;
                    MarkSetlistsDirty(ui);
                }
            }
            ImGui::EndDragDropTarget();
        }

        if (sl.GetItemCount() == 0)
        {
            ImDrawList *dl = ImGui::GetWindowDrawList();
            const ImVec2 zmin(zp.x + 2.0f, zp.y + 4.0f);
            const ImVec2 zmax(zp.x + avail.x - 2.0f, zp.y + (std::min)(zoneH, 130.0f));
            dl->AddRect(zmin, zmax, Col(ImVec4(1, 1, 1, 0.16f)), 10.0f, 0, 1.5f);
            const char *line1 = "Drag PDFs here";
            const char *line2 = "or hover a song in the Library and click +";
            const ImVec2 s1 = ImGui::CalcTextSize(line1);
            const ImVec2 s2 = ImGui::CalcTextSize(line2);
            const float cy = (zmin.y + zmax.y) * 0.5f;
            dl->AddText(ImVec2((zmin.x + zmax.x - s1.x) * 0.5f, cy - s1.y - 2.0f),
                        Col(Theme::Text), line1);
            TextClipped(dl, ImVec2((zmin.x + zmax.x - (std::min)(s2.x, zmax.x - zmin.x - 16.0f)) * 0.5f, cy + 4.0f),
                        zmax.x - zmin.x - 16.0f, Col(Theme::TextDim), line2);
        }
    }

    // Delete key removes the selected song
    if (!removeSelected && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) &&
        !ImGui::GetIO().WantTextInput && ui.selectedItemIndex >= 0 &&
        (ImGui::IsKeyPressed(ImGuiKey_Delete) ||
         ImGui::IsKeyPressed(ImGuiKey_Backspace)))
        removeSelected = true;

    ImGui::EndChild();

    if (removeSelected && ui.selectedItemIndex >= 0 &&
        ui.selectedItemIndex < static_cast<int>(sl.GetItemCount()))
    {
        ctx.setlists.RemoveItem(static_cast<size_t>(sli),
                                static_cast<size_t>(ui.selectedItemIndex));
        ui.selectedItemIndex =
            (std::min)(ui.selectedItemIndex,
                       static_cast<int>(sl.GetItemCount()) - 1);
        MarkSetlistsDirty(ui);
    }
}

// -----------------------------------------------------------------------------
// Modals
// -----------------------------------------------------------------------------

void DrawModals(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;

    // --- New setlist ---
    static std::string newName;
    static bool focusName = false;
    if (ui.newSetlistRequested)
    {
        ui.newSetlistRequested = false;
        newName.clear();
        focusName = true;
        ImGui::OpenPopup("New Setlist");
    }
    if (ImGui::BeginPopupModal("New Setlist", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        SectionLabel("NAME");
        ImGui::SetNextItemWidth(320.0f);
        if (focusName)
        {
            ImGui::SetKeyboardFocusHere();
            focusName = false;
        }
        const bool enter = InputTextStd("##newName", newName,
                                        ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::TextDisabled("Leave blank for a default name.");
        ImGui::Spacing();
        if (PrimaryButton("Create", ImVec2(120.0f, 0.0f)) || enter)
        {
            size_t idx = ctx.setlists.CreateSetlist(newName);
            if (!g_newSetlistFolder.empty())
                ctx.setlists.MoveSetlistToFolder(idx, g_newSetlistFolder);
            g_newSetlistFolder.clear();
            ui.selectedSetlistIndex = static_cast<int>(idx);
            ui.selectedItemIndex = -1;
            ui.setlistEditorOpen = true;
            ui.sidebarTab = SidebarTab::Setlists;
            MarkSetlistsDirty(ui);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (SecondaryButton("Cancel", ImVec2(120.0f, 0.0f)))
        {
            g_newSetlistFolder.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // --- New folder ---
    static std::string folderName;
    static bool focusFolder = false;
    if (ui.newFolderRequested)
    {
        ui.newFolderRequested = false;
        folderName.clear();
        focusFolder = true;
        ImGui::OpenPopup("New Folder");
    }
    if (ImGui::BeginPopupModal("New Folder", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        SectionLabel("FOLDER NAME");
        ImGui::SetNextItemWidth(320.0f);
        if (focusFolder)
        {
            ImGui::SetKeyboardFocusHere();
            focusFolder = false;
        }
        const bool enter = InputTextStd("##newFolder", folderName,
                                        ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::Spacing();
        if (PrimaryButton("Create", ImVec2(120.0f, 0.0f)) || enter)
        {
            const int fi = ctx.setlists.CreateFolder(folderName);
            if (g_pendingMoveSetlist >= 0)
                ctx.setlists.MoveSetlistToFolder(
                    static_cast<size_t>(g_pendingMoveSetlist),
                    ctx.setlists.GetFolders()[static_cast<size_t>(fi)].name);
            g_pendingMoveSetlist = -1;
            MarkSetlistsDirty(ui);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (SecondaryButton("Cancel", ImVec2(120.0f, 0.0f)))
        {
            g_pendingMoveSetlist = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // --- Rename folder ---
    static int renameFolderIndex = -1;
    static std::string renameFolderName;
    static bool focusRename = false;
    if (g_requestRenameFolder >= 0)
    {
        renameFolderIndex = g_requestRenameFolder;
        g_requestRenameFolder = -1;
        const auto &folders = ctx.setlists.GetFolders();
        renameFolderName =
            renameFolderIndex < static_cast<int>(folders.size())
                ? folders[static_cast<size_t>(renameFolderIndex)].name
                : "";
        focusRename = true;
        ImGui::OpenPopup("Rename Folder");
    }
    if (ImGui::BeginPopupModal("Rename Folder", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        SectionLabel("FOLDER NAME");
        ImGui::SetNextItemWidth(320.0f);
        if (focusRename)
        {
            ImGui::SetKeyboardFocusHere();
            focusRename = false;
        }
        const bool enter = InputTextStd("##renameFolder", renameFolderName,
                                        ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::Spacing();
        if (PrimaryButton("Rename", ImVec2(120.0f, 0.0f)) || enter)
        {
            if (ctx.setlists.RenameFolder(static_cast<size_t>(renameFolderIndex),
                                          renameFolderName))
                MarkSetlistsDirty(ui);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (SecondaryButton("Cancel", ImVec2(120.0f, 0.0f)))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // --- Delete folder ---
    static int deleteFolderIndex = -1;
    if (g_requestDeleteFolder >= 0)
    {
        deleteFolderIndex = g_requestDeleteFolder;
        g_requestDeleteFolder = -1;
        ImGui::OpenPopup("Delete Folder");
    }
    if (ImGui::BeginPopupModal("Delete Folder", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        const auto &folders = ctx.setlists.GetFolders();
        if (deleteFolderIndex < 0 ||
            deleteFolderIndex >= static_cast<int>(folders.size()))
        {
            ImGui::CloseCurrentPopup();
        }
        else
        {
            ImGui::Text("Delete folder \"%s\"?",
                        folders[static_cast<size_t>(deleteFolderIndex)].name.c_str());
            ImGui::TextDisabled("Its setlists are kept and moved out of the folder.");
            ImGui::Spacing();
            if (DangerButton("Delete", ImVec2(120.0f, 0.0f)))
            {
                ctx.setlists.RemoveFolder(static_cast<size_t>(deleteFolderIndex));
                MarkSetlistsDirty(ui);
                deleteFolderIndex = -1;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (SecondaryButton("Cancel", ImVec2(120.0f, 0.0f)))
            {
                deleteFolderIndex = -1;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }

    // --- Delete setlist ---
    static int deleteIndex = -1;
    if (g_requestDeleteSetlist >= 0)
    {
        deleteIndex = g_requestDeleteSetlist;
        g_requestDeleteSetlist = -1;
        ImGui::OpenPopup("Delete Setlist");
    }
    if (ImGui::BeginPopupModal("Delete Setlist", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        const Setlist *sl =
            deleteIndex >= 0
                ? ctx.setlists.GetSetlist(static_cast<size_t>(deleteIndex))
                : nullptr;
        if (!sl)
        {
            ImGui::CloseCurrentPopup();
        }
        else
        {
            ImGui::Text("Delete \"%s\"?", sl->GetName().c_str());
            ImGui::TextDisabled("This cannot be undone.");
            ImGui::Spacing();
            if (DangerButton("Delete", ImVec2(120.0f, 0.0f)))
            {
                ctx.setlists.RemoveSetlist(static_cast<size_t>(deleteIndex));
                const int count = static_cast<int>(ctx.setlists.GetSetlistCount());
                ui.selectedSetlistIndex = count > 0 ? (std::min)(deleteIndex, count - 1) : -1;
                ui.selectedItemIndex = -1;
                ui.setlistEditorOpen = false;
                MarkSetlistsDirty(ui);
                deleteIndex = -1;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (SecondaryButton("Cancel", ImVec2(120.0f, 0.0f)))
            {
                deleteIndex = -1;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }

    // --- Clear setlist ---
    static int clearIndex = -1;
    if (g_requestClearSetlist >= 0)
    {
        clearIndex = g_requestClearSetlist;
        g_requestClearSetlist = -1;
        ImGui::OpenPopup("Clear Setlist");
    }
    if (ImGui::BeginPopupModal("Clear Setlist", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        const Setlist *sl =
            clearIndex >= 0
                ? ctx.setlists.GetSetlist(static_cast<size_t>(clearIndex))
                : nullptr;
        if (!sl)
        {
            ImGui::CloseCurrentPopup();
        }
        else
        {
            ImGui::Text("Remove all songs from \"%s\"?", sl->GetName().c_str());
            ImGui::TextDisabled("This cannot be undone.");
            ImGui::Spacing();
            if (DangerButton("Clear", ImVec2(120.0f, 0.0f)))
            {
                ctx.setlists.ClearSetlist(static_cast<size_t>(clearIndex));
                if (ui.selectedSetlistIndex == clearIndex)
                    ui.selectedItemIndex = -1;
                MarkSetlistsDirty(ui);
                clearIndex = -1;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (SecondaryButton("Cancel", ImVec2(120.0f, 0.0f)))
            {
                clearIndex = -1;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }
}
} // namespace

// =============================================================================
// Sidebar
// =============================================================================

void RenderSidebar(AppContext &ctx, const Layout &l)
{
    if (l.sidebarW <= 0.0f || l.BodyH() < 80.0f)
    {
        // Still honor "New Setlist" requests so they are not lost.
        return;
    }
    AppUiState &ui = ctx.ui;

    ImGui::SetNextWindowPos(ImVec2(l.origin.x, l.BodyY()));
    ImGui::SetNextWindowSize(ImVec2(l.sidebarW, l.BodyH()));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Panel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 12.0f));
    ImGui::Begin("##Sidebar", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoScrollWithMouse |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    static const char *kTabs[] = {"Songs", "Setlists"};
    int tab = static_cast<int>(ui.sidebarTab);
    if (SegmentedControl("##sidebarTabs", kTabs, 2, &tab,
                         ImGui::GetContentRegionAvail().x))
        ui.sidebarTab = static_cast<SidebarTab>(tab);
    ImGui::Spacing();

    switch (ui.sidebarTab)
    {
    case SidebarTab::Songs:
        DrawLibraryTab(ctx);
        break;
    case SidebarTab::Setlists:
    {
        Setlist *sl = SelectedSetlist(ctx);
        if (ui.setlistEditorOpen && sl)
            DrawSetlistEditor(ctx, *sl);
        else
        {
            ui.setlistEditorOpen = false;
            DrawSetlistListView(ctx);
        }
        break;
    }
    }

    DrawModals(ctx);
    ImGui::End();
}

// =============================================================================
// Page thumbnail strip
// =============================================================================

void RenderPageStrip(AppContext &ctx, const Layout &l)
{
    PdfViewer &viewer = ctx.viewer;
    if (l.stripW <= 0.0f || !viewer.IsLoaded() || l.BodyH() < 80.0f)
        return;

    ImGui::SetNextWindowPos(ImVec2(l.StripX(), l.BodyY()));
    ImGui::SetNextWindowSize(ImVec2(l.stripW, l.BodyH()));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Window);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 10.0f));
    ImGui::Begin("##PageStrip", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    viewer.UpdateThumbnails(2);

    static std::string lastFile;
    static int lastPage = -1;
    if (lastFile != viewer.GetFilepath())
    {
        lastFile = viewer.GetFilepath();
        lastPage = -1;
    }

    const float availW = ImGui::GetContentRegionAvail().x;
    const float thumbW = (std::max)(40.0f, availW - 8.0f);
    const int current = viewer.GetCurrentPage();

    for (int p = 0; p < viewer.GetPageCount(); p++)
    {
        const PdfViewer::Thumbnail &t = viewer.GetThumbnail(p);
        const float aspect = (t.texture && t.height > 0)
                                 ? static_cast<float>(t.width) / static_cast<float>(t.height)
                                 : 0.773f;
        const float thumbH = thumbW / aspect;
        const float rowH = thumbH + ImGui::GetTextLineHeight() + 20.0f;

        ImGui::PushID(p);
        if (p == current && lastPage != current)
            ImGui::SetScrollHereY(0.35f);

        const ImVec2 min = ImGui::GetCursorScreenPos();
        if (ImGui::Selectable("##pg", p == current, 0, ImVec2(0, rowH)))
            viewer.GoToPage(p);

        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 imgMin(min.x + (availW - thumbW) * 0.5f, min.y + 6.0f);
        const ImVec2 imgMax(imgMin.x + thumbW, imgMin.y + thumbH);
        if (t.texture)
            dl->AddImage((ImTextureID)(void *)(uintptr_t)t.texture, imgMin, imgMax);
        else
            dl->AddRectFilled(imgMin, imgMax, Col(ImVec4(1, 1, 1, 0.06f)), 2.0f);
        dl->AddRect(imgMin, imgMax,
                    Col(p == current ? Theme::Accent : ImVec4(1, 1, 1, 0.12f)),
                    2.0f, 0, p == current ? 2.0f : 1.0f);

        const std::string label = std::to_string(p + 1);
        const ImVec2 ls = ImGui::CalcTextSize(label.c_str());
        dl->AddText(ImVec2(min.x + (availW - ls.x) * 0.5f, imgMax.y + 4.0f),
                    Col(p == current ? Theme::AccentHover : Theme::TextDim),
                    label.c_str());
        ImGui::PopID();
    }
    lastPage = current;

    ImGui::End();
}
