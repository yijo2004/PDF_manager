/**
 * PDF Viewer Application
 *
 * A simple PDF viewer built with ImGui, GLFW, OpenGL, and PDFium.
 */

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "app_init.h"
#include "frame_pacer.h"
#include "fullscreen.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "setlist_history.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_state.h"

static void CaptureSessionState(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    // Keep the last folder if it isn't there now, e.g. on an unplugged drive.
    if (ctx.library.IsLoaded())
        ui.lastLibraryPath = ctx.library.GetFolderPath();

    int index = ctx.setlists.GetActiveSetlistIndex();
    ui.lastItemIndex = (std::max)(0, ctx.setlists.GetActiveItemIndex());
    const Setlist *setlist =
        index >= 0 ? ctx.setlists.GetSetlist(static_cast<size_t>(index)) : nullptr;
    if (!setlist && ui.panelView == PanelView::Setlist)
        setlist = OpenedSetlist(ctx, &index);
    ui.lastSetlistIndex = setlist ? index : -1;
    ui.lastSetlistName = setlist ? setlist->GetName() : "";
}

/** True if the coming frames could look different from the last one. */
static bool SomethingHappened(GLFWwindow *window, const PdfViewer &viewer)
{
    static int lastWidth = 0;
    static int lastHeight = 0;
    static unsigned int lastRenderCount = 0;
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    bool happened = width != lastWidth || height != lastHeight ||
                    viewer.GetRenderCount() != lastRenderCount ||
                    !ImGui::GetCurrentContext()->InputEventsQueue.empty();
    lastWidth = width;
    lastHeight = height;
    lastRenderCount = viewer.GetRenderCount();

    // Holding a key or button repeats without sending anything new.
    for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; key++)
        happened = happened || ImGui::IsKeyDown(static_cast<ImGuiKey>(key));
    return happened;
}

int main(int, char **)
{
    // Initialize systems
    GLFWwindow *window = InitWindow(1280, 720, "PDF Manager");
    if (!window)
        return 1;

    InitPDFium();
    InitImGui(window, "#version 130");

    // Create application state
    PdfLibrary library;
    PdfViewer viewer;
    SetlistManager setlistManager;
    AppUiState uiState;
    SetlistHistory history(setlistManager);
    AppContext ctx{library, viewer, setlistManager, history, uiState};
    LoadUiSettings(uiState);

    if (uiState.restoreLastSession && !uiState.lastLibraryPath.empty())
    {
        if (library.LoadFolder(uiState.lastLibraryPath))
        {
            printf("[App] Restored library %s\n",
                   uiState.lastLibraryPath.c_str());
            NoticeUnreadableFiles(ctx);
        }
    }

    // Auto-load saved setlists
    {
        std::string savePath = SetlistManager::GetDefaultSavePath();
        if (setlistManager.LoadFromFile(savePath,
                                        SetlistManager::GetOldSavePath()))
        {
            printf("[App] Loaded setlists\n");
            history.Reset();
            if (uiState.restoreLastSession)
                RestoreSession(ctx);
        }
        uiState.loadFailedPromptOpen = setlistManager.HasUnreadableSaveFile();
    }

    bool wasFocused = true;
    FramePacer pacer;
    while (true)
    {
        const double wait =
            pacer.WaitTime(glfwGetTime(),
                           glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0);
        if (wait > 0.0)
            glfwWaitEventsTimeout(wait); // returns early on input
        else
            glfwPollEvents();
        if (SomethingHappened(window, viewer))
            pacer.NoteActivity(glfwGetTime());
        // Charts may have been moved while another app was in front.
        const bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) != 0;
        if (focused && !wasFocused)
            uiState.missingFilesStale = true;
        wasFocused = focused;

        if (glfwWindowShouldClose(window) || uiState.exitRequested)
        {
            if (ConfirmExit(ctx))
                break;
            glfwSetWindowShouldClose(window, GLFW_FALSE);
        }

        // Update viewer (renders page if needed)
        viewer.Update();
        uiState.autoFontSizePx = ChooseAutoAppFontSizePx(window);
        CaptureSessionState(ctx);

        // Begin ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::GetStyle().FontSizeBase =
            static_cast<float>(uiState.fontMode == AppFontMode::Manual
                                   ? uiState.fontSizePx
                                   : uiState.autoFontSizePx);
        ImGui::NewFrame();

        ImGuiIO &io = ImGui::GetIO();
        RenderApp(ctx);

        // Render frame
        ImGui::Render();
        int displayW, displayH;
        glfwGetFramebufferSize(window, &displayW, &displayH);
        glViewport(0, 0, displayW, displayH);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Handle multi-viewport
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
        {
            GLFWwindow *backupContext = glfwGetCurrentContext();
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
            glfwMakeContextCurrent(backupContext);
        }

        glfwSwapBuffers(window);
        SetPerformFullscreen(window,
                             uiState.performMode && uiState.perfFullscreen);
    }

    // ConfirmExit() has dealt with unsaved changes. This only moves setlists
    // loaded from an older location. It never saves over an existing file, which
    // another window may have changed, or saves changes the user discarded.
    if (uiState.autoSaveSetlists && !uiState.setlistsDirty &&
        !setlistManager.HasUnreadableSaveFile())
    {
        if (!setlistManager.SaveIfMissing(SetlistManager::GetDefaultSavePath()))
            printf("[App] Failed to save setlists\n");
    }
    CaptureSessionState(ctx);
    SaveUiSettings(uiState);

    // Cleanup
    viewer.Close();
    viewer.FreeRetiredTextures();
    Shutdown(window);

    return 0;
}
