#include <algorithm>
#include <climits>
#include <string>
#include <vector>

#include "imgui.h"
#include "pdf_library.h"
#include "setlist_gen.h"
#include "song_search.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
/** Search on the setlists screen; it looks through every folder. */
char g_query[128] = "";

/** Dropping a setlist on the last item moves it to the folder. */
void FolderDropTarget(AppContext &ctx, const std::string &folder)
{
    if (!ImGui::BeginDragDropTarget())
        return;
    if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(kDragSetlist))
    {
        const int index = *static_cast<const int *>(payload->Data);
        Later([&ctx, index, folder] { MoveSetlist(ctx, index, folder); });
    }
    ImGui::EndDragDropTarget();
}

void ChooseFolder(AppUiState &ui, const std::string &folder)
{
    ui.homeFolder = folder;
    g_query[0] = '\0';
}

void DrawFolderActions(AppContext &ctx, const std::string &folder)
{
    if (ImGui::MenuItem("New setlist here"))
        Later([&ctx, folder] { CreateSetlistAndOpen(ctx, folder); });
    if (ImGui::MenuItem("Rename"))
        ctx.ui.renameFolder = folder;
    if (DangerMenuItem("Delete folder, keep setlists"))
        Later([&ctx, folder] { DeleteFolder(ctx, folder); });
}

constexpr float kIconX = 9.0f;
constexpr float kLabelX = 31.0f;

/** A row in the panel: icon, label and an optional count. */
ListRowState PanelRow(const char *id, Icon icon, const char *label, bool chosen,
                      int count = -1)
{
    const float width = ImGui::GetWindowWidth();
    const float pad = PanelPadding();
    const ListRowState row =
        ListRow(id, width, RowHeight(), chosen ? &Theme::Hover : nullptr);
    DrawIcon(ImGui::GetWindowDrawList(), icon,
             ImVec2(row.min.x + pad + Ui(kIconX), row.min.y + row.height * 0.5f),
             Ui(18.0f),
             ImGui::GetColorU32(chosen ? Theme::Text : Theme::TextDim));
    float countW = 0.0f;
    if (count >= 0)
    {
        const std::string text = std::to_string(count);
        countW = ImGui::CalcTextSize(text.c_str()).x;
        RowText(row, width - pad - countW, countW + 1.0f, text.c_str(),
                Theme::TextDim);
    }
    if (label)
    {
        PushText(chosen ? TextStyle::Strong : TextStyle::Body);
        const float x = pad + Ui(kLabelX);
        RowText(row, x, width - pad - countW - Ui(12.0f) - x, label, Theme::Text);
        PopText();
    }
    EndRow(row);
    return row;
}

void DrawFolder(AppContext &ctx, size_t folderIndex)
{
    AppUiState &ui = ctx.ui;
    const std::string folder = ctx.setlists.GetFolders()[folderIndex].name;
    int count = 0;
    for (const Setlist &setlist : ctx.setlists.GetSetlists())
        count += setlist.GetFolder() == folder ? 1 : 0;

    ImGui::PushID("folder");
    ImGui::PushID(static_cast<int>(folderIndex));
    const bool chosen = ui.homeFolder == folder && !g_query[0];
    const ListRowState row =
        PanelRow("##folder", Icon::Folder, nullptr, chosen, count);
    FolderDropTarget(ctx, folder);

    const float x = PanelPadding() + Ui(kLabelX);
    EditOptions options;
    options.width = row.width - PanelPadding() - Ui(44.0f) - x;
    options.enabled = false;
    options.begin = ui.renameFolder == folder;
    if (options.begin)
    {
        // Leave a search, so that the folder being named is the one shown.
        ui.renameFolder.clear();
        ChooseFolder(ui, folder);
    }
    std::string name = folder;
    PushText(chosen ? TextStyle::Strong : TextStyle::Body);
    if (ImGui::CalcTextSize(name.c_str()).x > options.width)
        TooltipIfHovered(folder.c_str());
    ImGui::SetCursorScreenPos(
        ImVec2(row.min.x + x,
               row.min.y + (row.height - ImGui::GetTextLineHeight()) * 0.5f));
    if (EditableText("##name", name, options) == EditEvent::Finished &&
        !name.empty())
    {
        Later([&ctx, folderIndex, folder, name] {
            if (!ctx.setlists.RenameFolder(folderIndex, name))
                return;
            // The name may have been adjusted to stay unique.
            if (ctx.ui.homeFolder == folder)
                ctx.ui.homeFolder = ctx.setlists.GetFolders()[folderIndex].name;
            CommitEdit(ctx, "Rename folder");
        });
    }
    PopText();
    EndRow(row);

    if (row.clicked)
        ChooseFolder(ui, folder);
    if (BeginRowMenu(row, "##folderMenu"))
    {
        DrawFolderActions(ctx, folder);
        ImGui::EndPopup();
    }
    ImGui::PopID();
    ImGui::PopID();
}

constexpr float kSetlistRowHeight = 78.0f;

std::string SongNames(const Setlist &setlist, const char *separator)
{
    std::string text;
    for (const SetlistItem &item : setlist.GetItems())
    {
        if (!text.empty())
            text += separator;
        text += DisplayName(item.name);
    }
    return text;
}

/** What the list shows. Only worked out again when something changed. */
struct ShownSetlists
{
    unsigned int revision = UINT_MAX;
    std::string query;
    std::string folder;
    /** Songs of every setlist, by index. */
    std::vector<std::string> songs;
    /** Indices of the setlists to list. */
    std::vector<size_t> indices;
};
ShownSetlists g_shown;

void UpdateShown(const AppContext &ctx)
{
    ShownSetlists &shown = g_shown;
    const std::string &folder = ctx.ui.homeFolder;
    const bool changed = shown.revision != ctx.ui.setlistsRevision;
    if (!changed && shown.query == g_query && shown.folder == folder)
        return;
    shown.revision = ctx.ui.setlistsRevision;
    shown.query = g_query;
    shown.folder = folder;

    const auto &setlists = ctx.setlists.GetSetlists();
    if (changed)
    {
        shown.songs.clear();
        for (const Setlist &setlist : setlists)
            shown.songs.push_back(SongNames(setlist, ", "));
    }
    if (g_query[0])
    {
        std::vector<std::string> names;
        std::vector<std::string> songs;
        for (const Setlist &setlist : setlists)
        {
            names.push_back(setlist.GetName());
            songs.push_back(SongNames(setlist, "\n"));
        }
        shown.indices = SearchNames(names, songs, g_query);
        return;
    }
    shown.indices.clear();
    for (size_t i = 0; i < setlists.size(); i++)
    {
        if (folder.empty() || setlists[i].GetFolder() == folder)
            shown.indices.push_back(i);
    }
}

/** Name, songs, and either a count or what can be done with the setlist. */
void DrawSetlistRow(AppContext &ctx, int index, bool showFolder)
{
    AppUiState &ui = ctx.ui;
    const Setlist &setlist = ctx.setlists.GetSetlists()[static_cast<size_t>(index)];
    const float width = ImGui::GetWindowWidth();
    const float pad = Ui(28.0f);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImGui::PushID(static_cast<int>(setlist.GetId()));

    const ListRowState row = ListRow("##setlist", width, Ui(kSetlistRowHeight));
    DragSource(kDragSetlist, index, setlist.GetName());
    dl->AddLine(ImVec2(row.min.x, row.Bottom()),
                ImVec2(row.min.x + width, row.Bottom()),
                ImGui::GetColorU32(ImGuiCol_Separator));

    const bool menuOpen = ImGui::IsPopupOpen("##rowMenu");
    float right = width - pad;
    bool openMenu = row.hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right);
    if (row.hovered || menuOpen)
    {
        const float more = Ui(32.0f);
        right -= more - Ui(6.0f);
        ImGui::SetCursorScreenPos(ImVec2(
            row.min.x + right, row.min.y + (row.height - more) * 0.5f));
        openMenu |= MoreButton("##more", "More");
        if (setlist.GetItemCount() > 0)
        {
            const float buttonW = ButtonWidth("Perform");
            const float buttonH = Ui(40.0f);
            right -= buttonW + Ui(8.0f);
            ImGui::SetCursorScreenPos(ImVec2(
                row.min.x + right, row.min.y + (row.height - buttonH) * 0.5f));
            if (PrimaryButton("Perform", ImVec2(buttonW, buttonH)))
                Later([&ctx, index] {
                    OpenSetlist(ctx, index);
                    EnterPerformMode(ctx);
                });
        }
    }
    else
    {
        const std::string count = CountText(setlist.GetItemCount(), "song");
        right -= ImGui::CalcTextSize(count.c_str()).x;
        const float y =
            row.min.y + (row.height - ImGui::GetTextLineHeight()) * 0.5f;
        dl->AddText(ImVec2(row.min.x + right, y),
                    ImGui::GetColorU32(Theme::TextDim), count.c_str());
        if (showFolder && !setlist.GetFolder().empty())
        {
            const float folderW = (std::min)(
                Ui(150.0f), ImGui::CalcTextSize(setlist.GetFolder().c_str()).x);
            // A fixed column keeps the folders in line with each other.
            const float x = width - pad - Ui(270.0f);
            if (x > width * 0.45f)
            {
                right = x;
                DrawIcon(dl, Icon::Folder,
                         ImVec2(row.min.x + x + Ui(8.0f),
                                row.min.y + row.height * 0.5f),
                         Ui(16.0f), ImGui::GetColorU32(Theme::TextDim));
                TextClipped(dl, ImVec2(row.min.x + x + Ui(26.0f), y),
                            folderW + 1.0f, ImGui::GetColorU32(Theme::TextDim),
                            setlist.GetFolder().c_str());
            }
        }
    }

    const float textW = right - pad - Ui(20.0f);
    EditOptions options;
    options.width = textW;
    options.enabled = false;
    options.begin = ui.renameId == setlist.GetId();
    if (options.begin)
        ui.renameId = 0;
    std::string name = setlist.GetName();
    PushText(TextStyle::RowTitle);
    ImGui::SetCursorScreenPos(ImVec2(row.min.x + pad, row.min.y + Ui(14.0f)));
    const EditEvent event = EditableText("##name", name, options);
    PopText();
    HandleSetlistRename(ctx, event, index, name);
    const std::string &songs = g_shown.songs[static_cast<size_t>(index)];
    TextClipped(dl, ImVec2(row.min.x + pad, row.min.y + Ui(41.0f)), textW,
                ImGui::GetColorU32(Theme::TextDim),
                setlist.GetItemCount() == 0 ? "No songs yet" : songs.c_str());

    if (row.clicked)
        Later([&ctx, index] { OpenSetlist(ctx, index); });
    if (openMenu)
        ImGui::OpenPopup("##rowMenu");
    if (ImGui::BeginPopup("##rowMenu"))
    {
        if (ImGui::MenuItem("Open"))
            Later([&ctx, index] { OpenSetlist(ctx, index); });
        DrawSetlistActions(ctx, index);
        ImGui::EndPopup();
    }
    EndRow(row);
    ImGui::PopID();
}

void NewSetlistButton(AppContext &ctx, float height)
{
    if (PrimaryButton("New setlist",
                      ImVec2(ButtonWidth("New setlist", Icon::Plus), height),
                      Icon::Plus))
        Later([&ctx, folder = g_query[0] ? std::string() : ctx.ui.homeFolder] {
            CreateSetlistAndOpen(ctx, folder);
        });
}

void DrawNoSetlists(AppContext &ctx)
{
    const ImVec2 size = ImGui::GetWindowSize();
    const bool any = ctx.setlists.GetSetlistCount() > 0;
    const char *title = any ? "This folder is empty" : "Make your first setlist";
    const char *hint =
        any ? "Drag a setlist onto its name, or make a new one here."
            : "Then add songs from your charts folder.";
    const auto centered = [&](const char *text, float y, const ImVec4 &color) {
        const std::string fitted = FitText(text, size.x - Ui(40.0f));
        ImGui::SetCursorPos(ImVec2(
            (size.x - ImGui::CalcTextSize(fitted.c_str()).x) * 0.5f, y));
        ImGui::TextColored(color, "%s", fitted.c_str());
    };
    const float y = size.y * 0.36f;
    PushText(TextStyle::PanelTitle);
    centered(title, y, Theme::Text);
    PopText();
    centered(hint, y + Ui(34.0f), Theme::TextDim);
    const float buttonW = ButtonWidth("New setlist", Icon::Plus);
    ImGui::SetCursorPos(ImVec2((size.x - buttonW) * 0.5f, y + Ui(76.0f)));
    NewSetlistButton(ctx, Ui(42.0f));
}
} // namespace

void DrawFolders(AppContext &ctx, float footerH)
{
    AppUiState &ui = ctx.ui;
    const float pad = PanelPadding();
    const float width = ImGui::GetWindowWidth();
    // The folder may have gone through undo or in its own menu.
    if (!ui.homeFolder.empty() && ctx.setlists.FindFolder(ui.homeFolder) < 0)
        ui.homeFolder.clear();

    ImGui::SetCursorPos(ImVec2(pad, Ui(16.0f)));
    PushText(TextStyle::SetlistName);
    ImGui::TextUnformatted("Setlists");
    PopText();

    // The charts folder stays at the bottom, below everything that scrolls.
    const float songsH = RowHeight() + Ui(8.0f);
    const float top = Ui(66.0f);
    const float bottom = ImGui::GetWindowHeight() - footerH - songsH;
    ImGui::SetCursorPos(ImVec2(0.0f, top));
    ImGui::BeginChild("##folders", ImVec2(width, bottom - top));
    if (PanelRow("##all", Icon::List, "All setlists",
                 ui.homeFolder.empty() && !g_query[0],
                 static_cast<int>(ctx.setlists.GetSetlistCount()))
            .clicked)
        ChooseFolder(ui, "");
    FolderDropTarget(ctx, "");

    ImGui::SetCursorPos(ImVec2(pad, ImGui::GetCursorPosY() + Ui(16.0f)));
    PushText(TextStyle::Secondary);
    ImGui::TextDisabled("Folders");
    PopText();
    ImGui::SetCursorPos(ImVec2(0.0f, ImGui::GetCursorPosY() + Ui(6.0f)));
    for (size_t i = 0; i < ctx.setlists.GetFolders().size(); i++)
        DrawFolder(ctx, i);
    if (PanelRow("##newFolder", Icon::Plus, "New folder", false).clicked)
        Later([&ctx] { CreateFolderAndRename(ctx); });
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
    ImGui::EndChild();

    const ImVec2 window = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddLine(
        ImVec2(window.x, window.y + bottom),
        ImVec2(window.x + width, window.y + bottom),
        ImGui::GetColorU32(ImGuiCol_Separator));
    ImGui::SetCursorPos(ImVec2(0.0f, bottom + Ui(4.0f)));
    if (ctx.library.IsLoaded())
    {
        if (PanelRow("##songs", Icon::Note, "All songs", false,
                     static_cast<int>(ctx.library.GetFileCount()))
                .clicked)
            ui.panelView = PanelView::AllSongs;
    }
    else if (PanelRow("##songs", Icon::Note, "Choose your charts folder", false)
                 .clicked)
    {
        Later([&ctx] { OpenLibraryFolder(ctx); });
    }
}

void DrawSetlists(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    const float width = ImGui::GetWindowWidth();
    const float height = ImGui::GetWindowHeight();
    const float pad = Ui(28.0f);
    const float buttonH = Ui(40.0f);
    const float barY = Ui(26.0f);
    const float gap = Ui(12.0f);

    // From the right: New setlist, then search, then the title in what is left
    float x = width - pad - ButtonWidth("New setlist", Icon::Plus);
    ImGui::SetCursorPos(ImVec2(x, barY));
    NewSetlistButton(ctx, buttonH);
    float left = pad;
    if (!ui.panelVisible)
    {
        const float size = Ui(34.0f);
        ImGui::SetCursorPos(ImVec2(left - Ui(8.0f), barY + (buttonH - size) * 0.5f));
        if (IconButton("##showPanel", Icon::Panel, "Show folders (" SC("B") ")",
                       false, size))
            Later([&ctx] { TogglePanel(ctx); });
        left += size + Ui(6.0f);
    }
    // A very narrow window has no room for the title; the panel still marks what
    // is shown.
    const bool showTitle = x - left > Ui(300.0f);
    const float searchW =
        showTitle ? (std::min)(Ui(240.0f), (x - left) * 0.5f)
                  : (std::max)(Ui(40.0f), x - gap - left);
    x -= searchW + gap;
    ImGui::SetCursorPos(
        ImVec2(x, barY + (buttonH - ImGui::GetFrameHeight()) * 0.5f));
    SearchField("##searchSetlists", "Search setlists", g_query, sizeof(g_query),
                searchW);

    const bool searching = g_query[0] != '\0';
    const bool inFolder = !searching && !ui.homeFolder.empty();
    const std::string title = searching ? "Search results"
                              : inFolder ? ui.homeFolder
                                         : "All setlists";
    if (showTitle)
    {
        const float more = Ui(32.0f);
        PushText(TextStyle::SetlistName);
        const std::string fitted =
            FitText(title, x - gap - left - (inFolder ? more + Ui(8.0f) : 0.0f));
        const float titleW = ImGui::CalcTextSize(fitted.c_str()).x;
        ImGui::SetCursorPos(
            ImVec2(left, barY + (buttonH - ImGui::GetTextLineHeight()) * 0.5f));
        ImGui::TextUnformatted(fitted.c_str());
        PopText();
        if (inFolder)
        {
            ImGui::SetCursorPos(ImVec2(left + titleW + Ui(8.0f),
                                       barY + (buttonH - more) * 0.5f));
            if (MoreButton("##folderMore", "Folder options"))
                ImGui::OpenPopup("##folderMenu");
            if (ImGui::BeginPopup("##folderMenu"))
            {
                DrawFolderActions(ctx, ui.homeFolder);
                ImGui::EndPopup();
            }
        }
    }

    const float top = Ui(88.0f);
    const ImVec2 window = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddLine(
        ImVec2(window.x, window.y + top - 1.0f),
        ImVec2(window.x + width, window.y + top - 1.0f),
        ImGui::GetColorU32(ImGuiCol_Separator));

    UpdateShown(ctx);
    const std::vector<size_t> &shown = g_shown.indices;

    ImGui::SetCursorPos(ImVec2(0.0f, top));
    ImGui::BeginChild("##setlists", ImVec2(width, height - top));
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(shown.size()), Ui(kSetlistRowHeight));
    while (clipper.Step())
    {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
            DrawSetlistRow(ctx, static_cast<int>(shown[static_cast<size_t>(i)]),
                           !inFolder);
    }
    if (shown.empty() && searching)
    {
        ImGui::SetCursorPos(ImVec2(pad, Ui(24.0f)));
        ImGui::TextDisabled("No setlist or song has those words");
    }
    else if (shown.empty())
    {
        DrawNoSetlists(ctx);
    }
    else
    {
        ImGui::Dummy(ImVec2(1.0f, 1.0f));
    }
    ImGui::EndChild();
}
