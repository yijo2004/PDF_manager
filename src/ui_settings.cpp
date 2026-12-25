#include "ui_state.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "imgui.h"
#include "path_utils.h"
#include "ui_app.h"
#include "ui_theme.h"

static const int FONT_SIZE_OPTIONS[] = {18, 20, 22, 24, 26, 30};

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
            return PathToUtf8(dataDirectory / "ui_settings.dat");
        }
        catch (const std::filesystem::filesystem_error &)
        {
        }
    }
#endif
    return ExecutableSiblingPath("ui_settings.dat");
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

static bool RenderFontSizeCombo(AppUiState &uiState)
{
    const std::string autoLabel =
        "Auto (" + std::to_string(uiState.autoFontSizePx) + ")";
    const bool isAuto = uiState.fontMode == AppFontMode::Auto;
    const std::string preview =
        isAuto ? autoLabel : std::to_string(uiState.fontSizePx);
    bool changed = false;

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Font size");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(Ui(160.0f));
    if (!ImGui::BeginCombo("##fontSize", preview.c_str()))
        return false;
    if (ImGui::Selectable(autoLabel.c_str(), isAuto))
    {
        uiState.fontMode = AppFontMode::Auto;
        changed = true;
    }
    for (int size : FONT_SIZE_OPTIONS)
    {
        if (ImGui::Selectable(std::to_string(size).c_str(),
                              !isAuto && uiState.fontSizePx == size))
        {
            uiState.fontMode = AppFontMode::Manual;
            uiState.fontSizePx = size;
            changed = true;
        }
    }
    ImGui::EndCombo();
    return changed;
}

void RenderSettingsPopup(AppUiState &uiState)
{
    if (uiState.settingsOpen)
    {
        ImGui::OpenPopup("Preferences");
        uiState.settingsOpen = false;
    }

    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Ui(24), Ui(20)));
    const bool open = ImGui::BeginPopupModal(
        "Preferences", nullptr,
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);
    ImGui::PopStyleVar();
    if (!open)
        return;

    PushText(TextStyle::PanelTitle);
    ImGui::TextUnformatted("Preferences");
    PopText();
    ImGui::Spacing();

    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::Outline);
    bool changed = RenderFontSizeCombo(uiState);
    changed |= ImGui::Checkbox("Show two pages when they fit in Perform",
                               &uiState.perfTwoPages);
    changed |= ImGui::Checkbox("Show the next song in Perform",
                               &uiState.perfShowNextUp);
    changed |= ImGui::Checkbox("Reopen the last setlist",
                               &uiState.restoreLastSession);
    changed |= ImGui::Checkbox("Save setlists automatically",
                               &uiState.autoSaveSetlists);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    if (changed)
        SaveUiSettings(uiState);

    ImGui::Spacing();
    ImGui::Spacing();
    if (PrimaryButton("Done", ImVec2(Ui(110.0f), 0.0f)) ||
        ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// =============================================================================
// Settings persistence
// =============================================================================

bool LoadUiSettings(AppUiState &uiState)
{
    const std::string settingsPath = UiSettingsPath();
    std::ifstream in(PathFromUtf8(settingsPath), std::ios::in);
#ifdef __APPLE__
    // Older macOS builds stored settings relative to their working directory.
    // Read that location as a migration fallback, but save to Application
    // Support from now on.
    if (!in.is_open())
    {
        const std::string legacyPath = ExecutableSiblingPath("ui_settings.dat");
        if (legacyPath != settingsPath)
        {
            in.clear();
            in.open(PathFromUtf8(legacyPath), std::ios::in);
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
            uiState.panelVisible = value == "1";
        else if (key == "songDetails")
            uiState.showDetails = value == "1";
        else if (key == "pageStrip")
            uiState.showPageStrip = value == "1";
        else if (key == "perfTwoPages")
            uiState.perfTwoPages = value == "1";
        else if (key == "perfShowNextUp")
            uiState.perfShowNextUp = value == "1";
        else if (key == "fitMode")
            uiState.fitMode =
                value == "width" ? FitMode::Width : FitMode::Page;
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
        else if (key == "panelWidthRatio")
            uiState.panelWidthRatio =
                parseRatio(value, uiState.panelWidthRatio, 0.16f, 0.45f);
        else if (key == "lastLibraryPath")
            uiState.lastLibraryPath = LegacyTextToUtf8(value);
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
        else if (key == "lastItemIndex")
        {
            try
            {
                uiState.lastItemIndex = (std::max)(0, std::stoi(value));
            }
            catch (...)
            {
                uiState.lastItemIndex = 0;
            }
        }
        else if (key == "lastSetlistName")
            uiState.lastSetlistName = LegacyTextToUtf8(value);
    }

    return true;
}

bool SaveUiSettings(const AppUiState &uiState)
{
    std::ofstream out(PathFromUtf8(UiSettingsPath()),
                      std::ios::out | std::ios::trunc);
    if (!out.is_open())
        return false;

    out << "PDF_MANAGER_UI_V1\n";
    out << "sidebarVisible=" << (uiState.panelVisible ? 1 : 0) << "\n";
    out << "songDetails=" << (uiState.showDetails ? 1 : 0) << "\n";
    out << "pageStrip=" << (uiState.showPageStrip ? 1 : 0) << "\n";
    out << "perfTwoPages=" << (uiState.perfTwoPages ? 1 : 0) << "\n";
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
    out << "panelWidthRatio=" << uiState.panelWidthRatio << "\n";
    out << "lastLibraryPath=" << uiState.lastLibraryPath << "\n";
    out << "lastSetlistIndex=" << uiState.lastSetlistIndex << "\n";
    out << "lastItemIndex=" << uiState.lastItemIndex << "\n";
    out << "lastSetlistName=" << uiState.lastSetlistName << "\n";
    out.flush();
    const bool writeSucceeded = out.good();
    out.close();
    return writeSucceeded && !out.fail();
}

