#pragma once

#include <functional>
#include <string>

#include "imgui.h"
#include "ui_state.h"
#include "ui_theme.h"

#ifdef __APPLE__
#define SC(key) "Cmd+" key
#else
#define SC(key) "Ctrl+" key
#endif

class Setlist;

/**
 * Screen regions, left to right: panel, Add songs, thumbnails, page, details.
 * The toolbar is above the thumbnails and the page.
 */
struct Layout
{
    ImVec2 origin;
    ImVec2 size;
    float panelW = 0.0f;
    float addSongsW = 0.0f;
    float stripW = 0.0f;
    float detailsW = 0.0f;
    float barH = 0.0f;
    /** The window is wide enough for song details. */
    bool detailsFit = false;
    /** No charts folder and no setlists yet: only that choice is shown. */
    bool firstRun = false;

    float AddSongsX() const { return origin.x + panelW; }
    float StripX() const { return AddSongsX() + addSongsW; }
    float CanvasX() const { return StripX() + stripW; }
    float CanvasW() const { return DetailsX() - CanvasX(); }
    float CanvasY() const { return origin.y + barH; }
    float CanvasH() const { return size.y - barH; }
    float DetailsX() const { return origin.x + size.x - detailsW; }
};

inline constexpr ImGuiWindowFlags kPaneFlags =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

/** Gap that a pane leaves at its inner edge, where the divider shows. */
inline constexpr float kDivider = 1.0f;

/** Start a fixed window without padding. End it with ImGui::End(). */
void BeginPane(const char *id, ImVec2 pos, ImVec2 size, const ImVec4 &background,
               ImGuiWindowFlags flags = kPaneFlags);

/** Draw the whole UI for one frame. */
void RenderApp(AppContext &ctx);
/**
 * Run at the end of the frame. Use it for anything that adds, removes or
 * replaces setlists or songs while they are being drawn.
 */
void Later(std::function<void()> action);
/**
 * Turn an edit into saved changes. `apply` stores the text typed so far and
 * runs at the end of the frame.
 */
void HandleEdit(AppContext &ctx, EditEvent event, const char *label,
                std::function<void()> apply);
/** The same for a name, which can't be left empty. */
void HandleSetlistRename(AppContext &ctx, EditEvent event, int index,
                         const std::string &name);
void HandleSongRename(AppContext &ctx, EditEvent event, int setlistIndex,
                      int itemIndex, const std::string &name);
/**
 * A dialog that must be answered, opened when `open` is set, which is then
 * cleared. If this returns true, call ImGui::EndPopup().
 */
bool BeginPrompt(const char *title, bool &open, ImGuiWindowFlags flags = 0);
/**
 * True for the second click of a double click. Perform and Exit are in the same
 * place, so a double click on one would otherwise also press the other.
 */
bool IsRepeatedClick();
/** True while a menu or prompt is open. */
bool PopupOpen();

// ui_settings.cpp
void RenderSettingsPopup(AppUiState &ui);

// ui_panel.cpp
void RenderPanel(AppContext &ctx, const Layout &layout);
/** Contents of the "..." menu. */
void DrawAppMenu(AppContext &ctx);
/** Actions for one setlist, shared by its right-click menu and "...". */
void DrawSetlistActions(AppContext &ctx, int setlistIndex);
/** Problems with saving. Draws nothing if there are none. */
void DrawSaveStatus(AppContext &ctx, float width);
/** Link back to the list of setlists, with the given text. */
void DrawBackLink(AppContext &ctx, const std::string &text, Icon icon);
/** Quiet, frameless button for the "..." menus. */
bool MoreButton(const char *id, const char *tooltip);
/** Space at the left and right of everything in the panels. */
float PanelPadding();
float RowHeight();
/** "1 song", "5 songs" */
std::string CountText(size_t count, const char *noun);

/** Columns of a list of songs, measured from the left of the row. */
struct SongColumns
{
    float name, nameW, note, key, keyW, tempo, tempoW;
};
SongColumns SetlistColumns(float rowW, float nameX, bool hasNotes = false);

// Drag and drop payloads, each holding an int index
inline constexpr const char *kDragLibrarySong = "LIBRARY_SONG";
inline constexpr const char *kDragSetlistSong = "SETLIST_SONG";
inline constexpr const char *kDragSetlist = "SETLIST";
/** Drag the last item. The name follows the pointer. */
void DragSource(const char *type, int index, const std::string &name);

// Each fills the current window down to footerH above its bottom.
// ui_setlists_home.cpp
/** Folders, in the panel. */
void DrawFolders(AppContext &ctx, float footerH);
/** The setlists of the chosen folder, filling the current window. */
void DrawSetlists(AppContext &ctx);
// ui_setlist_view.cpp
void DrawSetlistView(AppContext &ctx, const Setlist &setlist, int index,
                     float footerH);
// ui_song_list.cpp
enum class SongListMode
{
    Browse,
    Add
};
void DrawSongList(AppContext &ctx, SongListMode mode, float footerH);
void RenderAddSongs(AppContext &ctx, const Layout &layout);

// ui_song_details.cpp
void RenderSongDetails(AppContext &ctx, const Layout &layout);

// ui_viewer.cpp
void RenderToolbar(AppContext &ctx, const Layout &layout);
void RenderCanvas(AppContext &ctx, const Layout &layout);
void RenderPageStrip(AppContext &ctx, const Layout &layout);

// ui_perform.cpp
void RenderPerformanceMode(AppContext &ctx, const ImGuiViewport *viewport);
