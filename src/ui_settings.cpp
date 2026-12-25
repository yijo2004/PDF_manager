#include "ui_state.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

#include "imgui.h"
#include "path_utils.h"
#include "ui_app.h"
#include "ui_theme.h"

static const int FONT_SIZE_OPTIONS[] = {18, 20, 22, 24, 26, 30};

static std::string UiSettingsPath() { return UserDataPath("ui_settings.dat"); }

static int ParseInt(const std::string &value, int fallback)
{
    try
    {
        return std::stoi(value);
    }
    catch (...)
    {
        return fallback;
    }
}

static int ParseFontSize(const std::string &value, int fallback)
{
    const int size = ParseInt(value, fallback);
    const bool known = std::find(std::begin(FONT_SIZE_OPTIONS),
                                 std::end(FONT_SIZE_OPTIONS),
                                 size) != std::end(FONT_SIZE_OPTIONS);
    return known ? size : fallback;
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
    // The same arrow as everywhere else in the app
    const float size = ImGui::GetFrameHeight();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const bool open = ImGui::BeginCombo("##fontSize", preview.c_str(),
                                        ImGuiComboFlags_NoArrowButton);
    DrawIcon(dl, Icon::Down,
             ImVec2(pos.x + Ui(160.0f) - size * 0.5f, pos.y + size * 0.5f),
             Ui(18.0f), ImGui::GetColorU32(Theme::TextDim));
    if (!open)
        return false;
    if (ImGui::Selectable(autoLabel.c_str(), isAuto))
    {
        uiState.fontMode = AppFontMode::Auto;
        changed = true;
    }
    for (int option : FONT_SIZE_OPTIONS)
    {
        if (ImGui::Selectable(std::to_string(option).c_str(),
                              !isAuto && uiState.fontSizePx == option))
        {
            uiState.fontMode = AppFontMode::Manual;
            uiState.fontSizePx = option;
            changed = true;
        }
    }
    ImGui::EndCombo();
    return changed;
}

void RenderSettingsPopup(AppUiState &uiState)
{
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Ui(24), Ui(20)));
    const bool open = BeginPrompt("Preferences", uiState.settingsOpen,
                                  ImGuiWindowFlags_NoTitleBar);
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
    ImGui::Spacing();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Ui(3.0f), Ui(2.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Ui(10.0f), Ui(14.0f)));
    changed |= ImGui::Checkbox("Show two pages when they fit in Perform",
                               &uiState.perfTwoPages);
    changed |= ImGui::Checkbox("Show the next song in Perform",
                               &uiState.perfShowNextUp);
    changed |= ImGui::Checkbox("Show notes in Perform", &uiState.perfShowNotes);
    changed |= ImGui::Checkbox("Fill the whole screen in Perform",
                               &uiState.perfFullscreen);
    changed |= ImGui::Checkbox("Reopen the last setlist",
                               &uiState.restoreLastSession);
    changed |= ImGui::Checkbox("Save setlists automatically",
                               &uiState.autoSaveSetlists);
    ImGui::PopStyleVar(2);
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

void LoadUiSettings(AppUiState &uiState)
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
        return;

    std::string line;
    if (!std::getline(in, line) || line != "PDF_MANAGER_UI_V1")
        return;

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
        else if (key == "perfShowNotes")
            uiState.perfShowNotes = value == "1";
        else if (key == "perfFullscreen")
            uiState.perfFullscreen = value == "1";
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
            uiState.lastSetlistIndex = ParseInt(value, -1);
        else if (key == "lastItemIndex")
            uiState.lastItemIndex = (std::max)(0, ParseInt(value, 0));
        else if (key == "lastSetlistName")
            uiState.lastSetlistName = LegacyTextToUtf8(value);
    }
}

void SaveUiSettings(const AppUiState &uiState)
{
    std::ofstream out(PathFromUtf8(UiSettingsPath()),
                      std::ios::out | std::ios::trunc);
    if (!out.is_open())
        return;

    out << "PDF_MANAGER_UI_V1\n";
    out << "sidebarVisible=" << uiState.panelVisible << "\n";
    out << "songDetails=" << uiState.showDetails << "\n";
    out << "pageStrip=" << uiState.showPageStrip << "\n";
    out << "perfTwoPages=" << uiState.perfTwoPages << "\n";
    out << "perfShowNextUp=" << uiState.perfShowNextUp << "\n";
    out << "perfShowNotes=" << uiState.perfShowNotes << "\n";
    out << "perfFullscreen=" << uiState.perfFullscreen << "\n";
    out << "fitMode=" << (uiState.fitMode == FitMode::Width ? "width" : "page")
        << "\n";
    out << "autoSaveSetlists=" << uiState.autoSaveSetlists << "\n";
    out << "restoreLastSession=" << uiState.restoreLastSession << "\n";
    out << "fontMode="
        << (uiState.fontMode == AppFontMode::Manual ? "manual" : "auto")
        << "\n";
    out << "fontSizePx=" << uiState.fontSizePx << "\n";
    out << "panelWidthRatio=" << uiState.panelWidthRatio << "\n";
    out << "lastLibraryPath=" << uiState.lastLibraryPath << "\n";
    out << "lastSetlistIndex=" << uiState.lastSetlistIndex << "\n";
    out << "lastItemIndex=" << uiState.lastItemIndex << "\n";
    out << "lastSetlistName=" << uiState.lastSetlistName << "\n";
}

