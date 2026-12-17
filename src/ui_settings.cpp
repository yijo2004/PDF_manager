#include "ui_state.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "imgui.h"
#include "ui_app.h"
#include "ui_theme.h"

static const float MIN_SIDEBAR_RATIO = 0.16f;
static const float MAX_SIDEBAR_RATIO = 0.40f;
static const float MIN_INSPECTOR_RATIO = 0.14f;
static const float MAX_INSPECTOR_RATIO = 0.36f;
static const int FONT_SIZE_OPTIONS[] = {18, 20, 22, 24, 26, 30};

static std::string RuntimeSiblingPath(const char *filename)
{
#ifdef _WIN32
    std::string exePath(MAX_PATH, '\0');
    DWORD length = 0;

    while (true)
    {
        length = GetModuleFileNameA(nullptr, exePath.data(),
                                    static_cast<DWORD>(exePath.size()));
        if (length == 0)
            return filename;

        if (length < exePath.size())
            break;

        exePath.resize(exePath.size() * 2);
    }

    exePath.resize(length);
    return (std::filesystem::path(exePath).parent_path() / filename).string();
#else
    return filename;
#endif
}

static std::string UiSettingsPath()
{
#ifdef __APPLE__
    if (const char *home = std::getenv("HOME"))
    {
        try
        {
            const std::filesystem::path dataDirectory =
                std::filesystem::path(home) / "Library" /
                "Application Support" / "PDF Manager";
            std::filesystem::create_directories(dataDirectory);
            return (dataDirectory / "ui_settings.dat").string();
        }
        catch (const std::filesystem::filesystem_error &)
        {
        }
    }
#endif
    return RuntimeSiblingPath("ui_settings.dat");
}

static bool IsFontSizeOption(int sizePx)
{
    for (int option : FONT_SIZE_OPTIONS)
    {
        if (option == sizePx)
            return true;
    }
    return false;
}

static int ParseFontSize(const std::string &value, int fallback)
{
    try
    {
        int parsed = std::stoi(value);
        return IsFontSizeOption(parsed) ? parsed : fallback;
    }
    catch (...)
    {
        return fallback;
    }
}

static bool FontSettingChanged(const AppUiState &uiState)
{
    return uiState.fontMode != uiState.activeFontMode ||
           uiState.fontSizePx != uiState.activeFontSizePx;
}

static void RenderFontRestartPopup(AppUiState &uiState)
{
    if (uiState.fontRestartPromptOpen)
    {
        ImGui::OpenPopup("Restart Required");
        uiState.fontRestartPromptOpen = false;
    }

    if (ImGui::BeginPopupModal("Restart Required", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted(
            "Font size changes will apply after restarting the app.");
        ImGui::Spacing();
        if (PrimaryButton("Close App", ImVec2(120.0f, 0.0f)))
        {
            uiState.exitRequested = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (SecondaryButton("Later", ImVec2(100.0f, 0.0f)))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }
}

void RenderSettingsPopup(AppUiState &uiState)
{
    if (uiState.settingsOpen)
    {
        ImGui::OpenPopup("Settings");
        uiState.settingsOpen = false;
    }

    if (ImGui::BeginPopupModal("Settings", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Checkbox("Show library sidebar", &uiState.sidebarVisible);
        ImGui::Checkbox("Show song details panel", &uiState.inspectorVisible);
        ImGui::Checkbox("Show notes in performance mode",
                        &uiState.perfShowNotes);
        ImGui::Checkbox("Show next-up in performance mode",
                        &uiState.perfShowNextUp);
        ImGui::Checkbox("Auto-save setlists on exit",
                        &uiState.autoSaveSetlists);
        ImGui::Checkbox("Restore last library and setlist",
                        &uiState.restoreLastSession);

        ImGui::Separator();
        std::string autoFontLabel =
            "Auto (" + std::to_string(uiState.autoFontSizePx) + " px)";
        std::string fontPreview =
            uiState.fontMode == AppFontMode::Auto
                ? autoFontLabel
                : std::to_string(uiState.fontSizePx) + " px";
        if (ImGui::BeginCombo("Font size", fontPreview.c_str()))
        {
            bool autoSelected = uiState.fontMode == AppFontMode::Auto;
            if (ImGui::Selectable(autoFontLabel.c_str(), autoSelected))
                uiState.fontMode = AppFontMode::Auto;
            if (autoSelected)
                ImGui::SetItemDefaultFocus();

            for (int sizePx : FONT_SIZE_OPTIONS)
            {
                std::string label = std::to_string(sizePx) + " px";
                bool selected = uiState.fontMode == AppFontMode::Manual &&
                                uiState.fontSizePx == sizePx;
                if (ImGui::Selectable(label.c_str(), selected))
                {
                    uiState.fontMode = AppFontMode::Manual;
                    uiState.fontSizePx = sizePx;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }

            ImGui::EndCombo();
        }

        ImGui::Separator();
        if (PrimaryButton("Save Settings", ImVec2(150.0f, 0.0f)))
        {
            bool fontChanged = FontSettingChanged(uiState);
            SaveUiSettings(uiState);
            ImGui::CloseCurrentPopup();
            if (fontChanged)
                uiState.fontRestartPromptOpen = true;
        }
        ImGui::SameLine();
        if (SecondaryButton("Close", ImVec2(100.0f, 0.0f)))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

    RenderFontRestartPopup(uiState);
}

// =============================================================================
// Settings persistence
// =============================================================================

bool LoadUiSettings(AppUiState &uiState)
{
    const std::string settingsPath = UiSettingsPath();
    std::ifstream in(std::filesystem::path(settingsPath), std::ios::in);
#ifdef __APPLE__
    // Older macOS builds stored settings relative to their working directory.
    // Read that location as a migration fallback, but save to Application
    // Support from now on.
    if (!in.is_open())
    {
        const std::string legacyPath = RuntimeSiblingPath("ui_settings.dat");
        if (legacyPath != settingsPath)
        {
            in.clear();
            in.open(std::filesystem::path(legacyPath), std::ios::in);
        }
    }
#endif
    if (!in.is_open())
        return false;

    std::string line;
    if (!std::getline(in, line) || line != "PDF_MANAGER_UI_V1")
        return false;

    auto parseRatio = [](const std::string &value, float fallback,
                         float minValue, float maxValue) {
        try
        {
            return (std::clamp)(std::stof(value), minValue, maxValue);
        }
        catch (...)
        {
            return fallback;
        }
    };

    while (std::getline(in, line))
    {
        size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;

        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);

        if (key == "sidebarVisible")
            uiState.sidebarVisible = value == "1";
        else if (key == "notesVisible" || key == "inspectorVisible")
            uiState.inspectorVisible = value == "1";
        else if (key == "pageStrip")
            uiState.showPageStrip = value == "1";
        else if (key == "perfShowNotes")
            uiState.perfShowNotes = value == "1";
        else if (key == "perfShowNextUp")
            uiState.perfShowNextUp = value == "1";
        else if (key == "fitMode")
            uiState.fitMode =
                value == "width" ? FitMode::Width : FitMode::Page;
        else if (key == "compactDensity")
            continue;
        else if (key == "autoSaveSetlists")
            uiState.autoSaveSetlists = value == "1";
        else if (key == "restoreLastSession")
            uiState.restoreLastSession = value == "1";
        else if (key == "fontMode")
            uiState.fontMode = value == "manual" || value == "Manual" ||
                                       value == "1"
                                   ? AppFontMode::Manual
                                   : AppFontMode::Auto;
        else if (key == "fontSizePx")
            uiState.fontSizePx = ParseFontSize(value, uiState.fontSizePx);
        else if (key == "sidebarWidthRatio")
            uiState.sidebarWidthRatio =
                parseRatio(value, uiState.sidebarWidthRatio,
                           MIN_SIDEBAR_RATIO, MAX_SIDEBAR_RATIO);
        else if (key == "notesWidthRatio" || key == "inspectorWidthRatio")
            uiState.inspectorWidthRatio =
                parseRatio(value, uiState.inspectorWidthRatio,
                           MIN_INSPECTOR_RATIO, MAX_INSPECTOR_RATIO);
        else if (key == "lastLibraryPath")
            uiState.lastLibraryPath = value;
        else if (key == "lastSetlistIndex")
        {
            try
            {
                uiState.lastSetlistIndex = std::stoi(value);
            }
            catch (...)
            {
                uiState.lastSetlistIndex = -1;
            }
        }
        else if (key == "lastSetlistName")
            uiState.lastSetlistName = value;
    }

    return true;
}

bool SaveUiSettings(const AppUiState &uiState)
{
    std::ofstream out(std::filesystem::path(UiSettingsPath()),
                      std::ios::out | std::ios::trunc);
    if (!out.is_open())
        return false;

    out << "PDF_MANAGER_UI_V1\n";
    out << "sidebarVisible=" << (uiState.sidebarVisible ? 1 : 0) << "\n";
    out << "inspectorVisible=" << (uiState.inspectorVisible ? 1 : 0) << "\n";
    out << "pageStrip=" << (uiState.showPageStrip ? 1 : 0) << "\n";
    out << "perfShowNotes=" << (uiState.perfShowNotes ? 1 : 0) << "\n";
    out << "perfShowNextUp=" << (uiState.perfShowNextUp ? 1 : 0) << "\n";
    out << "fitMode=" << (uiState.fitMode == FitMode::Width ? "width" : "page")
        << "\n";
    out << "autoSaveSetlists=" << (uiState.autoSaveSetlists ? 1 : 0)
        << "\n";
    out << "restoreLastSession=" << (uiState.restoreLastSession ? 1 : 0)
        << "\n";
    out << "fontMode="
        << (uiState.fontMode == AppFontMode::Manual ? "manual" : "auto")
        << "\n";
    out << "fontSizePx=" << uiState.fontSizePx << "\n";
    out << "sidebarWidthRatio=" << uiState.sidebarWidthRatio << "\n";
    out << "inspectorWidthRatio=" << uiState.inspectorWidthRatio << "\n";
    out << "lastLibraryPath=" << uiState.lastLibraryPath << "\n";
    out << "lastSetlistIndex=" << uiState.lastSetlistIndex << "\n";
    out << "lastSetlistName=" << uiState.lastSetlistName << "\n";
    out.flush();
    const bool writeSucceeded = out.good();
    out.close();
    return writeSucceeded && !out.fail();
}

