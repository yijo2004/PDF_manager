#include <algorithm>
#include <string>

#include "imgui.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

void RenderInspector(AppContext &ctx, const Layout &l)
{
    if (l.inspectorW <= 0.0f || l.BodyH() < 80.0f)
        return;

    int setlistIndex = -1, itemIndex = -1;
    if (!GetInspectorTarget(ctx, setlistIndex, itemIndex))
        return;
    Setlist *setlist =
        ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex));
    if (!setlist || itemIndex < 0 ||
        itemIndex >= static_cast<int>(setlist->GetItemCount()))
        return;

    SetlistItem &item = setlist->GetItemsMut()[static_cast<size_t>(itemIndex)];
    const bool isPlaying = ctx.setlists.IsActive() &&
                           ctx.setlists.GetActiveSetlistIndex() == setlistIndex &&
                           ctx.setlists.GetActiveItemIndex() == itemIndex;

    ImGui::SetNextWindowPos(
        ImVec2(l.origin.x + l.size.x - l.inspectorW, l.BodyY()));
    ImGui::SetNextWindowSize(ImVec2(l.inspectorW, l.BodyH()));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Panel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
    ImGui::Begin("##Inspector", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    const float fullW = ImGui::GetContentRegionAvail().x;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    bool changed = false;

    // ---- Header ----
    SectionLabel(isPlaying ? "NOW PLAYING" : "SONG DETAILS");
    if (isPlaying)
    {
        ImGui::SameLine();
        StatusBadge("LIVE", Theme::Live);
    }
    ImGui::SetNextItemWidth(-1.0f);
    PushTitleFont(1.1f);
    changed |= InputTextStd("##songName", item.name);
    PopTitleFont();
    TooltipIfHovered(item.fullPath.c_str());

    ImGui::Spacing();

    // ---- Key / BPM ----
    const float colW = (fullW - spacing) * 0.5f;
    SectionLabel("KEY");
    ImGui::SameLine(colW + spacing + ImGui::GetStyle().WindowPadding.x);
    SectionLabel("TEMPO (BPM)");

    ImGui::SetNextItemWidth(colW);
    changed |= InputTextStd("##songKey", item.key);
    if (item.key.size() > 8)
        item.key.resize(8);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(colW);
    int bpm = item.bpm;
    if (ImGui::InputInt("##songBpm", &bpm, 0, 0))
    {
        item.bpm = std::clamp(bpm, 0, 400);
        changed = true;
    }
    ImGui::Spacing();

    // ---- Notes (fills remaining space above "up next") ----
    const float nextCardH = ImGui::GetTextLineHeight() * 2.0f + 40.0f;
    SectionLabel("NOTES");
    const float notesH =
        (std::max)(80.0f, ImGui::GetContentRegionAvail().y - nextCardH -
                              ImGui::GetStyle().ItemSpacing.y);
    changed |= InputTextMultilineStd("##songNotes", item.notes,
                                     ImVec2(-1.0f, notesH));

    // ---- Up next ----
    ImGui::Spacing();
    const ImVec2 cardPos = ImGui::GetCursorScreenPos();
    const float cardW = ImGui::GetContentRegionAvail().x;
    const float cardH = (std::max)(nextCardH - 6.0f,
                                   ImGui::GetContentRegionAvail().y);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(cardPos, ImVec2(cardPos.x + cardW, cardPos.y + cardH),
                      ImGui::GetColorU32(ImVec4(1, 1, 1, 0.045f)), 8.0f);

    const size_t nextIdx = static_cast<size_t>(itemIndex) + 1;
    const bool hasNext = nextIdx < setlist->GetItemCount();
    ImGui::SetCursorScreenPos(ImVec2(cardPos.x + 12.0f, cardPos.y + 8.0f));
    SectionLabel("UP NEXT");
    if (hasNext)
    {
        const SetlistItem &next = setlist->GetItems()[nextIdx];
        const ImVec2 tp = ImGui::GetCursorScreenPos();
        float chipsW = 0.0f;
        std::string meta;
        if (!next.key.empty())
            meta += next.key;
        if (next.bpm > 0)
            meta += (meta.empty() ? "" : "  ·  ") + std::to_string(next.bpm);
        if (!meta.empty())
            chipsW = ImGui::CalcTextSize(meta.c_str()).x + 12.0f;
        TextClipped(dl, tp, cardW - 24.0f - chipsW,
                    ImGui::GetColorU32(Theme::Text),
                    DisplayName(next.name).c_str());
        if (!meta.empty())
            dl->AddText(ImVec2(cardPos.x + cardW - 12.0f - chipsW + 12.0f, tp.y),
                        ImGui::GetColorU32(Theme::TextDim), meta.c_str());
        ImGui::Dummy(ImVec2(cardW - 24.0f, ImGui::GetTextLineHeight()));
    }
    else
    {
        ImGui::TextDisabled("End of setlist");
    }

    if (changed)
        MarkSetlistsDirty(ctx.ui);

    ImGui::End();
}
