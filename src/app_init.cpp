#include "app_init.h"

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include <GLFW/glfw3.h>
#include <fpdfview.h>

#include <cstdio>
#include <filesystem>
#include <string>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "path_utils.h"
#include "ui_theme.h"
#ifdef __APPLE__
#include "macos_window.h"
#endif

static void GlfwErrorCallback(int error, const char *description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static std::string RuntimeAssetPath(const char *filename)
{
#ifdef __APPLE__
    uint32_t pathSize = 0;
    _NSGetExecutablePath(nullptr, &pathSize);
    std::string executablePath(pathSize, '\0');
    if (_NSGetExecutablePath(executablePath.data(), &pathSize) == 0)
    {
        executablePath.resize(pathSize > 0 ? pathSize - 1 : 0);
        const std::filesystem::path resources =
            std::filesystem::path(executablePath).parent_path().parent_path() /
            "Resources";
        return (resources / filename).string();
    }
#endif
    return ExecutableSiblingPath(filename);
}

/**
 * Load one weight of the UI font. font.ttf is merged behind it because Plex has
 * no hanja or kana. Falls back to font.ttf alone, then to ImGui's own font.
 */
static ImFont *LoadUiFont(const char *filename)
{
    ImGuiIO &io = ImGui::GetIO();
    ImFontConfig config;
    config.Flags |= ImFontFlags_NoLoadError;
    ImFont *font = io.Fonts->AddFontFromFileTTF(
        RuntimeAssetPath(filename).c_str(), 0.0f, &config);
    if (!font)
        printf("Failed to load %s.\n", filename);

    config.MergeMode = font != nullptr;
    ImFont *fallback = io.Fonts->AddFontFromFileTTF(
        RuntimeAssetPath("font.ttf").c_str(), 0.0f, &config);
    if (font)
        return font;
    return fallback ? fallback : io.Fonts->AddFontDefault();
}

static void LoadAppFonts()
{
    ImFont *regular = LoadUiFont("IBMPlexSansKR-Regular.ttf");
    ImFont *semibold = LoadUiFont("IBMPlexSansKR-SemiBold.ttf");
    ImGui::GetIO().FontDefault = regular;
    SetAppFonts(regular, semibold);
}

GLFWwindow *InitWindow(int width, int height, const char *title)
{
    glfwSetErrorCallback(GlfwErrorCallback);
    if (!glfwInit())
        return nullptr;

#ifdef __APPLE__
    // macOS exposes modern OpenGL only through a forward-compatible core
    // profile. OpenGL 3.0/3.1 contexts are not available on macOS.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

    GLFWwindow *window =
        glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (window)
    {
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1); // VSync
#ifdef __APPLE__
        ConfigureMacOSWindow(window);
#endif
    }
    return window;
}

void InitPDFium()
{
    FPDF_LIBRARY_CONFIG config;
    config.version = 2;
    config.m_pUserFontPaths = nullptr;
    config.m_pIsolate = nullptr;
    config.m_v8EmbedderSlot = 0;
    FPDF_InitLibraryWithConfig(&config);
}

void InitImGui(GLFWwindow *window, const char *glslVersion)
{
#ifdef __APPLE__
    // Match the OpenGL 3.2 core profile requested by InitWindow().
    glslVersion = "#version 150";
#endif

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr; // layout is fixed; no imgui.ini needed
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#ifndef __APPLE__
    // Detached ImGui platform windows can deadlock GLFW/Cocoa while the main
    // window is entering or leaving native macOS fullscreen. Docking inside
    // the main window remains available on macOS.
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
#endif

    LoadAppFonts();
    ApplyCustomTheme();

    // Adjust style for multi-viewport
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        ImGuiStyle &style = ImGui::GetStyle();
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);
}

int ChooseAutoAppFontSizePx(GLFWwindow *window)
{
    int displayW = 0;
    int displayH = 0;
    if (window)
        glfwGetFramebufferSize(window, &displayW, &displayH);

    if (displayH <= 0)
    {
        GLFWmonitor *monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode *mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (mode)
            displayH = mode->height;
    }

    if (displayH < 900)
        return 22;
    if (displayH < 1440)
        return 24;
    if (displayH < 2160)
        return 26;
    return 30;
}

void ApplyAppFontSize(GLFWwindow *window, bool manualMode, int fontSizePx)
{
    ImGui::GetStyle().FontSizeBase = static_cast<float>(
        manualMode ? fontSizePx : ChooseAutoAppFontSizePx(window));
}

void Shutdown(GLFWwindow *window)
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    FPDF_DestroyLibrary();
    glfwDestroyWindow(window);
    glfwTerminate();
}
