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

#include <cstdio>
#include <string>

#include "app_init.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_state.h"

static int FindRestoredSetlistIndex(const SetlistManager &setlistManager,
                                    const AppUiState &uiState)
{
    const auto &setlists = setlistManager.GetSetlists();

    if (!uiState.lastSetlistName.empty())
    {
        for (size_t i = 0; i < setlists.size(); i++)
        {
            if (setlists[i].GetName() == uiState.lastSetlistName)
                return static_cast<int>(i);
        }
    }

    if (uiState.lastSetlistIndex >= 0 &&
        uiState.lastSetlistIndex < static_cast<int>(setlists.size()))
    {
        return uiState.lastSetlistIndex;
    }

    return -1;
}

static void CaptureSessionState(AppUiState &uiState,
                                const PdfLibrary &library,
                                const SetlistManager &setlistManager)
{
    const int selectedSetlistIndex = uiState.selectedSetlistIndex;
    uiState.lastLibraryPath =
        library.IsLoaded() ? library.GetFolderPath() : "";

    int setlistIndex = setlistManager.IsActive()
                           ? setlistManager.GetActiveSetlistIndex()
                           : selectedSetlistIndex;
    uiState.lastSetlistIndex = setlistIndex;
    uiState.lastSetlistName.clear();

    if (setlistIndex >= 0 &&
        setlistIndex < static_cast<int>(setlistManager.GetSetlistCount()))
    {
        const Setlist *setlist =
            setlistManager.GetSetlist(static_cast<size_t>(setlistIndex));
        if (setlist)
            uiState.lastSetlistName = setlist->GetName();
    }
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
    AppContext ctx{library, viewer, setlistManager, uiState};
    LoadUiSettings(uiState);
    uiState.activeFontMode = uiState.fontMode;
    uiState.activeFontSizePx = uiState.fontSizePx;

    if (uiState.restoreLastSession && !uiState.lastLibraryPath.empty())
    {
        if (library.LoadFolder(uiState.lastLibraryPath))
            printf("[App] Restored library %s\n",
                   uiState.lastLibraryPath.c_str());
    }

    // Auto-load saved setlists
    {
        std::string savePath = SetlistManager::GetDefaultSavePath();
        if (setlistManager.LoadFromFile(savePath,
                                        SetlistManager::GetOldSavePath()))
        {
            printf("[App] Loaded setlists\n");
            if (uiState.restoreLastSession)
            {
                uiState.selectedSetlistIndex =
                    FindRestoredSetlistIndex(setlistManager, uiState);
                if (uiState.selectedSetlistIndex >= 0)
                {
                    uiState.sidebarVisible = true;
                    uiState.sidebarTab = SidebarTab::Setlists;
                    uiState.setlistEditorOpen = true;
                    // Load the first song so the page is ready, but don't
                    // start performing automatically.
                    setlistManager.ActivateSetlist(
                        static_cast<size_t>(uiState.selectedSetlistIndex),
                        viewer);
                }
            }
            else if (setlistManager.GetSetlistCount() > 0)
            {
                uiState.selectedSetlistIndex = 0;
            }
        }
        uiState.loadFailedPromptOpen = setlistManager.HasUnreadableSaveFile();
    }

    while (true)
    {
        glfwPollEvents();
        if (glfwWindowShouldClose(window) || uiState.exitRequested)
        {
            if (ConfirmExit(ctx))
                break;
            glfwSetWindowShouldClose(window, GLFW_FALSE);
        }

        // Update viewer (renders page if needed)
        viewer.Update();
        uiState.autoFontSizePx = ChooseAutoAppFontSizePx(window);
        CaptureSessionState(uiState, library, setlistManager);

        // Begin ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ApplyAppFont(window, uiState.activeFontMode == AppFontMode::Manual,
                     uiState.activeFontSizePx);
        ImGui::NewFrame();

        ImGuiIO &io = ImGui::GetIO();
        RenderApp(ctx);

        // Render frame
        ImGui::Render();
        int displayW, displayH;
        glfwGetFramebufferSize(window, &displayW, &displayH);
        glViewport(0, 0, displayW, displayH);
        glClearColor(0.07f, 0.08f, 0.11f, 1.00f);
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
    }

    // ConfirmExit() has dealt with unsaved changes. This also moves setlists
    // loaded from an older location, but never touches a file we couldn't read
    // or saves changes the user chose to discard.
    if (uiState.autoSaveSetlists && !uiState.setlistsDirty &&
        !setlistManager.HasUnreadableSaveFile())
    {
        std::string savePath = SetlistManager::GetDefaultSavePath();
        if (setlistManager.SaveToFile(savePath))
            printf("[App] Saved setlists to %s\n", savePath.c_str());
    }
    CaptureSessionState(uiState, library, setlistManager);
    SaveUiSettings(uiState);

    // Cleanup
    viewer.Close();
    Shutdown(window);

    return 0;
}
