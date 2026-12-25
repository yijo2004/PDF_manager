#include <algorithm>
#include <cstdint>
#include <cstdlib>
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
constexpr size_t kMaxKeyBytes = 8;
constexpr int kMaxBpm = 400;

/** Cut to at most maxBytes without splitting a character. */
std::string Utf8Prefix(const std::string &text, size_t maxBytes)
{
    size_t end = (std::min)(text.size(), maxBytes);
    while (end < text.size() && end > 0 &&
           (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
        end--;
    return text.substr(0, end);
}

/**
 * Turn an edit into saved changes. `apply` stores the text typed so far and
 * runs at the end of the frame.
 */
void HandleEdit(AppContext &ctx, EditEvent event, const char *label,
                std::function<void()> apply)
{
    if (event == EditEvent::None)
        return;
    Later([&ctx, event, label = std::string(label), apply = std::move(apply)] {
        if (event == EditEvent::Cancelled)
        {
            RevertTyping(ctx);
            return;
        }
        NoteTyping(ctx, label);
        apply();
        if (event == EditEvent::Finished)
            CommitTyping(ctx);
    });
}

void DrawHeader(AppContext &ctx, const Setlist &setlist, int index)
{
    AppUiState &ui = ctx.ui;
    const float pad = PanelPadding();
    const float width = ImGui::GetWindowWidth();
    DrawBackLink(ctx, setlist.GetFolder().empty() ? "Setlists"
                                                  : setlist.GetFolder());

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
    // An empty name is never stored; the last letter typed stays.
    if (event == EditEvent::Finished && name.empty())
        Later([&ctx] { RevertTyping(ctx); });
    else if (event == EditEvent::Cancelled || !name.empty())
        HandleEdit(ctx, event, "Rename setlist", [&ctx, index, name] {
            ctx.setlists.GetSetlist(static_cast<size_t>(index))->SetName(name);
        });

    ImGui::SetCursorPos(ImVec2(pad, Ui(78.0f)));
    PushText(TextStyle::Secondary);
    ImGui::TextDisabled("%s", CountText(setlist.GetItemCount(), "song").c_str());
    PopText();
}

void SaveDetails(AppContext &ctx, EditEvent event, int setlistIndex,
                 int itemIndex, const SongDetails &details)
{
    HandleEdit(ctx, event, "Edit song details",
               [&ctx, setlistIndex, itemIndex, details] {
                   ctx.setlists.SetItemDetails(
                       static_cast<size_t>(setlistIndex),
                       static_cast<size_t>(itemIndex), details);
               });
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

/** Notes under the current song. */
void DrawNotes(AppContext &ctx, const SetlistItem &item, int setlistIndex,
               int itemIndex, const SongColumns &columns)
{
    const float width = ImGui::GetWindowWidth();
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    // The height is only known after the text has been laid out.
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);

    PushText(TextStyle::Secondary);
    ImGui::SetCursorScreenPos(ImVec2(min.x + columns.name, min.y + Ui(13.0f)));
    EditOptions options;
    options.width = width - columns.name - PanelPadding();
    options.hint = "Add notes";
    options.multiline = true;
    std::string notes = item.notes;
    const EditEvent event = EditableText("##notes", notes, options);
    const float bottom = ImGui::GetItemRectMax().y + Ui(14.0f);
    PopText();

    dl->ChannelsSetCurrent(0);
    dl->AddRectFilled(min, ImVec2(min.x + width, bottom),
                      ImGui::GetColorU32(Theme::NotesBg));
    dl->ChannelsMerge();
    ImGui::SetCursorScreenPos(ImVec2(min.x, bottom));

    SaveDetails(ctx, event, setlistIndex, itemIndex, {item.key, item.bpm, notes});
}

void DrawSong(AppContext &ctx, const Setlist &setlist, int setlistIndex,
              int itemIndex)
{
    AppUiState &ui = ctx.ui;
    const SetlistItem &item = setlist.GetItems()[static_cast<size_t>(itemIndex)];
    const float width = ImGui::GetWindowWidth();
    const SongColumns columns = SetlistColumns(width, Ui(58.0f));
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
    options.hoverColor = ImVec4(0.09f, 0.13f, 0.15f, 0.14f);
    options.enabled = current;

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
    if (current)
        DragSource(kDragSetlistSong, itemIndex, title);
    PopText();
    if (nameEvent == EditEvent::Finished && name.empty())
        Later([&ctx] { RevertTyping(ctx); });
    else if (nameEvent == EditEvent::Cancelled || !name.empty())
        HandleEdit(ctx, nameEvent, "Rename song",
                   [&ctx, setlistIndex, itemIndex, name] {
                       ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex))
                           ->GetItemsMut()[static_cast<size_t>(itemIndex)]
                           .name = name;
                   });
    options.begin = false;

    if (!missing)
    {
        // Key
        options.width = columns.keyW;
        options.hint = row.hovered ? "Key" : "";
        std::string key = item.key;
        PushText(key.empty() ? TextStyle::Body : TextStyle::Strong);
        ImGui::SetCursorScreenPos(ImVec2(row.min.x + columns.key, textY));
        const EditEvent keyEvent = EditableText("##key", key, options);
        PopText();
        SaveDetails(ctx, keyEvent, setlistIndex, itemIndex,
                    {Utf8Prefix(key, kMaxKeyBytes), item.bpm, item.notes});

        // Tempo
        options.width = columns.tempoW;
        options.hint = row.hovered ? "BPM" : "";
        options.alignRight = true;
        options.flags = ImGuiInputTextFlags_CharsDecimal;
        options.color = dim;
        std::string tempo = item.bpm > 0 ? std::to_string(item.bpm) : "";
        ImGui::SetCursorScreenPos(ImVec2(row.min.x + columns.tempo, textY));
        const EditEvent tempoEvent = EditableText("##tempo", tempo, options);
        SaveDetails(ctx, tempoEvent, setlistIndex, itemIndex,
                    {item.key, std::clamp(std::atoi(tempo.c_str()), 0, kMaxBpm),
                     item.notes});
    }

    SongMenu(ctx, row, setlistIndex, itemIndex,
             static_cast<int>(setlist.GetItemCount()), item.id);
    ImGui::SetCursorScreenPos(ImVec2(row.min.x, row.Bottom()));
    if (current && ui.showSongNotes)
        DrawNotes(ctx, item, setlistIndex, itemIndex, columns);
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
