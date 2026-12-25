#include <algorithm>
#include <string>
#include <vector>

#include "imgui.h"
#include "setlist_gen.h"
#include "setlist_history.h"
#include "song_search.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
constexpr size_t kSearchAbove = 10;

/** Dropping a setlist on the last item moves it to the folder. */
void FolderDropTarget(AppContext &ctx, const std::string &folder)
{
    if (!ImGui::BeginDragDropTarget())
        return;
    if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(kDragSetlist))
    {
        const int index = *static_cast<const int *>(payload->Data);
        Later([&ctx, index, folder] {
            const Setlist *setlist =
                ctx.setlists.GetSetlist(static_cast<size_t>(index));
            if (setlist && setlist->GetFolder() != folder &&
                ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(index),
                                                 folder))
                CommitEdit(ctx, "Move setlist");
        });
    }
    ImGui::EndDragDropTarget();
}

/** Opens on right-click of the row; call EndPopup if it returns true. */
bool BeginRowMenu(const ListRowState &row)
{
    if (row.hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
        ImGui::OpenPopup("##rowMenu");
    return ImGui::BeginPopup("##rowMenu");
}

/** A name that is only edited through the Rename action. */
EditEvent RowName(const ListRowState &row, float x, float width,
                  std::string &name, bool &begin)
{
    ImGui::SetCursorScreenPos(
        ImVec2(row.min.x + x,
               row.min.y + (row.height - ImGui::GetTextLineHeight()) * 0.5f));
    EditOptions options;
    options.width = width;
    options.enabled = false;
    options.begin = begin;
    begin = false;
    const EditEvent event = EditableText("##name", name, options);
    ImGui::SetCursorScreenPos(ImVec2(row.min.x, row.Bottom()));
    return event;
}

void DrawSetlistRow(AppContext &ctx, int index, float x)
{
    AppUiState &ui = ctx.ui;
    const Setlist &setlist = ctx.setlists.GetSetlists()[static_cast<size_t>(index)];
    const float width = ImGui::GetWindowWidth();
    const float pad = PanelPadding();
    ImGui::PushID(static_cast<int>(setlist.GetId()));

    const ListRowState row = ListRow("##setlist", width, RowHeight());
    DragSource(kDragSetlist, index, setlist.GetName());
    FolderDropTarget(ctx, setlist.GetFolder());

    PushText(TextStyle::Secondary);
    const std::string count = setlist.GetItemCount() == 0
                                  ? "Empty"
                                  : CountText(setlist.GetItemCount(), "song");
    const float countW = ImGui::CalcTextSize(count.c_str()).x;
    RowText(row, width - pad - countW, countW + 1.0f, count.c_str(),
            Theme::TextDim);
    PopText();

    const float nameW = width - pad - countW - Ui(16.0f) - x;
    const bool active = ctx.setlists.GetActiveSetlistIndex() == index;
    PushText(active ? TextStyle::Strong : TextStyle::Body);
    if (ImGui::CalcTextSize(setlist.GetName().c_str()).x > nameW)
        TooltipIfHovered(setlist.GetName().c_str());
    std::string name = setlist.GetName();
    bool rename = ui.renameId == setlist.GetId();
    if (rename)
        ui.renameId = 0;
    const EditEvent event = RowName(row, x, nameW, name, rename);
    PopText();
    if (event == EditEvent::Finished && !name.empty())
    {
        Later([&ctx, index, name] {
            ctx.setlists.GetSetlist(static_cast<size_t>(index))->SetName(name);
            CommitEdit(ctx, "Rename setlist");
        });
    }

    if (row.clicked)
        Later([&ctx, index] { OpenSetlist(ctx, index); });
    if (BeginRowMenu(row))
    {
        if (ImGui::MenuItem("Open"))
            Later([&ctx, index] { OpenSetlist(ctx, index); });
        DrawSetlistActions(ctx, index);
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

void DrawFolder(AppContext &ctx, size_t folderIndex)
{
    AppUiState &ui = ctx.ui;
    const SetlistFolder &folder = ctx.setlists.GetFolders()[folderIndex];
    const auto &setlists = ctx.setlists.GetSetlists();
    size_t count = 0;
    for (const Setlist &setlist : setlists)
        count += setlist.GetFolder() == folder.name ? 1 : 0;

    const float width = ImGui::GetWindowWidth();
    const float pad = PanelPadding();
    ImGui::PushID("folder");
    ImGui::PushID(static_cast<int>(folderIndex));
    const ListRowState row = ListRow("##folder", width, RowHeight());
    FolderDropTarget(ctx, folder.name);

    const ImU32 iconColor = ImGui::GetColorU32(Theme::Text);
    DrawIcon(ImGui::GetWindowDrawList(), folder.expanded ? Icon::Down : Icon::Next,
             ImVec2(row.min.x + pad + Ui(8.0f), row.min.y + row.height * 0.5f),
             Ui(15.0f), iconColor);

    float countW = 0.0f;
    if (!folder.expanded || count == 0)
    {
        PushText(TextStyle::Secondary);
        const std::string text =
            count == 0 ? "Empty" : CountText(count, "setlist");
        countW = ImGui::CalcTextSize(text.c_str()).x;
        RowText(row, width - pad - countW, countW + 1.0f, text.c_str(),
                Theme::TextDim);
        PopText();
    }

    const float x = pad + Ui(24.0f);
    const float nameW = width - pad - countW - Ui(16.0f) - x;
    if (ImGui::CalcTextSize(folder.name.c_str()).x > nameW)
        TooltipIfHovered(folder.name.c_str());
    std::string name = folder.name;
    bool rename = ui.renameFolder == folder.name;
    if (rename)
        ui.renameFolder.clear();
    if (RowName(row, x, nameW, name, rename) == EditEvent::Finished &&
        !name.empty())
    {
        Later([&ctx, folderIndex, name] {
            if (ctx.setlists.RenameFolder(folderIndex, name))
                CommitEdit(ctx, "Rename folder");
        });
    }

    if (row.clicked)
    {
        ctx.setlists.SetFolderExpanded(folderIndex, !folder.expanded);
        CommitTyping(ctx);
        ctx.history.Amend();
        MarkSetlistsDirty(ui);
    }
    if (BeginRowMenu(row))
    {
        if (ImGui::MenuItem("New setlist here"))
            Later([&ctx, folderName = folder.name] {
                CreateSetlistAndOpen(ctx, folderName);
            });
        if (ImGui::MenuItem("Rename"))
            ui.renameFolder = folder.name;
        if (ImGui::MenuItem("Delete folder, keep setlists"))
        {
            Later([&ctx, folderIndex, folderName = folder.name] {
                if (ctx.setlists.RemoveFolder(folderIndex))
                    CommitEdit(ctx, "Deleted " + folderName, true);
            });
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    ImGui::PopID();

    if (!folder.expanded)
        return;
    for (size_t i = 0; i < setlists.size(); i++)
    {
        if (setlists[i].GetFolder() == folder.name)
            DrawSetlistRow(ctx, static_cast<int>(i), x);
    }
}
} // namespace

void DrawSetlistsHome(AppContext &ctx, float footerH)
{
    const auto &setlists = ctx.setlists.GetSetlists();
    const float pad = PanelPadding();
    const float width = ImGui::GetWindowWidth();

    ImGui::SetCursorPos(ImVec2(pad, Ui(36.0f)));
    PushText(TextStyle::SetlistName);
    ImGui::TextUnformatted("Setlists");
    PopText();

    static char query[128] = "";
    float top = Ui(87.0f);
    if (setlists.size() > kSearchAbove)
    {
        ImGui::SetCursorPos(ImVec2(pad, top));
        SearchField("##searchSetlists", "Search setlists", query, sizeof(query),
                    width - pad * 2.0f);
        top += ImGui::GetFrameHeight() + Ui(10.0f);
    }
    else
    {
        query[0] = '\0';
    }

    ImGui::SetCursorPos(ImVec2(0.0f, top));
    ImGui::BeginChild("##setlists",
                      ImVec2(width, ImGui::GetWindowHeight() - top - footerH));
    if (query[0])
    {
        std::vector<std::string> names;
        for (const Setlist &setlist : setlists)
            names.push_back(setlist.GetName());
        const std::vector<size_t> found = SearchNames(names, query);
        for (size_t index : found)
            DrawSetlistRow(ctx, static_cast<int>(index), pad);
        if (found.empty())
        {
            ImGui::SetCursorPosX(pad);
            ImGui::TextDisabled("No setlist has that name");
        }
    }
    else
    {
        for (size_t i = 0; i < ctx.setlists.GetFolders().size(); i++)
            DrawFolder(ctx, i);
        for (size_t i = 0; i < setlists.size(); i++)
        {
            if (setlists[i].GetFolder().empty())
                DrawSetlistRow(ctx, static_cast<int>(i), pad);
        }
        // Dropping below the list takes a setlist out of its folder.
        const ImVec2 rest = ImGui::GetContentRegionAvail();
        ImGui::Dummy(ImVec2(width, (std::max)(1.0f, rest.y)));
        FolderDropTarget(ctx, "");
    }
    ImGui::EndChild();
}
