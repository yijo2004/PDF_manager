#include <algorithm>
#include <cstdint>
#include <string>

#include "imgui.h"
#include "page_spread.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
constexpr double kIdleSeconds = 2.6;

const ImGuiWindowFlags kPerformFlags =
    (kPaneFlags & ~ImGuiWindowFlags_NoScrollWithMouse) | ImGuiWindowFlags_NoNav;

void DrawPages(const PdfViewer &viewer, ImVec2 pos, ImVec2 size, float gap)
{
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const int count = viewer.GetVisiblePageCount();
    const int first = viewer.GetCurrentPage();
    float widths[2] = {};
    float total = gap * static_cast<float>(count - 1);
    for (int i = 0; i < count; i++)
    {
        const PdfViewer::PageTexture &page = viewer.GetPageTexture(first + i);
        const auto pageSize = viewer.GetPageSizes()[static_cast<size_t>(first + i)];
        double aspect = page.height > 0 ? static_cast<double>(page.width) /
                                              static_cast<double>(page.height)
                        : pageSize.height > 0.0
                            ? pageSize.width / pageSize.height
                            : 0.77;
        widths[i] = (std::min)(size.x, size.y * static_cast<float>(aspect));
        total += widths[i];
    }

    float x = pos.x + (size.x - total) * 0.5f;
    for (int i = 0; i < count; i++)
    {
        const PdfViewer::PageTexture &page = viewer.GetPageTexture(first + i);
        if (page.texture)
        {
            const float h = widths[i] * static_cast<float>(page.height) /
                            static_cast<float>(page.width);
            const float y = pos.y + (size.y - h) * 0.5f;
            dl->AddImage((ImTextureID)(void *)(uintptr_t)page.texture,
                         ImVec2(x, y), ImVec2(x + widths[i], y + h));
        }
        else
        {
            const char *text = "This page can't be displayed.";
            const ImVec2 ts = ImGui::CalcTextSize(text);
            dl->AddText(ImVec2(x + (widths[i] - ts.x) * 0.5f,
                               pos.y + (size.y - ts.y) * 0.5f),
                        ImGui::GetColorU32(Theme::TextDim), text);
        }
        x += widths[i] + gap;
    }
}

std::string OneLine(std::string text)
{
    std::replace(text.begin(), text.end(), '\n', ' ');
    std::replace(text.begin(), text.end(), '\r', ' ');
    return text;
}

float TextWidth(const std::string &text)
{
    return ImGui::CalcTextSize(text.c_str()).x;
}

void DrawBar(AppContext &ctx, ImVec2 pos, ImVec2 size, bool pointerActive)
{
    const SetlistItem *item = ctx.setlists.GetActiveItem();
    const SetlistItem *next = ctx.setlists.GetNextItem();
    const float pad = Ui(24.0f);
    const float gap = Ui(28.0f);
    float right = pos.x + size.x - pad;

    if (pointerActive)
    {
        const float exitW = Ui(76.0f);
        const float exitH = Ui(38.0f);
        ImGui::SetCursorScreenPos(
            ImVec2(right - exitW, pos.y + (size.y - exitH) * 0.5f));
        if (SecondaryButton("Exit", ImVec2(exitW, exitH)))
            Later([&ctx] { ExitPerformMode(ctx); });
        TooltipIfHovered("Leave Perform (Esc)");
        right -= exitW + gap;
    }

    ImDrawList *dl = ImGui::GetWindowDrawList();
    PushText(TextStyle::Bar);
    const float y = pos.y + (size.y - ImGui::GetFontSize()) * 0.5f;
    float x = pos.x + pad;
    const auto draw = [&](const std::string &text, float width,
                          const ImVec4 &color) {
        TextClipped(dl, ImVec2(x, y), width, ImGui::GetColorU32(color),
                    text.c_str());
    };

    // The current song has priority, then its key, the next song and the notes.
    const std::string name =
        DisplayName(item ? item->name : ctx.viewer.GetFilename());
    PushText(TextStyle::BarStrong);
    const float nameW = (std::min)(TextWidth(name), (std::max)(0.0f, right - x));
    draw(name, nameW + 1.0f, Theme::Text);
    PopText();
    x += nameW + gap;

    std::string info = item ? item->key : "";
    if (item && item->bpm > 0)
        info += (info.empty() ? "" : "   ") + std::to_string(item->bpm);
    if (!info.empty() && x + TextWidth(info) <= right)
    {
        draw(info, TextWidth(info) + 1.0f, Theme::Current);
        x += TextWidth(info) + gap;
    }

    if (next && ctx.ui.perfShowNextUp)
    {
        std::string text = "Next: " + DisplayName(next->name);
        if (!next->key.empty())
            text += ", " + next->key;
        const float nextW = (std::min)(TextWidth(text), right - x);
        if (nextW >= Ui(110.0f) || nextW >= TextWidth(text))
        {
            TextClipped(dl, ImVec2(right - nextW, y), nextW + 1.0f,
                        ImGui::GetColorU32(Theme::TextDim), text.c_str());
            right -= nextW + gap;
        }
    }

    if (item && !item->notes.empty() && right - x >= Ui(60.0f))
        draw(OneLine(item->notes), right - x, Theme::TextDim);
    PopText();
}

void DrawFullNotes(const std::string &notes, ImVec2 viewPos, float viewW,
                   float bottom)
{
    const float pad = Ui(24.0f);
    const float width = (std::min)(Ui(760.0f), viewW);
    PushText(TextStyle::Bar);
    const float textH =
        ImGui::CalcTextSize(notes.c_str(), nullptr, false, width - pad * 2.0f).y;
    const float height =
        (std::min)(textH + pad * 2.0f, (bottom - viewPos.y) * 0.6f);
    ImGui::SetNextWindowPos(ImVec2(viewPos.x, bottom - height));
    ImGui::SetNextWindowSize(ImVec2(width, height));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::NotesBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::Begin("##PerformNotes", nullptr,
                 (kPerformFlags & ~ImGuiWindowFlags_NoScrollbar &
                  ~ImGuiWindowFlags_NoBringToFrontOnFocus));
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(notes.c_str());
    ImGui::PopTextWrapPos();
    ImGui::End();
    PopText();
}
} // namespace

void RenderPerformanceMode(AppContext &ctx, const ImGuiViewport *viewport)
{
    AppUiState &ui = ctx.ui;
    PdfViewer &viewer = ctx.viewer;
    const ImVec2 pos = viewport->Pos;
    const ImVec2 size = viewport->Size;
    const float barH = Ui(58.0f);
    const float gap = Ui(12.0f);
    const ImVec2 pagesPos(pos.x, pos.y + Ui(10.0f));
    const ImVec2 pagesSize(size.x, size.y - barH - Ui(10.0f));

    // Two pages for the whole file or for none of it, so that turning a page
    // never changes which pages belong together.
    const bool pair = ui.perfTwoPages &&
                      PairFits(viewer.GetPageSizes(), pagesSize.x, pagesSize.y, gap);
    viewer.SetPagesPerView(pair ? 2 : 1);
    viewer.Update();

    const bool pointerActive =
        ImGui::GetTime() - ui.perfLastActivity < kIdleSeconds;
    if (!pointerActive)
        ImGui::SetMouseCursor(ImGuiMouseCursor_None);

    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##Perform", nullptr, kPerformFlags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    DrawPages(viewer, pagesPos, pagesSize, gap);
    ImGui::SetCursorScreenPos(pos);
    if (ImGui::InvisibleButton("##pages", ImVec2(size.x, size.y - barH)))
    {
        const bool forward = ImGui::GetMousePos().x >= pos.x + size.x * 0.5f;
        Later([&ctx, forward] {
            if (forward && CanGoNext(ctx))
                GoNext(ctx);
            else if (!forward && CanGoPrevious(ctx))
                GoPrevious(ctx);
        });
    }
    DrawBar(ctx, ImVec2(pos.x, pos.y + size.y - barH), ImVec2(size.x, barH),
            pointerActive);
    ImGui::End();

    const SetlistItem *item = ctx.setlists.GetActiveItem();
    if (ui.perfNotesOpen && item && !item->notes.empty())
        DrawFullNotes(item->notes, pos, size.x, pos.y + size.y - barH);
}
