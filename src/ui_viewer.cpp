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
    else if (ctx.ui.panelView == PanelView::Home)
    {
        title = ctx.setlists.GetSetlistCount() > 0 ? "Choose a setlist"
                                                   : "Make your first setlist";
        hint = "Or open All songs to look through " +
               ctx.library.GetFolderName() + ".";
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
        const std::string text = "Page " +
                                 std::to_string(viewer.GetCurrentPage() + 1) +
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

/** Page and zoom controls in the bottom right corner. */
void DrawPageControl(AppContext &ctx, float right, float centerY)
{
    PdfViewer &viewer = ctx.viewer;
    PushText(TextStyle::Secondary);
    const float h = ImGui::GetFrameHeight();
    const float gap = Ui(4.0f);

    std::string zoom =
        ctx.ui.fitMode == FitMode::Page ? "Fit page" : "Fit width";
    if (std::fabs(viewer.GetZoom() - 1.0f) > 0.005f)
        zoom = std::to_string(static_cast<int>(
                   std::lround(viewer.GetZoom() * 100.0f))) +
               "%";
    const float zoomW = ImGui::CalcTextSize(zoom.c_str()).x + 12.0f;
    const float pageW = ImGui::CalcTextSize("Page 000 of 000").x;

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, 0));
    ImGui::SetCursorScreenPos(
        ImVec2(right - zoomW + 6.0f - Ui(14.0f) - h * 2.0f - pageW - gap * 3.0f,
               centerY - h * 0.5f));
    ImGui::BeginDisabled(!CanGoPrevious(ctx));
    if (IconButton("##prev", Icon::Prev, "Previous page", false, h))
        GoPrevious(ctx);
    ImGui::EndDisabled();
    ImGui::SameLine();
    DrawPageNumber(viewer, pageW);
    ImGui::BeginDisabled(!CanGoNext(ctx));
    if (IconButton("##next", Icon::Next, "Next page", false, h))
        GoNext(ctx);
    ImGui::EndDisabled();
    ImGui::SameLine(0.0f, Ui(14.0f));
    if (TextButton((zoom + "###zoom").c_str()))
        ImGui::OpenPopup("##zoomMenu");
    const ImVec2 corner(ImGui::GetItemRectMax().x,
                        ImGui::GetItemRectMin().y - 4.0f);
    ImGui::PopStyleVar();
    PopText();

    ImGui::SetNextWindowPos(corner, ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    if (ImGui::BeginPopup("##zoomMenu"))
    {
        DrawZoomMenu(ctx);
        ImGui::EndPopup();
    }
}
} // namespace

void RenderCanvas(AppContext &ctx, const Layout &l)
{
    AppUiState &ui = ctx.ui;
    const float w = l.CanvasW();
    const float h = l.size.y;
    if (w < 40.0f || h < 40.0f)
        return;

    const ImVec2 pos(l.CanvasX(), l.origin.y);
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::Canvas);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##Canvas", nullptr, kPaneFlags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    if (ctx.viewer.IsLoaded())
    {
        const float controlH = Ui(52.0f);
        if (ctx.viewer.GetTexture())
            DrawPageSurface(ctx.viewer, ui.fitMode, ImVec2(w, h - controlH),
                            Ui(20.0f));
        else
            DrawCenteredText(ImGui::GetWindowDrawList(),
                             ImVec2(pos.x + w * 0.5f, pos.y + h * 0.5f),
                             "This page can't be displayed.",
                             ImGui::GetColorU32(Theme::TextDim));
        DrawPageControl(ctx, pos.x + w - PanelPadding(),
                        pos.y + h - controlH * 0.5f);
    }
    else
    {
        DrawEmptyCanvas(ctx, pos, ImVec2(w, h));
    }

    if (!ui.panelVisible)
    {
        // Drawn in its own layer so that a zoomed page can't cover it.
        ImGui::SetCursorPos(ImVec2(Ui(12.0f), Ui(12.0f)));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, Theme::Canvas);
        const float size = Ui(34.0f);
        ImGui::BeginChild("##panelButton", ImVec2(size, size));
        if (IconButton("##showPanel", Icon::Panel, "Show setlists (" SC("B") ")",
                       false, size))
            ui.panelVisible = true;
        ImGui::EndChild();
        ImGui::PopStyleColor();

        // A failed save must stay visible even without the panel.
        ImGui::SetCursorPos(
            ImVec2(Ui(12.0f), h - Ui(26.0f) - ImGui::GetFrameHeight() * 0.5f));
        DrawSaveStatus(ctx, (std::min)(w * 0.45f, Ui(330.0f)));
    }
    ImGui::End();
}

void RenderPageStrip(AppContext &ctx, const Layout &l)
{
    PdfViewer &viewer = ctx.viewer;
    if (l.stripW <= 0.0f || !viewer.IsLoaded() || l.size.y < 80.0f)
        return;

    ImGui::SetNextWindowPos(ImVec2(l.StripX(), l.origin.y));
    ImGui::SetNextWindowSize(ImVec2(l.stripW, l.size.y));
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
