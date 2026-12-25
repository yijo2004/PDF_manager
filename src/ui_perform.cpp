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

void DrawPages(PdfViewer &viewer, ImVec2 pos, ImVec2 size, float gap)
{
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const int count = viewer.GetVisiblePageCount();
    const int first = viewer.GetCurrentPage();
    float widths[2] = {};
    float total = gap * static_cast<float>(count - 1);
    double scale = 0.0;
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
        if (pageSize.width > 0.0)
            scale = (std::max)(scale, widths[i] / pageSize.width);
    }
    viewer.SetRenderScale(scale * ImGui::GetIO().DisplayFramebufferScale.x);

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
            DrawCenteredText(
                dl, ImVec2(x + widths[i] * 0.5f, pos.y + size.y * 0.5f),
                "This page can't be displayed.",
                ImGui::GetColorU32(Theme::TextDim));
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
    const float buttonH = Ui(38.0f);
    const float buttonY = pos.y + (size.y - buttonH) * 0.5f;
    float x = pos.x + pad;
    float right = pos.x + size.x - pad;

    // Always there, and where the Perform button was.
    const float exitW = Ui(76.0f);
    ImGui::SetCursorScreenPos(ImVec2(x, buttonY));
    if (SecondaryButton("Exit", ImVec2(exitW, buttonH)) && !IsRepeatedClick())
        Later([&ctx] { ExitPerformMode(ctx); });
    TooltipIfHovered("Leave Perform (Esc)");
    x += exitW + gap;

    if (pointerActive)
    {
        const char *label = ctx.ui.perfFullscreen ? "Use window" : "Full screen";
        const float buttonW = ButtonWidth(label);
        ImGui::SetCursorScreenPos(ImVec2(right - buttonW, buttonY));
        if (SecondaryButton(label, ImVec2(buttonW, buttonH)))
            Later([&ctx] { ctx.ui.perfFullscreen = !ctx.ui.perfFullscreen; });
        TooltipIfHovered("Fill the screen or only the window (F)");
        right -= buttonW + gap;
    }

    ImDrawList *dl = ImGui::GetWindowDrawList();
    PushText(TextStyle::Bar);
    const float y = pos.y + (size.y - ImGui::GetFontSize()) * 0.5f;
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

    if (item && !item->notes.empty() && !ctx.ui.perfShowNotes &&
        right - x >= Ui(60.0f))
        draw(OneLine(item->notes), right - x, Theme::TextDim);
    PopText();
}

ImVec2 NotesPadding() { return ImVec2(Ui(24.0f), Ui(16.0f)); }

float NotesHeight(const std::string &notes, float width)
{
    PushText(TextStyle::Bar);
    const ImVec2 pad = NotesPadding();
    const float height =
        ImGui::CalcTextSize(notes.c_str(), nullptr, false, width - pad.x * 2.0f)
            .y +
        pad.y * 2.0f;
    PopText();
    return height;
}

/** The notes of a song, scrolling if they don't fit. */
void DrawNotes(const SetlistItem &item, ImVec2 pos, ImVec2 size)
{
    // Each song has its own window, so that each starts at the top.
    const std::string id = "##PerformNotes" + std::to_string(item.id);
    PushText(TextStyle::Bar);
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::NotesBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, NotesPadding());
    ImGui::Begin(id.c_str(), nullptr,
                 (kPerformFlags & ~ImGuiWindowFlags_NoScrollbar &
                  ~ImGuiWindowFlags_NoBringToFrontOnFocus) |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(item.notes.c_str());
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
    ImVec2 pagesSize(size.x, size.y - barH - Ui(10.0f));

    // Two pages for the whole file or for none of it, so that turning a page
    // never changes which pages belong together.
    const bool pair = ui.perfTwoPages &&
                      PairFits(viewer.GetPageSizes(), pagesSize.x, pagesSize.y, gap);

    // Notes go beside the pages if there is room, or else below them. They never
    // cover the music.
    const SetlistItem *item = ctx.setlists.GetActiveItem();
    const bool showNotes = ui.perfShowNotes && item && !item->notes.empty();
    ImVec2 notesPos;
    ImVec2 notesSize;
    if (showNotes)
    {
        const float free = static_cast<float>(
            FreeWidth(viewer.GetPageSizes(), pair ? 2 : 1, pagesSize.x - gap,
                      pagesSize.y, gap));
        if (free >= Ui(220.0f))
        {
            notesSize = ImVec2((std::min)(free, Ui(380.0f)), size.y - barH);
            notesPos = ImVec2(pos.x + size.x - notesSize.x, pos.y);
            pagesSize.x -= notesSize.x + gap;
        }
        else
        {
            notesSize = ImVec2(size.x, (std::min)(NotesHeight(item->notes, size.x),
                                                  pagesSize.y * 0.3f));
            notesPos = ImVec2(pos.x, pos.y + size.y - barH - notesSize.y);
            pagesSize.y -= notesSize.y + gap;
        }
    }

    viewer.SetPagesPerView(pair ? 2 : 1);
    viewer.Update();

    const bool pointerActive =
        ImGui::GetTime() - ui.perfLastActivity < kIdleSeconds;
    if (!pointerActive)
        ImGui::SetMouseCursor(ImGuiMouseCursor_None);

    BeginPane("##Perform", pos, size, ImVec4(0, 0, 0, 1), kPerformFlags);

    DrawPages(viewer, pagesPos, pagesSize, gap);
    ImGui::SetCursorScreenPos(pos);
    if (ImGui::InvisibleButton("##pages", ImVec2(pagesSize.x, size.y - barH)))
    {
        const bool forward =
            ImGui::GetMousePos().x >= pos.x + pagesSize.x * 0.5f;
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

    if (showNotes)
        DrawNotes(*item, notesPos, notesSize);
}
