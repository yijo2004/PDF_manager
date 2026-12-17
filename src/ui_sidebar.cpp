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

// Modal requests, consumed by DrawModals() inside the sidebar window.
int g_requestDeleteSetlist = -1;
int g_requestClearSetlist = -1;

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

    // Header: folder name + actions
    const float rowX = ImGui::GetCursorPosX();
    const float rowW = ImGui::GetContentRegionAvail().x;
    const ImVec2 hp = ImGui::GetCursorScreenPos();
    const std::string folder = library.GetFolderName();
    PushTitleFont(1.05f);
    TextClipped(ImGui::GetWindowDrawList(),
                ImVec2(hp.x, hp.y + (h - ImGui::GetTextLineHeight()) * 0.5f),
                rowW - 2.0f * h - spacing - 8.0f, Col(Theme::Text),
                folder.c_str());
    PopTitleFont();
    ImGui::SameLine(rowX + rowW - 2.0f * h - spacing);
    if (IconButton("##libOpenFolder", Icon::Folder, "Open another folder", false, h))
        OpenLibraryFolder(ctx);
    ImGui::SameLine();
    if (IconButton("##libRefresh", Icon::Refresh, "Refresh library", false, h))
        RefreshLibrary(ctx);

    ImGui::TextDisabled("%zu PDFs", library.GetFileCount());
    SearchField("##libSearch", "Search PDFs", search, sizeof(search),
                ImGui::GetContentRegionAvail().x);
    ImGui::Spacing();

    ImGui::BeginChild("##libList", ImVec2(0, 0), ImGuiChildFlags_None);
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
        else if (clicked)
        {
            OpenLibraryFile(ctx, i);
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
}

// -----------------------------------------------------------------------------
// Setlists tab: list of setlists
// -----------------------------------------------------------------------------

std::vector<int> SortedSetlistOrder(const SetlistManager &manager)
{
    std::vector<int> order(manager.GetSetlistCount());
    for (size_t i = 0; i < order.size(); i++)
        order[i] = static_cast<int>(i);
    const auto &lists = manager.GetSetlists();
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const std::string &da = lists[static_cast<size_t>(a)].GetDate();
        const std::string &db = lists[static_cast<size_t>(b)].GetDate();
        if (da.empty() != db.empty())
            return !da.empty(); // dated first
        return da > db;         // newest first
    });
    return order;
}

void DrawSetlistListView(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    static char search[64] = "";
    const float h = ImGui::GetFrameHeight();

    const float rowX = ImGui::GetCursorPosX();
    const float rowW = ImGui::GetContentRegionAvail().x;
    ImGui::AlignTextToFramePadding();
    PushTitleFont(1.05f);
    ImGui::TextUnformatted("Setlists");
    PopTitleFont();
    ImGui::SameLine(rowX + rowW - h);
    if (IconButton("##newSetlist", Icon::Plus, "New setlist", false, h))
        ui.newSetlistRequested = true;

    SearchField("##slSearch", "Search setlists", search, sizeof(search),
                ImGui::GetContentRegionAvail().x);
    ImGui::Spacing();

    ImGui::BeginChild("##slList", ImVec2(0, 0), ImGuiChildFlags_None);
    const std::vector<int> order = SortedSetlistOrder(ctx.setlists);
    const float cardH = ImGui::GetTextLineHeight() * 2.0f + 22.0f;
    bool any = false;

    for (int idx : order)
    {
        Setlist *sl = ctx.setlists.GetSetlist(static_cast<size_t>(idx));
        if (!sl || !FuzzyMatch(sl->GetName().c_str(), search))
            continue;
        any = true;

        ImGui::PushID(idx);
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

        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload *pl =
                    ImGui::AcceptDragDropPayload(kPayloadLibrary))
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
            ImGui::EndDragDropTarget();
        }

        ImDrawList *dl = ImGui::GetWindowDrawList();
        float chipW = 0.0f;
        if (isLive)
            chipW = DrawChip(dl, max.x - 10.0f, min.y, ImGui::GetTextLineHeight() + 20.0f,
                             "LIVE", Theme::Live) + 8.0f;
        TextClipped(dl, ImVec2(min.x + 12.0f, min.y + 9.0f), w - 24.0f - chipW,
                    Col(Theme::Text), sl->GetName().c_str());

        std::string sub = sl->GetDate().empty() ? "No date"
                                                : FormatDate(sl->GetDate());
        sub += "  ·  " + std::to_string(sl->GetItemCount()) +
               (sl->GetItemCount() == 1 ? " song" : " songs");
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
        ImGui::PopID();
    }

    if (ctx.setlists.GetSetlistCount() == 0)
        ImGui::TextDisabled("No setlists yet. Click + to create one.");
    else if (!any)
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
    if (IconButton("##back", Icon::Back, "All setlists", false, h))
    {
        ui.setlistEditorOpen = false;
        return;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    std::string name = sl.GetName();
    PushTitleFont(1.1f);
    if (InputTextStd("##slName", name))
    {
        sl.SetName(name);
        MarkSetlistsDirty(ui);
    }
    PopTitleFont();

    // Date
    SectionLabel("SERVICE DATE");
    std::string date = sl.GetDate();
    const bool invalid = !date.empty() && !IsValidIsoDate(date);
    const float dateW = ImGui::CalcTextSize("0000-00-00").x +
                        ImGui::GetStyle().FramePadding.x * 2.0f + 8.0f;
    ImGui::SetNextItemWidth(dateW);
    if (invalid)
        ImGui::PushStyleColor(ImGuiCol_Text, Theme::Danger);
    if (InputTextStd("##slDate", date, ImGuiInputTextFlags_CharsDecimal))
    {
        if (date.size() > 10)
            date.resize(10);
        sl.SetDate(date);
        MarkSetlistsDirty(ui);
    }
    if (invalid)
        ImGui::PopStyleColor();
    TooltipIfHovered("YYYY-MM-DD");
    ImGui::SameLine();
    if (SecondaryButton("Today", ImVec2(0, h)))
    {
        sl.SetDate(TodayIso());
        MarkSetlistsDirty(ui);
    }
    if (!date.empty() && !invalid)
    {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", FormatDate(date).c_str());
    }

    ImGui::Spacing();

    // Actions
    ImGui::BeginDisabled(sl.GetItemCount() == 0);
    if (IconLabelButton("##play", Icon::Play, isLive ? "Restart" : "Play setlist",
                        true, h))
        PlaySetlist(ctx, sli, 0);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (IconButton("##dup", Icon::Copy, "Duplicate setlist", false, h))
    {
        int copy = ctx.setlists.DuplicateSetlist(static_cast<size_t>(sli));
        if (copy >= 0)
        {
            ui.selectedSetlistIndex = copy;
            ui.selectedItemIndex = -1;
            MarkSetlistsDirty(ui);
            return;
        }
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(sl.GetItemCount() == 0);
    if (SubtleButton("Clear", ImVec2(0, h)))
        g_requestClearSetlist = sli;
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (SubtleButton("Delete", ImVec2(0, h)))
        g_requestDeleteSetlist = sli;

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
// Pages tab (thumbnails)
// -----------------------------------------------------------------------------

void DrawPagesTab(AppContext &ctx)
{
    PdfViewer &viewer = ctx.viewer;
    if (!viewer.IsLoaded())
    {
        ImGui::Spacing();
        ImGui::TextDisabled("Open a PDF to see its pages.");
        return;
    }

    viewer.UpdateThumbnails(2);

    ImGui::AlignTextToFramePadding();
    PushTitleFont(1.05f);
    ImGui::TextUnformatted("Pages");
    PopTitleFont();
    ImGui::SameLine();
    ImGui::TextDisabled("%d", viewer.GetPageCount());
    ImGui::Spacing();

    static std::string lastFile;
    static int lastPage = -1;
    if (lastFile != viewer.GetFilepath())
    {
        lastFile = viewer.GetFilepath();
        lastPage = -1;
    }

    ImGui::BeginChild("##pages", ImVec2(0, 0), ImGuiChildFlags_None);
    const float availW = ImGui::GetContentRegionAvail().x;
    const float thumbW = std::clamp(availW - 36.0f, 80.0f, 200.0f);
    const int current = viewer.GetCurrentPage();

    for (int p = 0; p < viewer.GetPageCount(); p++)
    {
        const PdfViewer::Thumbnail &t = viewer.GetThumbnail(p);
        const float aspect = (t.texture && t.height > 0)
                                 ? static_cast<float>(t.width) / static_cast<float>(t.height)
                                 : 0.773f;
        const float thumbH = thumbW / aspect;
        const float labelH = ImGui::GetTextLineHeight();
        const float rowH = thumbH + labelH + 26.0f;

        ImGui::PushID(p);
        if (p == current && lastPage != current)
            ImGui::SetScrollHereY(0.35f);

        const ImVec2 min = ImGui::GetCursorScreenPos();
        if (ImGui::Selectable("##pg", p == current, 0, ImVec2(0, rowH)))
            viewer.GoToPage(p);

        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 imgMin(min.x + (availW - thumbW) * 0.5f, min.y + 10.0f);
        const ImVec2 imgMax(imgMin.x + thumbW, imgMin.y + thumbH);
        if (t.texture)
        {
            dl->AddImage((ImTextureID)(void *)(uintptr_t)t.texture, imgMin, imgMax);
        }
        else
        {
            dl->AddRectFilled(imgMin, imgMax, Col(ImVec4(1, 1, 1, 0.06f)), 2.0f);
        }
        dl->AddRect(imgMin, imgMax,
                    Col(p == current ? Theme::Accent : ImVec4(1, 1, 1, 0.12f)),
                    2.0f, 0, p == current ? 2.0f : 1.0f);

        const std::string label = std::to_string(p + 1);
        const ImVec2 ls = ImGui::CalcTextSize(label.c_str());
        dl->AddText(ImVec2(min.x + (availW - ls.x) * 0.5f, imgMax.y + 6.0f),
                    Col(p == current ? Theme::AccentHover : Theme::TextDim),
                    label.c_str());
        ImGui::PopID();
    }
    lastPage = current;
    ImGui::EndChild();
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
        ImGui::TextDisabled("Leave blank for a default name. The service date "
                            "defaults to the next Sunday.");
        ImGui::Spacing();
        if (PrimaryButton("Create", ImVec2(120.0f, 0.0f)) || enter)
        {
            size_t idx = ctx.setlists.CreateSetlist(newName);
            ui.selectedSetlistIndex = static_cast<int>(idx);
            ui.selectedItemIndex = -1;
            ui.setlistEditorOpen = true;
            ui.sidebarTab = SidebarTab::Setlists;
            MarkSetlistsDirty(ui);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (SecondaryButton("Cancel", ImVec2(120.0f, 0.0f)))
            ImGui::CloseCurrentPopup();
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

    static const char *kTabs[] = {"Library", "Setlists", "Pages"};
    int tab = static_cast<int>(ui.sidebarTab);
    if (SegmentedControl("##sidebarTabs", kTabs, 3, &tab,
                         ImGui::GetContentRegionAvail().x))
        ui.sidebarTab = static_cast<SidebarTab>(tab);
    ImGui::Spacing();

    switch (ui.sidebarTab)
    {
    case SidebarTab::Library:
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
    case SidebarTab::Pages:
        DrawPagesTab(ctx);
        break;
    }

    DrawModals(ctx);
    ImGui::End();
}
