#pragma once

#include <functional>
#include <string>

#include "imgui.h"
#include "ui_state.h"

#ifdef __APPLE__
#define SC(key) "Cmd+" key
#else
#define SC(key) "Ctrl+" key
#endif

class Setlist;

/** Screen regions, left to right: panel, Add songs, thumbnails, page. */
struct Layout
{
    ImVec2 origin;
    ImVec2 size;
    float panelW = 0.0f;
    float addSongsW = 0.0f;
    float stripW = 0.0f;

    float AddSongsX() const { return origin.x + panelW; }
    float StripX() const { return AddSongsX() + addSongsW; }
    float CanvasX() const { return StripX() + stripW; }
    float CanvasW() const { return origin.x + size.x - CanvasX(); }
};

inline constexpr ImGuiWindowFlags kPaneFlags =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

/** Draw the whole UI for one frame. */
void RenderApp(AppContext &ctx);
/**
 * Run at the end of the frame. Use it for anything that adds, removes or
 * replaces setlists or songs while they are being drawn.
 */
void Later(std::function<void()> action);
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
/** Problems with saving. Returns false if there is nothing to say. */
bool DrawSaveStatus(AppContext &ctx, float width);
/** Link back to the list of setlists, with the given text. */
void DrawBackLink(AppContext &ctx, const std::string &text);
/** Space at the left and right of everything in the panels. */
float PanelPadding();
float RowHeight();
/** "1 song", "5 songs" */
std::string CountText(size_t count, const char *noun);

/** Columns of a list of songs, measured from the left of the row. */
struct SongColumns
{
    float name, nameW, key, keyW, tempo, tempoW;
};
SongColumns SetlistColumns(float rowW, float nameX);

// Drag and drop payloads, each holding an int index
inline constexpr const char *kDragLibrarySong = "LIBRARY_SONG";
inline constexpr const char *kDragSetlistSong = "SETLIST_SONG";
inline constexpr const char *kDragSetlist = "SETLIST";
/** Drag the last item. The name follows the pointer. */
void DragSource(const char *type, int index, const std::string &name);

// Each fills the current window down to footerH above its bottom.
// ui_setlists_home.cpp
void DrawSetlistsHome(AppContext &ctx, float footerH);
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

// ui_viewer.cpp
void RenderCanvas(AppContext &ctx, const Layout &layout);
void RenderPageStrip(AppContext &ctx, const Layout &layout);

// ui_perform.cpp
void RenderPerformanceMode(AppContext &ctx, const ImGuiViewport *viewport);
