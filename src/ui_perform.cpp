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
/** Beside the song list, two pages may shrink this much before one is shown. */
constexpr double kSmallestPair = 0.8;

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
    }
    if (total > size.x)
    {
        const float gaps = gap * static_cast<float>(count - 1);
        const float shrink = (size.x - gaps) / (total - gaps);
        for (float &width : widths)
            width *= shrink;
        total = size.x;
    }
    for (int i = 0; i < count; i++)
    {
        const auto pageSize = viewer.GetPageSizes()[static_cast<size_t>(first + i)];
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

constexpr ImGuiWindowFlags kListFlags = ImGuiWindowFlags_NoNav;

void PanelLabel(const char *text)
{
    ImGui::SetCursorPos(ImVec2(PanelPadding(), Ui(12.0f)));
    PushText(TextStyle::Secondary);
    ImGui::TextDisabled("%s", text);
    PopText();
}

/** Height of the label above the notes and above the songs. */
float LabelHeight() { return Ui(42.0f); }

/** The notes of the current song, scrolling if they don't fit. */
void DrawNotes(const SetlistItem &item, float height)
{
    const float width = ImGui::GetWindowWidth();
    const float pad = PanelPadding();
    PanelLabel("Notes");
    ImGui::SetCursorPos(ImVec2(0.0f, LabelHeight()));
    // Each song has its own region, so that each starts at the top.
    ImGui::PushID(static_cast<int>(item.id));
    ImGui::BeginChild("##notes", ImVec2(width, height - LabelHeight() - Ui(8.0f)),
                      ImGuiChildFlags_None, kListFlags);
    ImGui::SetCursorPos(ImVec2(pad, 0.0f));
    ImGui::PushTextWrapPos(width - pad);
    PushText(TextStyle::Bar);
    if (item.notes.empty())
        ImGui::TextDisabled("No notes for this song");
    else
        ImGui::TextUnformatted(item.notes.c_str());
    PopText();
    ImGui::PopTextWrapPos();
    ImGui::EndChild();
    ImGui::PopID();
}

/** One song: its place, name, key and tempo. Click to go to it. */
void DrawSong(AppContext &ctx, const SetlistItem &item, int index, bool current)
{
    const float width = ImGui::GetWindowWidth();
    const SongColumns columns = SetlistColumns(width, Ui(56.0f));
    const bool missing = !current && SongFileMissing(ctx, item.fullPath);
    const std::string name = DisplayName(item.name);
    const ImVec4 dim = current ? Theme::OnCurrent : Theme::TextDim;
    const ImVec4 color = current ? Theme::OnCurrent
                                 : missing ? Theme::TextDim : Theme::Text;

    ImGui::PushID(static_cast<int>(item.id));
    const ListRowState row =
        ListRow("##song", width, RowHeight(), current ? &Theme::Current : nullptr);
    if (row.clicked && missing)
        ShowNotice(ctx.ui, "File not found: " + item.fullPath);
    else if (row.clicked && !current)
        Later([&ctx, index] {
            PlaySetlist(ctx, ctx.setlists.GetActiveSetlistIndex(), index);
        });

    RowText(row, PanelPadding(), columns.name - PanelPadding(),
            std::to_string(index + 1).c_str(), dim);
    PushText(current ? TextStyle::Strong : TextStyle::Body);
    if (RowText(row, columns.name, columns.nameW, name.c_str(), color))
        TooltipIfHovered(name.c_str());
    PopText();
    PushText(TextStyle::Strong);
    RowText(row, columns.key, columns.keyW, item.key.c_str(), color);
    PopText();
    if (item.bpm > 0)
        RowText(row, columns.tempo, columns.tempoW,
                std::to_string(item.bpm).c_str(), dim, true);
    EndRow(row);
    ImGui::PopID();
}

void DrawSongs(AppContext &ctx, const Setlist &setlist, float top, float height)
{
    ImGui::SetCursorPos(ImVec2(0.0f, top));
    ImGui::BeginChild("##songs", ImVec2(ImGui::GetWindowWidth(), height),
                      ImGuiChildFlags_None,
                      kListFlags | ImGuiWindowFlags_NoScrollWithMouse);
    PanelLabel("Songs");
    ImGui::SetCursorPos(ImVec2(0.0f, LabelHeight()));
    ImGui::BeginChild("##rows",
                      ImVec2(ImGui::GetWindowWidth(), height - LabelHeight()),
                      ImGuiChildFlags_None, kListFlags);
    // Bring the current song into view when it changes, but let the user scroll.
    const int currentIndex = ctx.setlists.GetActiveItemIndex();
    int *shown = ImGui::GetStateStorage()->GetIntRef(ImGui::GetID("##shown"), -1);
    const bool scroll = ImGui::IsWindowAppearing() || *shown != currentIndex;
    *shown = currentIndex;

    const auto &items = setlist.GetItems();
    for (int i = 0; i < static_cast<int>(items.size()); i++)
    {
        const bool current = i == currentIndex;
        DrawSong(ctx, items[static_cast<size_t>(i)], i, current);
        if (current && scroll)
            ImGui::SetScrollFromPosY(ImGui::GetCursorScreenPos().y -
                                         ImGui::GetWindowPos().y -
                                         RowHeight() * 0.5f,
                                     0.5f);
    }
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
    ImGui::EndChild();
    ImGui::EndChild();
}

/**
 * Notes above the songs of the setlist. The songs get the height they need, up
 * to a limit. That depends only on the setlist, so nothing moves between songs.
 */
void DrawSidePanel(AppContext &ctx, const Setlist &setlist,
                   const SetlistItem &item, ImVec2 pos, ImVec2 size)
{
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Theme::Panel);
    ImGui::BeginChild("##panel", size, ImGuiChildFlags_None,
                      kListFlags | ImGuiWindowFlags_NoScrollbar |
                          ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();
    // The parts inside are clear, or they would cover the line between them.
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    float songsTop = 0.0f;
    if (ctx.ui.perfShowNotes)
    {
        const float needed =
            LabelHeight() +
            RowHeight() * static_cast<float>(setlist.GetItemCount()) + Ui(12.0f);
        songsTop = size.y - (std::min)(needed, size.y * 0.6f);
        DrawNotes(item, songsTop);
        const float y = pos.y + songsTop;
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(pos.x, y), ImVec2(pos.x + size.x, y),
            ImGui::GetColorU32(Theme::Divider));
    }
    DrawSongs(ctx, setlist, songsTop, size.y - songsTop);
    ImGui::PopStyleColor();
    ImGui::EndChild();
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
    // The same space around the pages as between them
    const ImVec2 pagesPos(pos.x + gap, pos.y + gap);
    ImVec2 pagesSize(size.x - gap * 2.0f, size.y - barH - gap * 2.0f);

    // A chart opened outside a setlist has neither songs nor notes to show.
    const SetlistItem *item = ctx.setlists.GetActiveItem();
    const int setlistIndex = ctx.setlists.GetActiveSetlistIndex();
    const Setlist *setlist =
        item ? ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex)) : nullptr;
    ImVec2 panelSize(0.0f, size.y - barH);
    if (setlist)
    {
        panelSize.x = (std::min)(
            std::clamp(size.x * 0.22f, Ui(290.0f), Ui(420.0f)), size.x * 0.45f);
        pagesSize.x -= panelSize.x;
    }

    // Two pages for the whole file or for none of it, so that turning a page
    // never changes which pages belong together.
    const double pairHeight = pagesSize.y * (setlist ? kSmallestPair : 1.0);
    const bool pair = ui.perfTwoPages && PairFits(viewer.GetPageSizes(),
                                                  pagesSize.x, pairHeight, gap);
    viewer.SetPagesPerView(pair ? 2 : 1);
    viewer.Update();

    const bool pointerActive =
        ImGui::GetTime() - ui.perfLastActivity < kIdleSeconds;
    if (!pointerActive)
        ImGui::SetMouseCursor(ImGuiMouseCursor_None);

    BeginPane("##Perform", pos, size, Theme::Canvas, kPerformFlags);

    DrawPages(viewer, pagesPos, pagesSize, gap);
    ImGui::SetCursorScreenPos(pos);
    if (ImGui::InvisibleButton("##pages", ImVec2(size.x - panelSize.x, size.y - barH)))
    {
        const bool forward =
            ImGui::GetMousePos().x >= pagesPos.x + pagesSize.x * 0.5f;
        Later([&ctx, forward] {
            if (forward && CanGoNext(ctx))
                GoNext(ctx);
            else if (!forward && CanGoPrevious(ctx))
                GoPrevious(ctx);
        });
    }
    // The bar and the panel are one surface, with a line towards the pages.
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const ImVec2 corner(pos.x + size.x - panelSize.x, pos.y + size.y - barH);
    const ImVec2 end(pos.x + size.x, pos.y + size.y);
    const ImU32 line = ImGui::GetColorU32(Theme::Divider);
    dl->AddRectFilled(ImVec2(pos.x, corner.y), end,
                      ImGui::GetColorU32(Theme::Panel));
    dl->AddRectFilled(ImVec2(pos.x, corner.y), ImVec2(end.x, corner.y + kDivider),
                      line);
    if (setlist)
    {
        dl->AddRectFilled(ImVec2(corner.x, pos.y),
                          ImVec2(corner.x + kDivider, corner.y), line);
        DrawSidePanel(ctx, *setlist, *item, ImVec2(corner.x + kDivider, pos.y),
                      ImVec2(panelSize.x - kDivider, panelSize.y));
    }
    DrawBar(ctx, ImVec2(pos.x, pos.y + size.y - barH), ImVec2(size.x, barH),
            pointerActive);
    ImGui::End();
}
