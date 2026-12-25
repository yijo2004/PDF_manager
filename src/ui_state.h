#pragma once

#include <cstdint>
#include <set>
#include <string>

class PdfLibrary;
class PdfViewer;
class SetlistHistory;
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

/** What the left panel shows. */
enum class PanelView
{
    Home,    // folders, with the setlists in the main area
    Setlist, // the setlist in openSetlistId
    AllSongs
};

struct AppUiState
{
    // Layout
    bool panelVisible = true;
    PanelView panelView = PanelView::Home;
    bool addSongsOpen = false;
    bool showDetails = true;
    /** Folder chosen on the setlists screen; empty for all setlists. */
    std::string homeFolder;
    bool showPageStrip = false;
    bool settingsOpen = false;
    FitMode fitMode = FitMode::Page;
    float panelWidthRatio = 0.258f;

    // Preferences
    bool autoSaveSetlists = true;
    bool restoreLastSession = true;
    AppFontMode fontMode = AppFontMode::Auto;
    int fontSizePx = 24;
    int autoFontSizePx = 24;
    bool perfShowNextUp = true;
    bool perfTwoPages = true;
    bool perfShowNotes = true;
    /** Cover the whole screen instead of only the window. */
    bool perfFullscreen = false;

    // Setlists and songs are referred to by id, which survives undo.
    uint64_t openSetlistId = 0;
    /** Last song clicked; the Delete key removes it. */
    uint64_t focusedItemId = 0;
    /** Start renaming this setlist, song or folder in place. */
    uint64_t renameId = 0;
    std::string renameFolder;

    // Adding songs: a chart is open for a look, not as the current song.
    bool previewing = false;
    int previewReturnPage = 0;

    // Charts in the open setlist that no longer exist on disk
    std::set<std::string> missingFiles;
    bool missingFilesStale = true;

    // Performance mode
    bool performMode = false;
    double perfLastActivity = 0.0;

    // Editing
    /** Label of typing that is not an undo step yet; empty if none. */
    std::string pendingEdit;
    std::string undoMessage;
    double undoMessageUntil = 0.0;
    /** The current song that was removed, so that undo can bring it back. */
    uint64_t removedCurrentId = 0;

    // Persistence status
    bool setlistsDirty = false;
    /** Goes up with every change to the setlists. */
    unsigned int setlistsRevision = 0;
    double setlistsDirtyAt = 0.0;
    bool saveFailed = false;

    // Short message shown over the page, e.g. when a song can't be opened
    std::string notice;
    double noticeUntil = 0.0;
    bool loadFailedPromptOpen = false;

    bool exitRequested = false;
    bool unsavedPromptOpen = false;
    bool discardOnExit = false;

    // Session restore
    std::string lastLibraryPath;
    int lastSetlistIndex = -1;
    std::string lastSetlistName;
    int lastItemIndex = 0;
};

/** Everything a UI function needs, bundled to keep signatures short. */
struct AppContext
{
    PdfLibrary &library;
    PdfViewer &viewer;
    SetlistManager &setlists;
    SetlistHistory &history;
    AppUiState &ui;
};

void LoadUiSettings(AppUiState &uiState);
void SaveUiSettings(const AppUiState &uiState);
