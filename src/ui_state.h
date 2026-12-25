#pragma once

#include <string>

class PdfLibrary;
class PdfViewer;
class SetlistManager;

enum class AppFontMode
{
    Auto,
    Manual
};

enum class FitMode
{
    Page,
    Width
};

enum class SidebarTab
{
    Songs = 0,
    Setlists = 1
};

struct AppUiState
{
    // Panels
    bool sidebarVisible = true;
    bool inspectorVisible = true;
    SidebarTab sidebarTab = SidebarTab::Songs;
    bool showPageStrip = false;
    bool settingsOpen = false;
    FitMode fitMode = FitMode::Page;
    float sidebarWidthRatio = 0.24f;
    float inspectorWidthRatio = 0.22f;

    // Preferences
    bool autoSaveSetlists = true;
    bool restoreLastSession = true;
    AppFontMode fontMode = AppFontMode::Auto;
    int fontSizePx = 22;
    AppFontMode activeFontMode = AppFontMode::Auto;
    int activeFontSizePx = 22;
    int autoFontSizePx = 22;
    bool perfShowNotes = true;
    bool perfShowNextUp = true;

    // Selection (indices into the library / setlist manager)
    int selectedSetlistIndex = -1;
    int selectedItemIndex = -1;
    bool setlistEditorOpen = false;
    bool newSetlistRequested = false;
    bool newFolderRequested = false;
    int lastActiveSetlist = -1;
    int lastActiveItem = -1;

    // Performance mode
    bool performMode = false;
    double perfLastActivity = 0.0;

    // Persistence status
    bool setlistsDirty = false;
    double setlistsDirtyAt = 0.0;
    bool saveStatusVisible = false;
    bool saveStatusOk = false;
    float saveStatusTimer = 0.0f;

    // Short message shown over the page, e.g. when a song can't be opened
    std::string notice;
    double noticeUntil = 0.0;
    bool loadFailedPromptOpen = false;

    bool fontRestartPromptOpen = false;
    bool exitRequested = false;
    bool unsavedPromptOpen = false;
    bool discardOnExit = false;

    // Session restore
    std::string lastLibraryPath;
    int lastSetlistIndex = -1;
    std::string lastSetlistName;
};

/** Everything a UI function needs, bundled to keep signatures short. */
struct AppContext
{
    PdfLibrary &library;
    PdfViewer &viewer;
    SetlistManager &setlists;
    AppUiState &ui;
};

bool LoadUiSettings(AppUiState &uiState);
bool SaveUiSettings(const AppUiState &uiState);
