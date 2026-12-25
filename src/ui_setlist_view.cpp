#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"
#include "pdf_library.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
void DrawHeader(AppContext &ctx, const Setlist &setlist, int index)
{
    AppUiState &ui = ctx.ui;
    const float pad = PanelPadding();
    const float width = ImGui::GetWindowWidth();
    if (setlist.GetFolder().empty())
        DrawBackLink(ctx, "All setlists", Icon::None);
    else
        DrawBackLink(ctx, setlist.GetFolder(), Icon::Folder);

    ImGui::SetCursorPos(ImVec2(pad, Ui(38.0f)));
    EditOptions options;
    options.width = width - pad * 2.0f;
    options.begin = ui.renameId == setlist.GetId();
    if (options.begin)
        ui.renameId = 0;
    std::string name = setlist.GetName();
    PushText(TextStyle::SetlistName);
    const EditEvent event = EditableText("##setlistName", name, options);
    PopText();
    HandleNameEdit(ctx, event, "Rename setlist", name, [&ctx, index, name] {
        ctx.setlists.GetSetlist(static_cast<size_t>(index))->SetName(name);
    });

    ImGui::SetCursorPos(ImVec2(pad, Ui(78.0f)));
    PushText(TextStyle::Secondary);
    ImGui::TextDisabled("%s", CountText(setlist.GetItemCount(), "song").c_str());
    PopText();
}

void SongMenu(AppContext &ctx, const ListRowState &row, int setlistIndex,
              int itemIndex, int itemCount, uint64_t id)
{
    if (row.hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
        ImGui::OpenPopup("##songMenu");
    if (!ImGui::BeginPopup("##songMenu"))
        return;
    const auto moveTo = [&](int target) {
        Later([&ctx, setlistIndex, itemIndex, target] {
            if (ctx.setlists.MoveItem(static_cast<size_t>(setlistIndex),
                                      static_cast<size_t>(itemIndex),
                                      static_cast<size_t>(target)))
                CommitEdit(ctx, "Move song");
        });
    };
    if (ImGui::MenuItem("Rename"))
        ctx.ui.renameId = id;
    if (ImGui::MenuItem("Move to top", nullptr, false, itemIndex > 0))
        moveTo(0);
    if (ImGui::MenuItem("Move to bottom", nullptr, false,
                        itemIndex < itemCount - 1))
        moveTo(itemCount - 1);
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::Danger);
    if (ImGui::MenuItem("Remove", "Delete"))
        Later([&ctx, setlistIndex, itemIndex] {
            RemoveSong(ctx, setlistIndex, itemIndex);
        });
    ImGui::PopStyleColor();
    ImGui::EndPopup();
}

void DrawSong(AppContext &ctx, const Setlist &setlist, int setlistIndex,
              int itemIndex)
{
    AppUiState &ui = ctx.ui;
    const SetlistItem &item = setlist.GetItems()[static_cast<size_t>(itemIndex)];
    const float width = ImGui::GetWindowWidth();
    const SongColumns columns =
        SetlistColumns(width, Ui(58.0f), !item.notes.empty());
    const bool current = !ui.previewing &&
                         ctx.setlists.GetActiveSetlistIndex() == setlistIndex &&
                         ctx.setlists.GetActiveItemIndex() == itemIndex;
    const bool missing = !current && SongFileMissing(ctx, item.fullPath);
    const bool focused = !current && ui.focusedItemId == item.id;
    const std::string title = DisplayName(item.name);

    ImGui::PushID(static_cast<int>(item.id));
    const ImVec4 *fill = current ? &Theme::Current
                                 : focused ? &Theme::Hover : nullptr;
    const ListRowState row = ListRow("##song", width, RowHeight(), fill);
    DragSource(kDragSetlistSong, itemIndex, title);
    if (row.clicked)
    {
        ui.focusedItemId = item.id;
        if (missing)
            ShowNotice(ui, "File not found: " + item.fullPath);
        else if (!current)
            Later([&ctx, setlistIndex, itemIndex] {
                PlaySetlist(ctx, setlistIndex, itemIndex);
            });
    }

    // Number, or a grip while the pointer is over the row
    const ImVec4 dim = current ? Theme::OnCurrent : Theme::TextDim;
    const float pad = PanelPadding();
    if (row.hovered)
        DrawIcon(ImGui::GetWindowDrawList(), Icon::Grip,
                 ImVec2(row.min.x + pad + Ui(5.0f),
                        row.min.y + row.height * 0.5f),
                 Ui(16.0f), ImGui::GetColorU32(dim));
    else
        RowText(row, pad, columns.name - pad, std::to_string(itemIndex + 1).c_str(),
                dim);

    const float textY =
        row.min.y + (row.height - ImGui::GetTextLineHeight()) * 0.5f;
    EditOptions options;
    options.color = current ? Theme::OnCurrent : missing ? Theme::TextDim
                                                         : Theme::Text;
    options.enabled = false;

    // Name
    float nameW = columns.nameW;
    float missingW = 0.0f;
    if (missing)
    {
        PushText(TextStyle::Secondary);
        missingW = ImGui::CalcTextSize("File not found").x;
        RowText(row, width - pad - missingW, missingW + 1.0f, "File not found",
                Theme::Danger);
        PopText();
        nameW = width - pad - missingW - Ui(16.0f) - columns.name;
    }
    options.width = nameW;
    options.begin = ui.renameId == item.id;
    if (options.begin)
        ui.renameId = 0;
    std::string name = title;
    PushText(current ? TextStyle::Strong : TextStyle::Body);
    if (!current && ImGui::CalcTextSize(title.c_str()).x > nameW)
        TooltipIfHovered(title.c_str());
    ImGui::SetCursorScreenPos(ImVec2(row.min.x + columns.name, textY));
    const EditEvent nameEvent = EditableText("##name", name, options);
    PopText();
    HandleNameEdit(ctx, nameEvent, "Rename song", name,
                   [&ctx, setlistIndex, itemIndex, name] {
                       ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex))
                           ->GetItemsMut()[static_cast<size_t>(itemIndex)]
                           .name = name;
                   });

    if (!missing)
    {
        if (!item.notes.empty())
            DrawIcon(ImGui::GetWindowDrawList(), Icon::Note,
                     ImVec2(row.min.x + columns.note,
                            row.min.y + row.height * 0.5f),
                     Ui(15.0f), ImGui::GetColorU32(dim));
        PushText(TextStyle::Strong);
        RowText(row, columns.key, columns.keyW, item.key.c_str(), options.color);
        PopText();
        if (item.bpm > 0)
            RowText(row, columns.tempo, columns.tempoW,
                    std::to_string(item.bpm).c_str(), dim, true);
    }

    SongMenu(ctx, row, setlistIndex, itemIndex,
             static_cast<int>(setlist.GetItemCount()), item.id);
    ImGui::SetCursorScreenPos(ImVec2(row.min.x, row.Bottom()));
    ImGui::PopID();
}

/** Drop a song between rows. `edges` has the top of each row and the end. */
void HandleDrop(AppContext &ctx, int setlistIndex,
                const std::vector<float> &edges)
{
    const ImGuiPayload *dragged = ImGui::GetDragDropPayload();
    if (!dragged || (!dragged->IsDataType(kDragSetlistSong) &&
                     !dragged->IsDataType(kDragLibrarySong)))
        return;
    const ImRect area = ImGui::GetCurrentWindow()->InnerRect;
    if (!ImGui::BeginDragDropTargetCustom(area, ImGui::GetID("##drop")))
        return;

    // Scroll when dragging near the top or bottom.
    const float y = ImGui::GetMousePos().y;
    const float zone = RowHeight() * 0.7f;
    const float speed = Ui(500.0f) * ImGui::GetIO().DeltaTime;
    if (y < area.Min.y + zone)
        ImGui::SetScrollY(ImGui::GetScrollY() - speed);
    else if (y > area.Max.y - zone)
        ImGui::SetScrollY(ImGui::GetScrollY() + speed);

    size_t position = 0;
    while (position + 1 < edges.size() &&
           y > edges[position] + RowHeight() * 0.5f)
        position++;
    const float pad = PanelPadding();
    const float lineY =
        std::clamp(edges[position], area.Min.y + 1.0f, area.Max.y - 1.0f);
    ImGui::GetWindowDrawList()->AddLine(ImVec2(area.Min.x + pad, lineY),
                                        ImVec2(area.Max.x - pad, lineY),
                                        ImGui::GetColorU32(Theme::Text), Ui(2.0f));

    const ImGuiDragDropFlags flags = ImGuiDragDropFlags_AcceptNoDrawDefaultRect;
    if (const ImGuiPayload *song =
            ImGui::AcceptDragDropPayload(kDragSetlistSong, flags))
    {
        const auto from = static_cast<size_t>(*static_cast<const int *>(song->Data));
        const size_t to = position > from ? position - 1 : position;
        if (to != from)
            Later([&ctx, setlistIndex, from, to] {
                if (ctx.setlists.MoveItem(static_cast<size_t>(setlistIndex), from,
                                          to))
                    CommitEdit(ctx, "Move song");
            });
    }
    if (const ImGuiPayload *chart =
            ImGui::AcceptDragDropPayload(kDragLibrarySong, flags))
    {
        const auto file =
            static_cast<size_t>(*static_cast<const int *>(chart->Data));
        Later([&ctx, setlistIndex, position, file] {
            AddSong(ctx, setlistIndex, position, file);
        });
    }
    ImGui::EndDragDropTarget();
}
} // namespace

void DrawSetlistView(AppContext &ctx, const Setlist &setlist, int index,
                     float footerH)
{
    DrawHeader(ctx, setlist, index);

    const float top = Ui(114.0f);
    ImGui::SetCursorPos(ImVec2(0.0f, top));
    ImGui::BeginChild("##songs", ImVec2(ImGui::GetWindowWidth(),
                                        ImGui::GetWindowHeight() - top - footerH));
    std::vector<float> edges;
    const int count = static_cast<int>(setlist.GetItemCount());
    for (int i = 0; i < count; i++)
    {
        edges.push_back(ImGui::GetCursorScreenPos().y);
        DrawSong(ctx, setlist, index, i);
    }
    edges.push_back(ImGui::GetCursorScreenPos().y);
    if (count == 0)
    {
        ImGui::SetCursorPosX(PanelPadding());
        ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - PanelPadding());
        ImGui::TextDisabled("%s", ctx.ui.addSongsOpen
                                      ? "Add songs from the list, or drag them here."
                                      : "No songs yet");
        ImGui::PopTextWrapPos();
    }
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
    HandleDrop(ctx, index, edges);
    ImGui::EndChild();
}
