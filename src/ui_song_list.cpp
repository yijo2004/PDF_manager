#include <algorithm>
#include <climits>
#include <set>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "song_search.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
/** Search text and results, one for each place the list is shown. */
struct ListState
{
    char query[128] = "";
    std::string shownQuery;
    unsigned int shownRevision = UINT_MAX;
    std::vector<std::string> names;
    std::vector<size_t> results;
    bool searchActive = false;
    /** Add mode: position in the results that Enter adds, or -1. */
    int highlight = -1;
    bool scrollToHighlight = false;
};
ListState g_lists[2];
bool g_focusSearch = false;

void UpdateResults(const PdfLibrary &library, ListState &state)
{
    const bool newFiles = state.shownRevision != library.GetRevision();
    if (!newFiles && state.shownQuery == state.query)
        return;
    if (newFiles)
    {
        state.names.clear();
        for (const PdfEntry &file : library.GetFiles())
            state.names.push_back(DisplayName(file.filename));
        state.shownRevision = library.GetRevision();
    }
    state.shownQuery = state.query;
    state.results = SearchNames(state.names, state.query);
    // Enter adds the best match, but nothing before a search.
    state.highlight = state.query[0] && !state.results.empty() ? 0 : -1;
    state.scrollToHighlight = true;
}

void AddToEnd(AppContext &ctx, size_t file)
{
    Later([&ctx, file] {
        int index = -1;
        if (const Setlist *setlist = OpenedSetlist(ctx, &index))
            AddSong(ctx, index, setlist->GetItemCount(), file);
    });
}

void AddToSetlistMenu(AppContext &ctx, const ListRowState &row, size_t file)
{
    if (row.hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
        ImGui::OpenPopup("##songMenu");
    if (!ImGui::BeginPopup("##songMenu"))
        return;
    if (ImGui::BeginMenu("Add to setlist"))
    {
        const auto &setlists = ctx.setlists.GetSetlists();
        for (size_t i = 0; i < setlists.size(); i++)
        {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::MenuItem(setlists[i].GetName().c_str()))
                Later([&ctx, i, file] {
                    if (const Setlist *setlist = ctx.setlists.GetSetlist(i))
                        AddSong(ctx, static_cast<int>(i), setlist->GetItemCount(),
                                file);
                });
            ImGui::PopID();
        }
        if (!setlists.empty())
            ImGui::Separator();
        if (ImGui::MenuItem("New setlist"))
            Later([&ctx, file] {
                AddSong(ctx, CreateSetlistAndOpen(ctx, ""), 0, file);
            });
        ImGui::EndMenu();
    }
    ImGui::EndPopup();
}

void DrawFile(AppContext &ctx, SongListMode mode, ListState &state, int position,
              const std::set<std::string> &inSetlist)
{
    const size_t file = state.results[static_cast<size_t>(position)];
    const PdfEntry &entry = ctx.library.GetFiles()[file];
    const std::string &name = state.names[file];
    const bool add = mode == SongListMode::Add;
    const float width = ImGui::GetWindowWidth();
    const float pad = PanelPadding();

    SongColumns columns = SetlistColumns(width, pad);
    if (add)
    {
        // Leaves room at the right for "In setlist"
        columns.key = width - Ui(176.0f);
        columns.nameW = columns.key - columns.name - Ui(16.0f);
        columns.keyW = Ui(34.0f);
        columns.tempo = width - Ui(138.0f);
    }

    ImGui::PushID(static_cast<int>(file));
    const bool open = ctx.viewer.GetFilepath() == entry.fullPath;
    const bool current = !add && open;
    const bool highlighted = add && state.highlight == position;
    const ImVec4 *fill = current ? &Theme::Current
                                 : highlighted ? &Theme::Hover : nullptr;
    const ListRowState row = ListRow("##file", width, RowHeight(), fill);
    if (ImGui::CalcTextSize(name.c_str()).x > columns.nameW)
        TooltipIfHovered(name.c_str());
    if (add)
        DragSource(kDragLibrarySong, static_cast<int>(file), name);

    const ImVec4 text = current ? Theme::OnCurrent : Theme::Text;
    const ImVec4 dim = current ? Theme::OnCurrent : Theme::TextDim;
    PushText(current ? TextStyle::Strong : TextStyle::Body);
    RowText(row, columns.name, columns.nameW, name.c_str(), text);
    PopText();
    if (const SongDetails *details = ctx.setlists.GetSongDetails(entry.fullPath))
    {
        PushText(TextStyle::Strong);
        RowText(row, columns.key, columns.keyW, details->key.c_str(), text);
        PopText();
        if (details->bpm > 0)
            RowText(row, columns.tempo, columns.tempoW,
                    std::to_string(details->bpm).c_str(), dim, !add);
    }

    if (!add)
    {
        if (row.clicked)
            Later([&ctx, file] { OpenLibraryFile(ctx, file); });
        AddToSetlistMenu(ctx, row, file);
        ImGui::SetCursorScreenPos(ImVec2(row.min.x, row.Bottom()));
        ImGui::PopID();
        return;
    }

    bool addClicked = false;
    if (row.hovered || highlighted)
    {
        PushText(TextStyle::Strong);
        const float textW = ImGui::CalcTextSize("Add").x;
        RowText(row, width - pad - textW, textW + 1.0f, "Add", Theme::Text);
        PopText();
        const float hitW = textW + pad + Ui(16.0f);
        ImGui::SetCursorScreenPos(ImVec2(row.min.x + width - hitW, row.min.y));
        addClicked = ImGui::InvisibleButton("##add", ImVec2(hitW, row.height));
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    else if (inSetlist.count(entry.fullPath))
    {
        PushText(TextStyle::Secondary);
        const float textW = ImGui::CalcTextSize("In setlist").x;
        RowText(row, width - pad - textW, textW + 1.0f, "In setlist",
                Theme::TextDim);
        PopText();
    }
    if (addClicked || row.doubleClicked)
        AddToEnd(ctx, file);
    if (row.clicked || addClicked)
        state.highlight = position;
    if (row.clicked)
        Later([&ctx, file] { PreviewSong(ctx, file); });
    ImGui::SetCursorScreenPos(ImVec2(row.min.x, row.Bottom()));
    ImGui::PopID();
}

/** Up, Down and Enter work in the search field and right after a click. */
void HandleListKeys(AppContext &ctx, ListState &state, bool searchWasActive)
{
    if (PopupOpen() || IsEditingText() ||
        (ImGui::GetIO().WantTextInput && !searchWasActive))
        return;
    const int count = static_cast<int>(state.results.size());
    const int step = (ImGui::IsKeyPressed(ImGuiKey_DownArrow) ? 1 : 0) -
                     (ImGui::IsKeyPressed(ImGuiKey_UpArrow) ? 1 : 0);
    if (step != 0 && count > 0)
    {
        state.highlight = std::clamp(state.highlight + step, 0, count - 1);
        state.scrollToHighlight = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
    {
        if (state.highlight >= 0 && state.highlight < count)
            AddToEnd(ctx, state.results[static_cast<size_t>(state.highlight)]);
        g_focusSearch = true; // Enter leaves the field; keep typing
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        Later([&ctx] { CloseAddSongs(ctx); });
}
} // namespace

void DrawSongList(AppContext &ctx, SongListMode mode, float footerH)
{
    const bool add = mode == SongListMode::Add;
    ListState &state = g_lists[add ? 1 : 0];
    const float pad = PanelPadding();
    const float width = ImGui::GetWindowWidth();

    if (add)
    {
        ImGui::SetCursorPos(ImVec2(pad, Ui(22.0f)));
        PushText(TextStyle::PanelTitle);
        ImGui::TextUnformatted("Add songs");
        PopText();
        ImGui::SetCursorPos(ImVec2(pad, Ui(50.0f)));
    }
    else
    {
        DrawBackLink(ctx, "Setlists", Icon::None);
        ImGui::SetCursorPos(ImVec2(pad, Ui(38.0f)));
        PushText(TextStyle::SetlistName);
        ImGui::TextUnformatted("All songs");
        PopText();
        ImGui::SetCursorPos(ImVec2(pad, Ui(78.0f)));
    }

    if (!ctx.library.IsLoaded())
    {
        if (add)
        {
            ImGui::SetCursorPos(ImVec2(pad, Ui(62.0f)));
            if (PrimaryButton("Choose your charts folder",
                              ImVec2(width - pad * 2.0f, Ui(40.0f))))
                Later([&ctx] { OpenLibraryFolder(ctx); });
        }
        return;
    }

    PushText(TextStyle::Secondary);
    const std::string count =
        (add ? std::to_string(ctx.library.GetFileCount())
             : CountText(ctx.library.GetFileCount(), "song")) +
        " in " + ComposeHangul(ctx.library.GetFolderName());
    ImGui::TextDisabled("%s", FitText(count, width - pad * 2.0f).c_str());
    PopText();

    const float searchY = add ? Ui(85.0f) : Ui(108.0f);
    ImGui::SetCursorPos(ImVec2(pad, searchY));
    const bool searchWasActive = state.searchActive;
    if (add && g_focusSearch && !IsEditingText() && ctx.ui.renameId == 0)
    {
        ImGui::SetKeyboardFocusHere();
        g_focusSearch = false;
    }
    SearchField("##search", "Search songs", state.query, sizeof(state.query),
                width - pad * 2.0f);
    state.searchActive = ImGui::IsItemActive();
    UpdateResults(ctx.library, state);
    if (add)
        HandleListKeys(ctx, state, searchWasActive);

    const float top = searchY + ImGui::GetFrameHeight() + Ui(9.0f);
    ImGui::SetCursorPos(ImVec2(0.0f, top));
    ImGui::BeginChild("##files",
                      ImVec2(width, ImGui::GetWindowHeight() - top - footerH));
    std::set<std::string> inSetlist;
    if (add)
    {
        if (const Setlist *setlist = OpenedSetlist(ctx))
        {
            for (const SetlistItem &item : setlist->GetItems())
                inSetlist.insert(item.fullPath);
        }
    }

    if (state.results.empty())
    {
        ImGui::SetCursorPosX(pad);
        ImGui::TextDisabled("%s", state.query[0] ? "No song has those words"
                                                 : "No PDFs in this folder");
    }
    if (state.scrollToHighlight && state.highlight >= 0)
    {
        const float rowTop = static_cast<float>(state.highlight) * RowHeight();
        const float viewH = ImGui::GetWindowHeight();
        if (rowTop < ImGui::GetScrollY())
            ImGui::SetScrollY(rowTop);
        else if (rowTop + RowHeight() > ImGui::GetScrollY() + viewH)
            ImGui::SetScrollY(rowTop + RowHeight() - viewH);
    }
    state.scrollToHighlight = false;

    // Arrow keys move the highlight here, not the keyboard focus.
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, add);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(state.results.size()), RowHeight());
    while (clipper.Step())
    {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
            DrawFile(ctx, mode, state, i, inSetlist);
    }
    ImGui::PopItemFlag();
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
    ImGui::EndChild();
}

void RenderAddSongs(AppContext &ctx, const Layout &l)
{
    static bool wasOpen = false;
    if (l.addSongsW <= 0.0f)
    {
        wasOpen = false;
        return;
    }
    if (!wasOpen)
    {
        g_lists[1].query[0] = '\0';
        g_lists[1].highlight = -1;
        g_focusSearch = true;
        wasOpen = true;
    }

    ImGui::SetNextWindowPos(ImVec2(l.AddSongsX(), l.origin.y));
    ImGui::SetNextWindowSize(ImVec2(l.addSongsW, l.size.y));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::AddPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##AddSongs", nullptr, kPaneFlags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    // Delete and Backspace belong to the setlist only until a click in here.
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        ctx.ui.focusedItemId = 0;
    DrawSongList(ctx, SongListMode::Add, 0.0f);
    ImGui::End();
}
