#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "imgui.h"
#include "imgui_internal.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
const ImGuiWindowFlags kPanelFlags =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;

const Setlist *ActiveSetlist(const AppContext &ctx)
{
    if (!ctx.setlists.IsActive())
        return nullptr;
    return ctx.setlists.GetSetlist(
        static_cast<size_t>(ctx.setlists.GetActiveSetlistIndex()));
}

struct PageInteraction
{
    bool hovered = false;
    bool clicked = false;
    ImVec2 clickPos;
    ImVec2 pageMin;
    ImVec2 pageMax;
};

/**
 * Draws the current page centered in a scrollable child region. Zoom is a
 * multiplier on top of the fit mode. Dragging pans when the page overflows.
 */
PageInteraction DrawPageSurface(const PdfViewer &viewer, FitMode fitMode,
                                float zoom, const char *id, ImVec2 size, float margin,
                                bool shadow, bool allowCtrlWheelZoom,
                                PdfViewer *zoomTarget)
{
    PageInteraction result;
    ImGuiIO &io = ImGui::GetIO();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild(id, size, ImGuiChildFlags_None,
                      ImGuiWindowFlags_HorizontalScrollbar |
                          ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();

    const GLuint texture = viewer.GetTexture();
    const int texW = viewer.GetTextureWidth();
    const int texH = viewer.GetTextureHeight();
    if (texture && texW > 0 && texH > 0)
    {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float aw = (std::max)(40.0f, avail.x - margin * 2.0f);
        const float ah = (std::max)(40.0f, avail.y - margin * 2.0f);
        const float aspect = static_cast<float>(texW) / static_cast<float>(texH);

        float fitW = aw;
        if (fitMode == FitMode::Page)
            fitW = (std::min)(aw, ah * aspect);
        const float dispW = fitW * zoom;
        const float dispH = dispW / aspect;

        const float contentW = (std::max)(avail.x, dispW + margin * 2.0f);
        const float contentH = (std::max)(avail.y, dispH + margin * 2.0f);

        ImGui::SetCursorPos(ImVec2((contentW - dispW) * 0.5f,
                                   (contentH - dispH) * 0.5f));
        const ImVec2 p = ImGui::GetCursorScreenPos();
        result.pageMin = p;
        result.pageMax = ImVec2(p.x + dispW, p.y + dispH);

        ImDrawList *dl = ImGui::GetWindowDrawList();
        if (shadow)
        {
            for (int i = 0; i < 6; i++)
            {
                const float grow = 2.0f + static_cast<float>(i) * 3.0f;
                dl->AddRectFilled(
                    ImVec2(p.x - grow, p.y - grow + 6.0f),
                    ImVec2(p.x + dispW + grow, p.y + dispH + grow + 6.0f),
                    IM_COL32(0, 0, 0, 20), 6.0f + grow);
            }
        }
        ImGui::Image((ImTextureID)(void *)(uintptr_t)texture,
                     ImVec2(dispW, dispH));

        // Reserve the full scrollable extent.
        ImGui::SetCursorPos(ImVec2(0, 0));
        ImGui::Dummy(ImVec2(contentW, contentH));

        result.hovered = ImGui::IsWindowHovered();
        if (result.hovered)
        {
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3.0f))
            {
                ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
                ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
            }
            if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
            {
                const ImVec2 d(io.MousePos.x - io.MouseClickedPos[0].x,
                               io.MousePos.y - io.MouseClickedPos[0].y);
                if (d.x * d.x + d.y * d.y < 25.0f)
                {
                    result.clicked = true;
                    result.clickPos = io.MousePos;
                }
            }
            if (allowCtrlWheelZoom && zoomTarget && io.KeyCtrl &&
                io.MouseWheel != 0.0f)
            {
                if (io.MouseWheel > 0.0f)
                    zoomTarget->ZoomIn(1.1f);
                else
                    zoomTarget->ZoomOut(1.1f);
            }
        }
    }
    ImGui::EndChild();
    return result;
}

void DrawCenteredText(ImDrawList *dl, ImVec2 center, const char *text,
                      ImU32 color)
{
    const ImVec2 ts = ImGui::CalcTextSize(text);
    dl->AddText(ImVec2(center.x - ts.x * 0.5f, center.y - ts.y * 0.5f), color,
                text);
}

void DrawEmptyCanvas(AppContext &ctx, ImVec2 pos, ImVec2 size)
{
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 c(pos.x + size.x * 0.5f, pos.y + size.y * 0.42f);

    // Ghost page
    const float pw = (std::min)(150.0f, size.x * 0.4f);
    const float ph = pw * 1.3f;
    dl->AddRectFilled(ImVec2(c.x - pw * 0.5f, c.y - ph * 0.5f - 30.0f),
                      ImVec2(c.x + pw * 0.5f, c.y + ph * 0.5f - 30.0f),
                      ImGui::GetColorU32(ImVec4(1, 1, 1, 0.04f)), 8.0f);
    DrawIcon(dl, Icon::Folder, ImVec2(c.x, c.y - 30.0f), 44.0f,
             ImGui::GetColorU32(ImVec4(1, 1, 1, 0.22f)));

    float y = c.y + ph * 0.5f - 6.0f;
    PushTitleFont(1.2f);
    const char *title = ctx.library.IsLoaded() ? "Choose a song to begin"
                                               : "Open a folder of PDFs";
    DrawCenteredText(dl, ImVec2(c.x, y), title,
                     ImGui::GetColorU32(Theme::Text));
    PopTitleFont();
    y += ImGui::GetTextLineHeight() * 1.5f;
    DrawCenteredText(dl, ImVec2(c.x, y),
                     ctx.library.IsLoaded()
                         ? "Pick a PDF from the Library, or play a setlist."
                         : "Your charts will appear in the Library.",
                     ImGui::GetColorU32(Theme::TextDim));

    if (!ctx.library.IsLoaded())
    {
        const float bw = IconLabelButtonWidth("Open Folder");
        ImGui::SetCursorScreenPos(
            ImVec2(c.x - bw * 0.5f, y + ImGui::GetTextLineHeight() * 1.2f));
        if (IconLabelButton("##emptyOpen", Icon::Folder, "Open Folder", true))
            OpenLibraryFolder(ctx);
    }
}

} // namespace

// =============================================================================
// Toolbar
// =============================================================================

void RenderToolbar(AppContext &ctx, const Layout &l)
{
    AppUiState &ui = ctx.ui;
    PdfViewer &viewer = ctx.viewer;
    const bool hasDoc = viewer.IsLoaded();

    ImGui::SetNextWindowPos(l.origin);
    ImGui::SetNextWindowSize(ImVec2(l.size.x, l.toolbarH));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Panel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 9.0f));
    ImGui::Begin("##Toolbar", nullptr,
                 kPanelFlags | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddLine(ImVec2(l.origin.x, l.origin.y + l.toolbarH - 1.0f),
                ImVec2(l.origin.x + l.size.x, l.origin.y + l.toolbarH - 1.0f),
                ImGui::GetColorU32(Theme::Border));

    const float h = ImGui::GetFrameHeight();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float padX = 12.0f;
    const float winW = ImGui::GetWindowWidth();

    // ---- Measure the right-hand groups first so the title can flex ----
    const float pageBoxW = ImGui::CalcTextSize("9999").x +
                           ImGui::GetStyle().FramePadding.x * 2.0f;
    const float navW = h + spacing + pageBoxW + spacing +
                       ImGui::CalcTextSize("/ 999").x + spacing + h;
    const float zoomW = ImGui::CalcTextSize("500%").x + 44.0f;
    const float performW = IconLabelButtonWidth("Perform");

    // Setlist slot: Stop while playing, otherwise Resume the last one played.
    const bool live = ctx.setlists.IsActive();
    const int lastIdx = ctx.setlists.GetLastPlayedSetlistIndex();
    const Setlist *lastSetlist =
        lastIdx >= 0 ? ctx.setlists.GetSetlist(static_cast<size_t>(lastIdx))
                     : nullptr;
    const bool canResume = !live && lastSetlist && lastSetlist->GetItemCount() > 0;
    const char *slotLabel =
        live ? "Stop setlist" : canResume ? "Resume setlist" : nullptr;
    const float slotW = slotLabel ? IconLabelButtonWidth(slotLabel) + spacing : 0.0f;
    const float rightW = zoomW + spacing + slotW + performW;
    const float navX = winW - padX - rightW - spacing * 3.0f - navW;

    // ---- Left: sidebar toggle + title (+ live chip) ----
    if (IconButton("##toggleSidebar", Icon::Sidebar,
                   "Show or hide the sidebar", ui.sidebarVisible, h))
        ui.sidebarVisible = !ui.sidebarVisible;

    ImGui::SameLine(0.0f, spacing * 1.5f);
    const float titleX = ImGui::GetCursorPosX();
    float titleAvail = navX - spacing * 2.0f - titleX;
    if (titleAvail >= 90.0f)
    {
        std::string chip;
        float chipW = 0.0f;
        if (live)
        {
            if (const Setlist *sl = ActiveSetlist(ctx))
                chip = "LIVE " +
                       std::to_string(ctx.setlists.GetActiveItemIndex() + 1) +
                       "/" + std::to_string(sl->GetItemCount());
            chipW = chip.empty() ? 0.0f : StatusBadgeWidth(chip.c_str()) + spacing;
        }

        const std::string title =
            hasDoc ? DisplayName(viewer.GetFilename()) : "No document";
        PushTitleFont(1.05f);
        const float textW = ImGui::CalcTextSize(title.c_str()).x;
        const float drawW = (std::min)(textW + 2.0f, (std::max)(40.0f, titleAvail - chipW));
        const ImVec2 sp = ImGui::GetCursorScreenPos();
        TextClipped(dl, ImVec2(sp.x, sp.y + (h - ImGui::GetTextLineHeight()) * 0.5f),
                    drawW,
                    ImGui::GetColorU32(hasDoc ? Theme::Text : Theme::TextDim),
                    title.c_str());
        PopTitleFont();
        ImGui::Dummy(ImVec2(drawW, h));
        if (!chip.empty())
        {
            ImGui::SameLine(0.0f, spacing);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() +
                                 (h - ImGui::GetTextLineHeight() - 4.0f) * 0.5f);
            StatusBadge(chip.c_str(), Theme::Live);
        }
    }

    // ---- Page navigation ----
    ImGui::SameLine(navX);
    ImGui::SetCursorPosY(ImGui::GetStyle().WindowPadding.y);
    ImGui::BeginDisabled(!hasDoc);

    ImGui::BeginDisabled(!CanGoPrevious(ctx));
    if (IconButton("##prev", Icon::Prev, "Previous page", false, h))
        GoPrevious(ctx);
    ImGui::EndDisabled();

    ImGui::SameLine();
    static char pageBuf[8] = "1";
    static bool editingPage = false;
    if (!editingPage)
        std::snprintf(pageBuf, sizeof(pageBuf), "%d",
                      hasDoc ? viewer.GetCurrentPage() + 1 : 0);
    ImGui::SetNextItemWidth(pageBoxW);
    bool pageEntered =
        ImGui::InputText("##pageBox", pageBuf, sizeof(pageBuf),
                         ImGuiInputTextFlags_CharsDecimal |
                             ImGuiInputTextFlags_AutoSelectAll |
                             ImGuiInputTextFlags_EnterReturnsTrue);
    editingPage = ImGui::IsItemActive();
    TooltipIfHovered("Go to page");
    if (pageEntered)
    {
        const int target = std::atoi(pageBuf);
        if (hasDoc && target >= 1)
            viewer.GoToPage((std::min)(target, viewer.GetPageCount()) - 1);
        ImGui::ClearActiveID();
        editingPage = false;
    }

    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(Theme::TextDim, "/ %d",
                       hasDoc ? viewer.GetPageCount() : 0);

    ImGui::SameLine();
    ImGui::BeginDisabled(!CanGoNext(ctx));
    if (IconButton("##next", Icon::Next, "Next page", false, h))
        GoNext(ctx);
    ImGui::EndDisabled();

    // ---- Zoom menu ----
    ImGui::SameLine(0.0f, spacing * 3.0f);
    char zoomLabel[16];
    std::snprintf(zoomLabel, sizeof(zoomLabel), "%.0f%%",
                  viewer.GetZoom() * 100.0f);
    if (DropdownButton("##zoomMenu", zoomLabel, zoomW, h))
        ImGui::OpenPopup("##zoomPopup");
    const ImVec2 zoomMax = ImGui::GetItemRectMax();
    TooltipIfHovered("Zoom and view options");
    ImGui::EndDisabled(); // !hasDoc

    ImGui::SetNextWindowPos(ImVec2(zoomMax.x, zoomMax.y + 4.0f),
                            ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    if (ImGui::BeginPopup("##zoomPopup"))
    {
        if (ImGui::MenuItem("Zoom In", SC("+")))
            viewer.ZoomIn();
        if (ImGui::MenuItem("Zoom Out", SC("-")))
            viewer.ZoomOut();
        if (ImGui::MenuItem("Actual Fit", SC("0")))
            viewer.ResetZoom();
        ImGui::Separator();
        if (ImGui::MenuItem("Fit Page", nullptr, ui.fitMode == FitMode::Page))
            ui.fitMode = FitMode::Page;
        if (ImGui::MenuItem("Fit Width", nullptr,
                            ui.fitMode == FitMode::Width))
            ui.fitMode = FitMode::Width;
        ImGui::Separator();
        ImGui::MenuItem("Page Thumbnails", nullptr, &ui.showPageStrip);
        ImGui::EndPopup();
    }

    // ---- Stop / Resume setlist ----
    if (slotLabel)
    {
        ImGui::SameLine();
        if (live)
        {
            if (IconLabelButton("##stopSetlist", Icon::Stop, slotLabel, false, h))
                StopSetlist(ctx);
            TooltipIfHovered("Stop playing the setlist and keep this song open");
        }
        else
        {
            const int item = (std::min)(
                (std::max)(0, ctx.setlists.GetLastPlayedItemIndex()),
                static_cast<int>(lastSetlist->GetItemCount()) - 1);
            if (IconLabelButton("##resumeSetlist", Icon::Play, slotLabel, false, h))
            {
                ui.selectedSetlistIndex = lastIdx;
                PlaySetlist(ctx, lastIdx, item);
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
                ImGui::SetTooltip("Resume \"%s\" at song %d",
                                  lastSetlist->GetName().c_str(), item + 1);
        }
    }

    // ---- Perform ----
    ImGui::SameLine();
    const bool canPerform = hasDoc || ui.selectedSetlistIndex >= 0;
    ImGui::BeginDisabled(!canPerform);
    if (IconLabelButton("##perform", Icon::Perform, "Perform", true, h))
        EnterPerformMode(ctx);
    ImGui::EndDisabled();
    TooltipIfHovered("Performance mode (F5)");

    ImGui::End();
}

// =============================================================================
// Canvas
// =============================================================================

void RenderCanvas(AppContext &ctx, const Layout &l)
{
    const float w = l.CanvasW();
    const float hgt = l.BodyH();
    if (w < 40.0f || hgt < 40.0f)
        return;

    ImGui::SetNextWindowPos(ImVec2(l.CanvasX(), l.BodyY()));
    ImGui::SetNextWindowSize(ImVec2(w, hgt));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Canvas);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##Canvas", nullptr,
                 kPanelFlags | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    if (ctx.viewer.IsLoaded() && ctx.viewer.GetTexture())
        DrawPageSurface(ctx.viewer, ctx.ui.fitMode, ctx.viewer.GetZoom(),
                        "##page", ImVec2(w, hgt), 28.0f,
                        true, true, &ctx.viewer);
    else if (ctx.viewer.IsLoaded())
        DrawCenteredText(ImGui::GetWindowDrawList(),
                         ImVec2(l.CanvasX() + w * 0.5f, l.BodyY() + hgt * 0.5f),
                         "This page can't be displayed.",
                         ImGui::GetColorU32(Theme::TextDim));
    else
        DrawEmptyCanvas(ctx, ImVec2(l.CanvasX(), l.BodyY()), ImVec2(w, hgt));

    ImGui::End();
}

// =============================================================================
// Performance mode
// =============================================================================

void RenderPerformanceMode(AppContext &ctx, const ImGuiViewport *viewport)
{
    AppUiState &ui = ctx.ui;
    PdfViewer &viewer = ctx.viewer;
    const ImVec2 pos = viewport->Pos;
    const ImVec2 size = viewport->Size;

    const Setlist *setlist = ActiveSetlist(ctx);
    const SetlistItem *item = ctx.setlists.GetActiveItem();
    const SetlistItem *next = ctx.setlists.GetNextItem();
    const bool showNotes = setlist && item && ui.perfShowNotes;
    const float notesW =
        showNotes ? (std::max)(300.0f, size.x * 0.28f) : 0.0f;
    const float pageW = size.x - notesW;

    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::Begin("##Perform", nullptr,
                 kPanelFlags | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    // ---- Page ----
    PageInteraction page = DrawPageSurface(viewer, FitMode::Page, 1.0f, "##perfPage",
                                           ImVec2(pageW, size.y), 14.0f,
                                           false, false, nullptr);
    if (page.clicked)
    {
        const float mid = pos.x + pageW * 0.5f;
        if (page.clickPos.x >= mid)
        {
            if (CanGoNext(ctx))
                GoNext(ctx);
        }
        else if (CanGoPrevious(ctx))
        {
            GoPrevious(ctx);
        }
    }

    // ---- Notes panel ----
    if (showNotes)
    {
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, Theme::Panel);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20.0f, 18.0f));
        ImGui::BeginChild("##perfNotes", ImVec2(notesW, size.y),
                          ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 10.0f));
        SectionLabel("NOW PLAYING");
        ImGui::PushTextWrapPos(0.0f);
        PushTitleFont(1.25f);
        ImGui::TextWrapped("%s", DisplayName(item->name).c_str());
        PopTitleFont();
        ImGui::PopTextWrapPos();

        if (!item->key.empty())
        {
            const std::string k = "Key  " + item->key;
            StatusBadge(k.c_str(), Theme::Accent);
            if (item->bpm > 0)
                ImGui::SameLine();
        }
        if (item->bpm > 0)
        {
            const std::string b = std::to_string(item->bpm) + " BPM";
            StatusBadge(b.c_str(), Theme::Live);
        }

        if (!item->notes.empty())
        {
            ImGui::Spacing();
            SectionLabel("NOTES");
            ImGui::PushTextWrapPos(0.0f);
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.1f);
            ImGui::TextWrapped("%s", item->notes.c_str());
            ImGui::PopFont();
            ImGui::PopTextWrapPos();
        }
        ImGui::PopStyleVar();
        ImGui::EndChild();
    }

    // ---- Next-up pill (drawn on the foreground so it sits over the page) ----
    if (setlist && next && ui.perfShowNextUp)
    {
        const std::string text = "Next  " + DisplayName(next->name);
        const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
        const ImVec2 pad(16.0f, 9.0f);
        const ImVec2 max(pos.x + pageW - 18.0f, pos.y + size.y - 18.0f);
        const ImVec2 min(max.x - ts.x - pad.x * 2.0f, max.y - ts.y - pad.y * 2.0f);
        ImDrawList *fg = ImGui::GetForegroundDrawList();
        fg->AddRectFilled(min, max, IM_COL32(20, 22, 28, 215), (max.y - min.y) * 0.5f);
        fg->AddRect(min, max, IM_COL32(255, 255, 255, 30), (max.y - min.y) * 0.5f);
        fg->AddText(ImVec2(min.x + pad.x, min.y + pad.y),
                    ImGui::GetColorU32(Theme::Text), text.c_str());
    }

    ImGui::End();

    // ---- Overlay bar (fades after inactivity) ----
    const double idle = ImGui::GetTime() - ui.perfLastActivity;
    const float alpha =
        static_cast<float>(std::clamp((2.6 - idle) / 0.5, 0.0, 1.0));
    if (alpha > 0.01f)
    {
        const float barH = ImGui::GetFrameHeight() + 34.0f;
        ImGui::SetNextWindowPos(pos);
        ImGui::SetNextWindowSize(ImVec2(pageW, barH));
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
        ImGui::Begin("##PerfOverlay", nullptr,
                     kPanelFlags | ImGuiWindowFlags_NoScrollbar);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        ImDrawList *dl = ImGui::GetWindowDrawList();
        dl->AddRectFilledMultiColor(
            pos, ImVec2(pos.x + pageW, pos.y + barH),
            ImGui::GetColorU32(ImVec4(0, 0, 0, 0.85f)),
            ImGui::GetColorU32(ImVec4(0, 0, 0, 0.85f)),
            ImGui::GetColorU32(ImVec4(0, 0, 0, 0)),
            ImGui::GetColorU32(ImVec4(0, 0, 0, 0)));

        const float h = ImGui::GetFrameHeight();
        if (IconLabelButton("##perfExit", Icon::Close, "Exit", false, h))
            ExitPerformMode(ctx);
        TooltipIfHovered("Exit performance mode (Esc)");

        ImGui::SameLine(0.0f, 16.0f);
        const std::string title =
            DisplayName(item ? item->name : viewer.GetFilename());
        const ImVec2 sp = ImGui::GetCursorScreenPos();
        PushTitleFont(1.15f);
        dl->AddText(ImVec2(sp.x, sp.y + (h - ImGui::GetTextLineHeight()) * 0.5f),
                    ImGui::GetColorU32(Theme::Text), title.c_str());
        const float titleW = ImGui::CalcTextSize(title.c_str()).x;
        PopTitleFont();
        ImGui::Dummy(ImVec2(titleW, h));

        std::string info;
        if (setlist)
            info = "Song " + std::to_string(ctx.setlists.GetActiveItemIndex() + 1) +
                   "/" + std::to_string(setlist->GetItemCount()) + "  ·  ";
        info += "Page " + std::to_string(viewer.GetCurrentPage() + 1) + "/" +
                std::to_string(viewer.GetPageCount());
        const float iw = ImGui::CalcTextSize(info.c_str()).x;
        dl->AddText(ImVec2(pos.x + pageW - 16.0f - iw,
                           sp.y + (h - ImGui::GetTextLineHeight()) * 0.5f),
                    ImGui::GetColorU32(Theme::TextDim), info.c_str());

        ImGui::End();
        ImGui::PopStyleVar();
    }
}
