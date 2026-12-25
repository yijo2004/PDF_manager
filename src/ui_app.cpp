#include "ui_app.h"

#include <algorithm>
#include <cstdio>

#include "imgui.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_theme.h"

static const float MIN_SIDEBAR_RATIO = 0.16f;
static const float MAX_SIDEBAR_RATIO = 0.40f;
static const float MIN_INSPECTOR_RATIO = 0.14f;
static const float MAX_INSPECTOR_RATIO = 0.36f;
static const float SPLITTER_HIT = 8.0f;

static bool g_draggingSidebar = false;
static bool g_draggingInspector = false;

// =============================================================================
// Layout
// =============================================================================

Layout ComputeLayout(const AppContext &ctx, const ImGuiViewport *viewport)
{
    Layout l;
    l.origin = viewport->WorkPos;
    l.size = viewport->WorkSize;
    l.toolbarH = ImGui::GetFrameHeight() + 18.0f;

    if (ctx.ui.sidebarVisible)
        l.sidebarW = (std::max)(220.0f, l.size.x * ctx.ui.sidebarWidthRatio);

    int sl = -1, item = -1;
    l.hasInspectorTarget = GetInspectorTarget(ctx, sl, item);
    if (ctx.ui.inspectorVisible && l.hasInspectorTarget)
        l.inspectorW =
            (std::max)(240.0f, l.size.x * ctx.ui.inspectorWidthRatio);

    if (ctx.ui.showPageStrip && ctx.viewer.IsLoaded())
        l.stripW = 130.0f;

    // Never let the side panels swallow the page.
    const float minCanvas = 280.0f;
    float overflow = l.sidebarW + l.stripW + l.inspectorW + minCanvas - l.size.x;
    if (overflow > 0.0f)
    {
        float cut = (std::min)(overflow, l.inspectorW);
        l.inspectorW -= cut;
        overflow -= cut;
        cut = (std::min)(overflow, l.stripW);
        l.stripW -= cut;
        overflow -= cut;
        l.sidebarW = (std::max)(0.0f, l.sidebarW - overflow);
    }
    return l;
}

// =============================================================================
// Menu bar
// =============================================================================

static void RenderMainMenuBar(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (!ImGui::BeginMainMenuBar())
        return;

    if (ImGui::BeginMenu("File"))
    {
        if (ImGui::MenuItem("Open Folder...", SC("O")))
            OpenLibraryFolder(ctx);
        if (ImGui::MenuItem("Refresh Library", nullptr, false,
                            ctx.library.IsLoaded()))
            RefreshLibrary(ctx);
        ImGui::Separator();
        if (ImGui::MenuItem("Save Setlists", SC("S")))
            SaveSetlistsNow(ctx);
        ImGui::Separator();
        if (ImGui::MenuItem("Close PDF", nullptr, false,
                            ctx.viewer.IsLoaded()))
            CloseDocument(ctx);
        ImGui::Separator();
        if (ImGui::MenuItem("Preferences...", SC(",")))
            ui.settingsOpen = true;
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View"))
    {
        ImGui::MenuItem("Library Sidebar", SC("B"), &ui.sidebarVisible);
        ImGui::MenuItem("Song Details", SC("I"), &ui.inspectorVisible);
        const bool hasDoc = ctx.viewer.IsLoaded();
        ImGui::MenuItem("Page Thumbnails", nullptr, &ui.showPageStrip, hasDoc);
        ImGui::Separator();
        if (ImGui::MenuItem("Zoom In", SC("+"), false, hasDoc))
            ctx.viewer.ZoomIn();
        if (ImGui::MenuItem("Zoom Out", SC("-"), false, hasDoc))
            ctx.viewer.ZoomOut();
        if (ImGui::MenuItem("Actual Fit", SC("0"), false, hasDoc))
            ctx.viewer.ResetZoom();
        if (ImGui::MenuItem("Fit Page", nullptr, ui.fitMode == FitMode::Page))
            ui.fitMode = FitMode::Page;
        if (ImGui::MenuItem("Fit Width", nullptr,
                            ui.fitMode == FitMode::Width))
            ui.fitMode = FitMode::Width;
        ImGui::Separator();
        if (ImGui::MenuItem("Performance Mode", "F5", ui.performMode,
                            hasDoc || ui.selectedSetlistIndex >= 0))
        {
            if (ui.performMode)
                ExitPerformMode(ctx);
            else
                EnterPerformMode(ctx);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Setlist"))
    {
        if (ImGui::MenuItem("New Setlist..."))
        {
            ui.sidebarVisible = true;
            ui.sidebarTab = SidebarTab::Setlists;
            ui.setlistEditorOpen = false;
            ui.newSetlistRequested = true;
        }
        if (ImGui::MenuItem("New Folder..."))
        {
            ui.sidebarVisible = true;
            ui.sidebarTab = SidebarTab::Setlists;
            ui.setlistEditorOpen = false;
            ui.newFolderRequested = true;
        }
        const bool hasSel =
            ctx.setlists.GetSetlist(static_cast<size_t>(
                (std::max)(0, ui.selectedSetlistIndex))) != nullptr &&
            ui.selectedSetlistIndex >= 0;
        if (ImGui::MenuItem("Play Selected", nullptr, false, hasSel))
            PlaySetlist(ctx, ui.selectedSetlistIndex, 0);
        if (ImGui::MenuItem("Stop Playback", nullptr, false,
                            ctx.setlists.IsActive()))
            StopSetlist(ctx);
        if (ImGui::MenuItem("Duplicate Selected", nullptr, false, hasSel))
        {
            int idx = ctx.setlists.DuplicateSetlist(
                static_cast<size_t>(ui.selectedSetlistIndex));
            if (idx >= 0)
            {
                ui.selectedSetlistIndex = idx;
                ui.selectedItemIndex = -1;
                MarkSetlistsDirty(ui);
            }
        }
        ImGui::EndMenu();
    }

    // Save state, right-aligned in the menu bar.
    const char *saveText = nullptr;
    ImVec4 saveColor = Theme::TextDim;
    if (ui.saveStatusVisible)
    {
        saveText = ui.saveStatusOk ? "Setlists saved" : "Save failed";
        saveColor = ui.saveStatusOk ? Theme::Live : Theme::Danger;
    }
    else if (ui.setlistsDirty)
    {
        saveText = ui.autoSaveSetlists ? "Saving..." : "Unsaved changes";
    }
    if (saveText)
    {
        const float tw = ImGui::CalcTextSize(saveText).x;
        ImGui::SameLine(ImGui::GetWindowWidth() - tw - 16.0f);
        ImGui::TextColored(saveColor, "%s", saveText);
    }

    ImGui::EndMainMenuBar();
    RenderSettingsPopup(ui);
}

// =============================================================================
// Splitters
// =============================================================================

static bool PopupBlocksInput()
{
    return ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId |
                                           ImGuiPopupFlags_AnyPopupLevel);
}

/** Draw a vertical splitter at x; returns the mouse x while dragging, else -1. */
static float VerticalSplitter(float x, float y, float h, bool &dragging)
{
    ImGuiIO &io = ImGui::GetIO();
    const bool blocked = PopupBlocksInput();
    const bool hovered = !blocked && io.MousePos.x >= x - SPLITTER_HIT * 0.5f &&
                         io.MousePos.x <= x + SPLITTER_HIT * 0.5f &&
                         io.MousePos.y >= y && io.MousePos.y <= y + h;

    if (hovered || dragging)
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        dragging = true;

    ImVec4 color = dragging ? Theme::Accent
                            : hovered ? Theme::AccentHover
                                      : Theme::Border;
    float thickness = (dragging || hovered) ? 2.0f : 1.0f;
    ImGui::GetForegroundDrawList()->AddRectFilled(
        ImVec2(x - thickness * 0.5f, y), ImVec2(x + thickness * 0.5f, y + h),
        ImGui::GetColorU32(color));

    if (dragging)
    {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            return io.MousePos.x;
        dragging = false;
    }
    return -1.0f;
}

static void RenderSplitters(AppContext &ctx, const Layout &l)
{
    AppUiState &ui = ctx.ui;
    if (l.sidebarW > 0.0f || g_draggingSidebar)
    {
        float mx = VerticalSplitter(l.origin.x + l.sidebarW, l.BodyY(),
                                    l.BodyH(), g_draggingSidebar);
        if (mx >= 0.0f)
            ui.sidebarWidthRatio = (std::clamp)((mx - l.origin.x) / l.size.x,
                                                MIN_SIDEBAR_RATIO,
                                                MAX_SIDEBAR_RATIO);
    }
    if (l.inspectorW > 0.0f || g_draggingInspector)
    {
        float mx = VerticalSplitter(l.origin.x + l.size.x - l.inspectorW,
                                    l.BodyY(), l.BodyH(), g_draggingInspector);
        if (mx >= 0.0f)
            ui.inspectorWidthRatio =
                (std::clamp)((l.origin.x + l.size.x - mx) / l.size.x,
                             MIN_INSPECTOR_RATIO, MAX_INSPECTOR_RATIO);
    }
}

// =============================================================================
// Keyboard shortcuts
// =============================================================================

static void HandleGlobalShortcuts(AppContext &ctx)
{
    ImGuiIO &io = ImGui::GetIO();
    AppUiState &ui = ctx.ui;

    // Shortcuts with a command modifier work even while typing in a field.
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
        SaveSetlistsNow(ctx);
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false) && !io.WantTextInput)
    {
        if (ui.performMode)
            ExitPerformMode(ctx);
        else
            EnterPerformMode(ctx);
    }

    if (io.WantTextInput || PopupBlocksInput())
        return;

    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
        OpenLibraryFolder(ctx);
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Comma))
        ui.settingsOpen = true;
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_B))
        ui.sidebarVisible = !ui.sidebarVisible;
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_I))
        ui.inspectorVisible = !ui.inspectorVisible;

    if (ctx.viewer.IsLoaded())
    {
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Equal) ||
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadAdd))
            ctx.viewer.ZoomIn();
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Minus) ||
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadSubtract))
            ctx.viewer.ZoomOut();
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_0))
            ctx.viewer.ResetZoom();

        // Page turning. Pedals usually send PageUp/PageDown or arrows. Never
        // repeat in performance mode so a held pedal can't skip songs.
        const bool repeat = !ui.performMode;
        bool next = ImGui::IsKeyPressed(ImGuiKey_RightArrow, repeat) ||
                    ImGui::IsKeyPressed(ImGuiKey_PageDown, repeat);
        bool prev = ImGui::IsKeyPressed(ImGuiKey_LeftArrow, repeat) ||
                    ImGui::IsKeyPressed(ImGuiKey_PageUp, repeat);
        if (ui.performMode)
        {
            next = next || ImGui::IsKeyPressed(ImGuiKey_DownArrow, false) ||
                   ImGui::IsKeyPressed(ImGuiKey_Space, false);
            prev = prev || ImGui::IsKeyPressed(ImGuiKey_UpArrow, false);
        }
        if (next && CanGoNext(ctx))
            GoNext(ctx);
        else if (prev && CanGoPrevious(ctx))
            GoPrevious(ctx);

        if (ImGui::IsKeyPressed(ImGuiKey_Home, false))
            ctx.viewer.GoToPage(0);
        if (ImGui::IsKeyPressed(ImGuiKey_End, false))
            ctx.viewer.GoToPage(ctx.viewer.GetPageCount() - 1);
    }

    if (ui.performMode)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            ExitPerformMode(ctx);
        if (ImGui::IsKeyPressed(ImGuiKey_N, false))
            ui.perfShowNotes = !ui.perfShowNotes;
        if (ImGui::IsKeyPressed(ImGuiKey_U, false))
            ui.perfShowNextUp = !ui.perfShowNextUp;
    }
}

// =============================================================================
// Frame
// =============================================================================

static void RenderNotice(const AppUiState &ui, const ImGuiViewport *viewport)
{
    if (ImGui::GetTime() >= ui.noticeUntil)
        return;
    const ImVec2 ts = ImGui::CalcTextSize(ui.notice.c_str());
    const ImVec2 min(viewport->Pos.x + (viewport->Size.x - ts.x) * 0.5f - 16.0f,
                     viewport->Pos.y + viewport->Size.y * 0.12f);
    const ImVec2 max(min.x + ts.x + 32.0f, min.y + ts.y + 18.0f);
    ImDrawList *fg = ImGui::GetForegroundDrawList();
    fg->AddRectFilled(min, max, IM_COL32(20, 22, 28, 235), 8.0f);
    fg->AddRect(min, max, ImGui::GetColorU32(Theme::Danger), 8.0f);
    fg->AddText(ImVec2(min.x + 16.0f, min.y + 9.0f),
                ImGui::GetColorU32(Theme::Text), ui.notice.c_str());
}

static void RenderUnsavedPopup(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (ui.unsavedPromptOpen)
    {
        ImGui::OpenPopup("Unsaved Changes");
        ui.unsavedPromptOpen = false;
    }
    if (ImGui::BeginPopupModal("Unsaved Changes", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Save changes to your setlists before closing?");
        if (ui.saveStatusVisible && !ui.saveStatusOk)
            ImGui::TextColored(Theme::Danger, "The setlists could not be saved.");
        ImGui::Spacing();
        if (PrimaryButton("Save", ImVec2(110.0f, 0.0f)) && SaveSetlistsNow(ctx))
        {
            ui.exitRequested = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (DangerButton("Don't Save", ImVec2(130.0f, 0.0f)))
        {
            ui.discardOnExit = true;
            ui.exitRequested = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (SecondaryButton("Cancel", ImVec2(110.0f, 0.0f)))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

static void RenderLoadFailedPopup(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (ui.loadFailedPromptOpen)
    {
        ImGui::OpenPopup("Setlists Not Loaded");
        ui.loadFailedPromptOpen = false;
    }
    if (ImGui::BeginPopupModal("Setlists Not Loaded", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted(
            "Your saved setlists could not be read. The file may be damaged,\n"
            "or it may come from a newer version of PDF Manager.\n\n"
            "The file has not been changed. If you save new setlists, the old\n"
            "file is kept, with .unreadable added to its name if needed:");
        ImGui::TextDisabled("%s", ctx.setlists.GetUnreadableSaveFile().c_str());
        ImGui::Spacing();
        if (PrimaryButton("OK", ImVec2(120.0f, 0.0f)))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void RenderApp(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    ImGuiIO &io = ImGui::GetIO();
    const ImGuiViewport *viewport = ImGui::GetMainViewport();

    SyncSelectionToPlayback(ctx);

    if (ui.saveStatusVisible)
    {
        ui.saveStatusTimer -= io.DeltaTime;
        if (ui.saveStatusTimer <= 0.0f)
            ui.saveStatusVisible = false;
    }

    if (ui.performMode && !ctx.viewer.IsLoaded())
        ExitPerformMode(ctx);

    if (ui.performMode)
    {
        if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f ||
            ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            ui.perfLastActivity = ImGui::GetTime();
        RenderPerformanceMode(ctx, viewport);
    }
    else
    {
        RenderMainMenuBar(ctx);

        const Layout layout = ComputeLayout(ctx, viewport);
        RenderToolbar(ctx, layout);
        RenderSidebar(ctx, layout);
        RenderPageStrip(ctx, layout);
        RenderCanvas(ctx, layout);
        RenderInspector(ctx, layout);
        RenderSplitters(ctx, layout);
        RenderLoadFailedPopup(ctx);
        RenderUnsavedPopup(ctx);
    }
    RenderNotice(ui, viewport);

    HandleGlobalShortcuts(ctx);
    TickAutosave(ctx);
}
