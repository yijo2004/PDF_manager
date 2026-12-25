#include <algorithm>
#include <cstdlib>
#include <string>

#include "imgui.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
constexpr size_t kMaxKeyBytes = 8;
constexpr int kMaxBpm = 400;
/** Where the tempo starts when + or - is pressed on an empty one. */
constexpr int kFirstBpm = 100;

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

void FieldLabel(const char *text)
{
    PushText(TextStyle::Secondary);
    ImGui::TextDisabled("%s", text);
    PopText();
}

/** Majors on the left, minors on the right. Returns the one picked, or "". */
std::string KeyMenu()
{
    static const char *const kKeys[] = {"C",  "Cm",  "Db", "C#m", "D",  "Dm",
                                        "Eb", "Ebm", "E",  "Em",  "F",  "Fm",
                                        "F#", "F#m", "G",  "Gm",  "Ab", "G#m",
                                        "A",  "Am",  "Bb", "Bbm", "B",  "Bm"};
    std::string picked;
    const float w = Ui(64.0f);
    for (int i = 0; i < IM_ARRAYSIZE(kKeys); i++)
    {
        if (i % 2 == 1)
            ImGui::SameLine();
        if (ImGui::Selectable(kKeys[i], false, 0, ImVec2(w, 0.0f)))
            picked = kKeys[i];
    }
    return picked;
}
} // namespace

void RenderSongDetails(AppContext &ctx, const Layout &l)
{
    const SetlistItem *active = ctx.setlists.GetActiveItem();
    if (l.detailsW <= 0.0f || !active)
        return;
    const SetlistItem &item = *active;
    const int setlistIndex = ctx.setlists.GetActiveSetlistIndex();
    const int itemIndex = ctx.setlists.GetActiveItemIndex();

    ImGui::SetNextWindowPos(ImVec2(l.DetailsX(), l.origin.y));
    ImGui::SetNextWindowSize(ImVec2(l.detailsW, l.size.y));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Toolbar);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##Details", nullptr, kPaneFlags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    // Each song has its own fields, so typing can't carry over to the next.
    ImGui::PushID(static_cast<int>(item.id));

    const float pad = PanelPadding();
    const float inner = l.detailsW - pad * 2.0f;
    const float fieldH = Ui(42.0f);
    const float labelH = Ui(25.0f);
    const float gap = Ui(18.0f);

    ImGui::SetCursorPos(ImVec2(pad, Ui(18.0f)));
    PushText(TextStyle::PanelTitle);
    ImGui::TextUnformatted("Song details");
    PopText();

    float y = Ui(60.0f);
    ImGui::SetCursorPos(ImVec2(pad, y));
    FieldLabel("Name");
    y += labelH;
    ImGui::SetCursorPos(ImVec2(pad, y));
    std::string name = DisplayName(item.name);
    const EditEvent nameEvent = InputField("##name", name, ImVec2(inner, fieldH));
    HandleNameEdit(ctx, nameEvent, "Rename song", name,
                   [&ctx, setlistIndex, itemIndex, name] {
                       ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex))
                           ->GetItemsMut()[static_cast<size_t>(itemIndex)]
                           .name = name;
                   });
    y += fieldH + gap;

    // Key: type any, or pick a common one
    const float between = Ui(14.0f);
    const float keyW = (inner - between) * 0.44f;
    const float tempoX = pad + keyW + between;
    const float tempoW = inner - keyW - between;
    const float buttonW = Ui(34.0f);
    ImGui::SetCursorPos(ImVec2(pad, y));
    FieldLabel("Key");
    ImGui::SetCursorPos(ImVec2(tempoX, y));
    FieldLabel("Tempo");
    y += labelH;

    ImGui::SetCursorPos(ImVec2(pad, y));
    DrawFieldBox("##key", ImVec2(keyW, fieldH));
    // Room for the button and the border
    const float inset = buttonW + 4.0f;
    ImGui::SetCursorPos(ImVec2(pad + 1.0f, y + 1.0f));
    std::string key = item.key;
    EditEvent keyEvent =
        InputField("##key", key, ImVec2(keyW - inset - 1.0f, fieldH - 2.0f),
                   FieldKind::Text, kMaxKeyBytes, false);
    ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
    ImGui::SetCursorPos(
        ImVec2(pad + keyW - inset, y + (fieldH - buttonW) * 0.5f));
    if (IconButton("##keys", Icon::Down, "Choose a key", false, buttonW))
        ImGui::OpenPopup("##keyMenu");
    ImGui::SetNextWindowPos(ImVec2(l.DetailsX() + pad, l.origin.y + y + fieldH + 4.0f));
    if (ImGui::BeginPopup("##keyMenu"))
    {
        const std::string picked = KeyMenu();
        if (!picked.empty())
        {
            key = picked;
            keyEvent = EditEvent::Finished;
        }
        ImGui::EndPopup();
    }
    ImGui::PopItemFlag();
    SaveDetails(ctx, keyEvent, setlistIndex, itemIndex,
                {key, item.bpm, item.notes});

    // Tempo: type it, or hold - and +
    ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    int step = 0;
    ImGui::SetCursorPos(ImVec2(tempoX, y));
    DrawFieldBox("##tempo", ImVec2(tempoW, fieldH));
    ImGui::SetCursorPos(ImVec2(tempoX + 4.0f, y + (fieldH - buttonW) * 0.5f));
    if (IconButton("##slower", Icon::Minus, "Slower", false, buttonW))
        step = -1;
    ImGui::SetCursorPos(ImVec2(tempoX + tempoW - inset,
                               y + (fieldH - buttonW) * 0.5f));
    if (IconButton("##faster", Icon::Plus, "Faster", false, buttonW))
        step = 1;
    ImGui::PopItemFlag();
    ImGui::PopItemFlag();
    ImGui::SetCursorPos(ImVec2(tempoX + inset, y + 1.0f));
    std::string tempo = item.bpm > 0 ? std::to_string(item.bpm) : "";
    EditEvent tempoEvent =
        InputField("##tempo", tempo, ImVec2(tempoW - inset * 2.0f, fieldH - 2.0f),
                   FieldKind::Number, 3, false);
    int bpm = std::clamp(std::atoi(tempo.c_str()), 0, kMaxBpm);
    if (step != 0)
    {
        bpm = item.bpm > 0 ? std::clamp(item.bpm + step, 1, kMaxBpm) : kFirstBpm;
        tempoEvent = EditEvent::Changed;
    }
    SaveDetails(ctx, tempoEvent, setlistIndex, itemIndex,
                {item.key, bpm, item.notes});
    y += fieldH + gap;

    ImGui::SetCursorPos(ImVec2(pad, y));
    FieldLabel("Notes");
    y += labelH;
    const float hintH = Ui(64.0f);
    const float notesH =
        std::clamp(l.size.y - y - hintH - Ui(12.0f), Ui(90.0f), Ui(340.0f));
    ImGui::SetCursorPos(ImVec2(pad, y));
    std::string notes = item.notes;
    const EditEvent notesEvent = InputField(
        "##notes", notes, ImVec2(inner, notesH), FieldKind::Multiline);
    SaveDetails(ctx, notesEvent, setlistIndex, itemIndex,
                {item.key, item.bpm, notes});
    y += notesH + Ui(10.0f);

    ImGui::SetCursorPos(ImVec2(pad, y));
    PushText(TextStyle::Secondary);
    ImGui::PushTextWrapPos(pad + inner);
    ImGui::TextDisabled(
        "Key, tempo and notes are filled in the next time you add this chart.");
    ImGui::PopTextWrapPos();
    PopText();

    ImGui::PopID();
    ImGui::End();
}
