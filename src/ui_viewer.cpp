#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "imgui.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

namespace
{
/**
 * Draws the current page centered in a scrollable child region. Zoom is a
 * multiplier on top of the fit mode. Dragging pans when the page overflows.
 */
void DrawPageSurface(PdfViewer &viewer, FitMode fitMode, ImVec2 size,
                     float margin)
{
    ImGuiIO &io = ImGui::GetIO();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("##page", size, ImGuiChildFlags_None,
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
        const float dispW = fitW * viewer.GetZoom();
        const float dispH = dispW / aspect;

        const float contentW = (std::max)(avail.x, dispW + margin * 2.0f);
        const float contentH = (std::max)(avail.y, dispH + margin * 2.0f);

        ImGui::SetCursorPos(ImVec2((contentW - dispW) * 0.5f,
                                   (contentH - dispH) * 0.5f));
        ImGui::Image((ImTextureID)(void *)(uintptr_t)texture,
                     ImVec2(dispW, dispH));

        // Reserve the full scrollable extent.
        ImGui::SetCursorPos(ImVec2(0, 0));
        ImGui::Dummy(ImVec2(contentW, contentH));

        if (ImGui::IsWindowHovered())
        {
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3.0f))
            {
                ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
                ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
            }
            if (io.KeyCtrl && io.MouseWheel > 0.0f)
                viewer.ZoomIn(1.1f);
            else if (io.KeyCtrl && io.MouseWheel < 0.0f)
                viewer.ZoomOut(1.1f);
        }
    }
    ImGui::EndChild();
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
    const ImVec2 c(pos.x + size.x * 0.5f, pos.y + size.y * 0.485f);

    if (!ctx.library.IsLoaded())
    {
        // Add songs has the same button.
        if (ctx.ui.addSongsOpen)
            return;
        const ImVec2 button(Ui(260.0f), Ui(44.0f));
        ImGui::SetCursorScreenPos(
            ImVec2(c.x - button.x * 0.5f, c.y - button.y * 0.5f));
        if (PrimaryButton("Choose your charts folder", button))
            Later([&ctx] { OpenLibraryFolder(ctx); });
        return;
    }

    std::string title = "Choose a song";
    std::string hint;
    if (ctx.ui.addSongsOpen)
    {
        hint = "Click one to see its chart here.";
    }
    PushText(TextStyle::PanelTitle);
    DrawCenteredText(dl, c, FitText(title, size.x).c_str(),
                     ImGui::GetColorU32(Theme::Text));
    PopText();
    DrawCenteredText(dl, ImVec2(c.x, c.y + Ui(27.0f)),
                     FitText(hint, size.x).c_str(),
                     ImGui::GetColorU32(Theme::TextDim));
}

/** The page number, which turns into a field when clicked. */
void DrawPageNumber(PdfViewer &viewer, float width)
{
    static bool editing = false;
    static bool focus = false;
    static char buffer[8] = "";
    if (!editing)
    {
        const std::string text = std::to_string(viewer.GetCurrentPage() + 1) +
                                 " of " + std::to_string(viewer.GetPageCount());
        const float x = ImGui::GetCursorPosX();
        const float textW = ImGui::CalcTextSize(text.c_str()).x + 12.0f;
        ImGui::SetCursorPosX(x + (width - textW) * 0.5f);
        if (TextButton((text + "###page").c_str()))
        {
            editing = focus = true;
            std::snprintf(buffer, sizeof(buffer), "%d",
                          viewer.GetCurrentPage() + 1);
        }
        TooltipIfHovered("Go to page");
        ImGui::SameLine();
        ImGui::SetCursorPosX(x + width);
        return;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::Outline);
    ImGui::SetNextItemWidth(width);
    if (focus)
        ImGui::SetKeyboardFocusHere();
    if (ImGui::InputText("##pageField", buffer, sizeof(buffer),
                         ImGuiInputTextFlags_CharsDecimal |
                             ImGuiInputTextFlags_AutoSelectAll |
                             ImGuiInputTextFlags_EnterReturnsTrue))
    {
        const int target = std::atoi(buffer);
        if (target >= 1)
            viewer.GoToPage((std::min)(target, viewer.GetPageCount()) - 1);
    }
    if (!focus && !ImGui::IsItemActive())
        editing = false;
    focus = false;
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::SameLine();
}

void DrawZoomMenu(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (ImGui::MenuItem("Zoom in", SC("+")))
        ctx.viewer.ZoomIn();
    if (ImGui::MenuItem("Zoom out", SC("-")))
        ctx.viewer.ZoomOut();
    if (ImGui::MenuItem("Reset zoom", SC("0")))
        ctx.viewer.ResetZoom();
    ImGui::Separator();
    if (ImGui::MenuItem("Fit page", nullptr, ui.fitMode == FitMode::Page))
        ui.fitMode = FitMode::Page;
    if (ImGui::MenuItem("Fit width", nullptr, ui.fitMode == FitMode::Width))
        ui.fitMode = FitMode::Width;
}

/** A failed save must stay visible even without the panel. */
void DrawStatusWithoutPanel(AppContext &ctx, const Layout &l)
{
    if (ctx.ui.panelVisible)
        return;
    ImGui::SetCursorPos(ImVec2(Ui(12.0f), l.CanvasH() - Ui(12.0f) -
                                              ImGui::GetFrameHeight()));
    DrawSaveStatus(ctx, (std::min)(l.CanvasW() * 0.45f, Ui(330.0f)));
}
} // namespace

void RenderToolbar(AppContext &ctx, const Layout &l)
{
    AppUiState &ui = ctx.ui;
    PdfViewer &viewer = ctx.viewer;
    const float w = l.stripW + l.CanvasW();
    if (l.barH <= 0.0f || w < 40.0f)
        return;

    ImGui::SetNextWindowPos(ImVec2(l.StripX(), l.origin.y));
    ImGui::SetNextWindowSize(ImVec2(w, l.barH));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Toolbar);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##Toolbar", nullptr, kPaneFlags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    const float size = Ui(34.0f);
    const float pad = Ui(16.0f);
    const float gap = Ui(18.0f);
    const float iconY = (l.barH - size) * 0.5f;
    const float textY = (l.barH - ImGui::GetFrameHeight()) * 0.5f;
    float left = pad;
    ImGui::SetCursorPos(ImVec2(left, iconY));
    if (IconButton("##panel", Icon::Panel,
                   ui.panelVisible ? "Hide setlist (" SC("B") ")"
                                   : "Show setlist (" SC("B") ")",
                   ui.panelVisible, size))
        Later([&ctx] { TogglePanel(ctx); });
    left += size + Ui(12.0f);

    if (!viewer.IsLoaded())
    {
        ImGui::End();
        return;
    }

    std::string zoom = ui.fitMode == FitMode::Page ? "Fit page" : "Fit width";
    if (std::fabs(viewer.GetZoom() - 1.0f) > 0.005f)
        zoom = std::to_string(static_cast<int>(
                   std::lround(viewer.GetZoom() * 100.0f))) +
               "%";
    // Wide enough for every label, so that nothing moves while zooming.
    const float zoomW = ImGui::CalcTextSize("Fit width").x + Ui(36.0f);
    const float pageW = ImGui::CalcTextSize("000 of 000").x + 12.0f;
    const bool hasDetails = ui.panelView == PanelView::Setlist &&
                            !ui.addSongsOpen && ctx.setlists.IsActive();

    // In a narrow window the least needed controls go first; the menu, keys and
    // zoom menu still have them.
    bool steps = true, thumbs = true, zoomLabel = true;
    const auto needed = [&] {
        float total = size * 2.0f + pageW + pad;
        if (zoomLabel)
            total += gap + zoomW + (steps ? size * 2.0f : 0.0f);
        if (thumbs || hasDetails)
            total += gap + (thumbs ? size : 0.0f) + (hasDetails ? size : 0.0f);
        return total;
    };
    const float room = w - left;
    if (needed() > room)
        steps = false;
    if (needed() > room)
        thumbs = false;
    if (needed() > room)
        zoomLabel = false;

    float x = w - needed();
    const SetlistItem *item =
        ui.previewing ? nullptr : ctx.setlists.GetActiveItem();
    const std::string title =
        DisplayName(item ? item->name : viewer.GetFilename());
    const float titleW = x - gap - left;
    if (titleW > Ui(60.0f))
    {
        PushText(TextStyle::Strong);
        const ImVec2 at(ImGui::GetWindowPos().x + left,
                        ImGui::GetWindowPos().y +
                            (l.barH - ImGui::GetTextLineHeight()) * 0.5f);
        const bool cut = TextClipped(ImGui::GetWindowDrawList(), at, titleW,
                                     ImGui::GetColorU32(Theme::Text),
                                     title.c_str());
        PopText();
        ImGui::SetCursorPos(ImVec2(left, textY));
        ImGui::Dummy(ImVec2(titleW, ImGui::GetFrameHeight()));
        if (cut)
            TooltipIfHovered(title.c_str());
    }

    // Page
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::SetCursorPos(ImVec2(x, iconY));
    ImGui::BeginDisabled(!CanGoPrevious(ctx));
    if (IconButton("##prev", Icon::Prev, "Previous page", false, size))
        Later([&ctx] { GoPrevious(ctx); });
    ImGui::EndDisabled();
    x += size;
    ImGui::SetCursorPos(ImVec2(x, textY));
    DrawPageNumber(viewer, pageW);
    x += pageW;
    ImGui::SetCursorPos(ImVec2(x, iconY));
    ImGui::BeginDisabled(!CanGoNext(ctx));
    if (IconButton("##next", Icon::Next, "Next page", false, size))
        Later([&ctx] { GoNext(ctx); });
    ImGui::EndDisabled();
    x += size;

    // Zoom
    if (zoomLabel)
    {
        x += gap;
        if (steps)
        {
            ImGui::SetCursorPos(ImVec2(x, iconY));
            if (IconButton("##zoomOut", Icon::Minus, "Zoom out (" SC("-") ")",
                           false, size))
                viewer.ZoomOut();
            x += size;
        }
        ImGui::SetCursorPos(ImVec2(x, textY));
        const float h = ImGui::GetFrameHeight();
        if (ImGui::Button("##zoom", ImVec2(zoomW, h)))
            ImGui::OpenPopup("##zoomMenu");
        const ImVec2 min = ImGui::GetItemRectMin();
        const float textW = ImGui::CalcTextSize(zoom.c_str()).x;
        const float textX = min.x + (zoomW - textW - Ui(20.0f)) * 0.5f;
        ImDrawList *dl = ImGui::GetWindowDrawList();
        dl->AddText(ImVec2(textX, min.y + ImGui::GetStyle().FramePadding.y),
                    ImGui::GetColorU32(Theme::Text), zoom.c_str());
        DrawIcon(dl, Icon::Down,
                 ImVec2(textX + textW + Ui(13.0f), min.y + h * 0.5f), Ui(12.0f),
                 ImGui::GetColorU32(Theme::TextDim));
        ImGui::SetNextWindowPos(ImVec2(min.x, l.origin.y + l.barH - 2.0f));
        if (ImGui::BeginPopup("##zoomMenu"))
        {
            // The spacing between menu items, not the toolbar's
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 8.0f));
            DrawZoomMenu(ctx);
            ImGui::PopStyleVar();
            ImGui::EndPopup();
        }
        x += zoomW;
        if (steps)
        {
            ImGui::SetCursorPos(ImVec2(x, iconY));
            if (IconButton("##zoomIn", Icon::Plus, "Zoom in (" SC("+") ")", false,
                           size))
                viewer.ZoomIn();
            x += size;
        }
    }

    // What is shown around the page
    x += gap;
    const auto toggle = [&](const char *id, Icon icon, const char *tooltip,
                            bool &on) {
        ImGui::SetCursorPos(ImVec2(x, iconY));
        const ImVec2 min = ImGui::GetCursorScreenPos();
        if (on)
            ImGui::GetWindowDrawList()->AddRectFilled(
                min, ImVec2(min.x + size, min.y + size),
                ImGui::GetColorU32(Theme::Hover), 4.0f);
        if (IconButton(id, icon, tooltip, on, size))
            on = !on;
        x += size;
    };
    if (thumbs)
        toggle("##thumbs", Icon::Thumbnails, "Page thumbnails", ui.showPageStrip);
    if (hasDetails)
    {
        ImGui::BeginDisabled(!l.detailsFit);
        toggle("##details", Icon::Details,
               l.detailsFit ? "Song details (" SC("I") ")"
                            : "Make the window wider to see song details",
               ui.showDetails);
        ImGui::EndDisabled();
    }
    ImGui::PopStyleVar();
    ImGui::End();
}

void RenderCanvas(AppContext &ctx, const Layout &l)
{
    AppUiState &ui = ctx.ui;
    const float w = l.CanvasW();
    const float h = l.CanvasH();
    if (w < 40.0f || h < 40.0f)
        return;

    const ImVec2 pos(l.CanvasX(), l.CanvasY());
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Canvas);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##Canvas", nullptr, kPaneFlags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    if (ui.panelView == PanelView::Home && !l.firstRun)
        DrawSetlists(ctx);
    else if (!ctx.viewer.IsLoaded())
        DrawEmptyCanvas(ctx, pos, ImVec2(w, h));
    else if (ctx.viewer.GetTexture())
        DrawPageSurface(ctx.viewer, ui.fitMode, ImVec2(w, h), Ui(20.0f));
    else
        DrawCenteredText(ImGui::GetWindowDrawList(),
                         ImVec2(pos.x + w * 0.5f, pos.y + h * 0.5f),
                         "This page can't be displayed.",
                         ImGui::GetColorU32(Theme::TextDim));
    DrawStatusWithoutPanel(ctx, l);
    ImGui::End();
}

void RenderPageStrip(AppContext &ctx, const Layout &l)
{
    PdfViewer &viewer = ctx.viewer;
    if (l.stripW <= 0.0f || !viewer.IsLoaded() || l.size.y < 80.0f)
        return;

    ImGui::SetNextWindowPos(ImVec2(l.StripX(), l.CanvasY()));
    ImGui::SetNextWindowSize(ImVec2(l.stripW, l.CanvasH()));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::AddPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##PageStrip", nullptr,
                 kPaneFlags & ~ImGuiWindowFlags_NoScrollbar &
                     ~ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    viewer.UpdateThumbnails(2);

    static std::string lastFile;
    static int lastPage = -1;
    if (lastFile != viewer.GetFilepath())
    {
        lastFile = viewer.GetFilepath();
        lastPage = -1;
    }

    const float width = l.stripW;
    const float thumbW = width - Ui(40.0f);
    const int current = viewer.GetCurrentPage();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    for (int p = 0; p < viewer.GetPageCount(); p++)
    {
        const PdfViewer::Thumbnail &t = viewer.GetThumbnail(p);
        const float aspect = (t.texture && t.height > 0)
                                 ? static_cast<float>(t.width) /
                                       static_cast<float>(t.height)
                                 : 0.773f;
        const float thumbH = thumbW / aspect;
        ImGui::PushID(p);
        PushText(p == current ? TextStyle::Strong : TextStyle::Body);
        const float rowH = thumbH + ImGui::GetTextLineHeight() + Ui(22.0f);
        const ListRowState row = ListRow("##page", width, rowH,
                                         p == current ? &Theme::Hover : nullptr);
        if (p == current && lastPage != current)
            ImGui::SetScrollHereY(0.35f);
        if (row.clicked)
            viewer.GoToPage(p);

        const ImVec2 min(row.min.x + (width - thumbW) * 0.5f,
                         row.min.y + Ui(10.0f));
        const ImVec2 max(min.x + thumbW, min.y + thumbH);
        if (t.texture)
            dl->AddImage((ImTextureID)(void *)(uintptr_t)t.texture, min, max);
        else
            dl->AddRectFilled(min, max, ImGui::GetColorU32(Theme::Canvas));
        const std::string label = std::to_string(p + 1);
        DrawCenteredText(
            dl,
            ImVec2(row.min.x + width * 0.5f,
                   max.y + Ui(4.0f) + ImGui::GetTextLineHeight() * 0.5f),
            label.c_str(),
            ImGui::GetColorU32(p == current ? Theme::Text : Theme::TextDim));
        PopText();
        ImGui::SetCursorScreenPos(ImVec2(row.min.x, row.Bottom()));
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
    lastPage = current;
    ImGui::End();
}
