#pragma once

#include <cstddef>
#include <string>

#include "ui_state.h"

class Setlist;

// Shared actions used by the menu, panels, keyboard and Perform mode.

// --- Editing and saving -------------------------------------------------------

void MarkSetlistsDirty(AppUiState &ui);
/**
 * Call after changing setlists: makes the change one undo step and schedules a
 * save. With offerUndo, the label is shown with an Undo button for a while.
 */
void CommitEdit(AppContext &ctx, const std::string &label,
                bool offerUndo = false);
/** Call before applying typed text. Typing becomes one step when it ends. */
void NoteTyping(AppContext &ctx, const std::string &label);
/** Finish or drop the typing recorded by NoteTyping. */
void CommitTyping(AppContext &ctx);
void RevertTyping(AppContext &ctx);
void UndoEdit(AppContext &ctx);
void RedoEdit(AppContext &ctx);

bool SaveSetlistsNow(AppContext &ctx);
/**
 * Called when the user asks to quit. Returns true if it is safe to exit now;
 * otherwise opens a prompt about the unsaved changes.
 */
bool ConfirmExit(AppContext &ctx);
/** Debounced autosave; call once per frame. */
void TickAutosave(AppContext &ctx);

// --- Library and setlists -----------------------------------------------------

void OpenLibraryFolder(AppContext &ctx);
void RefreshLibrary(AppContext &ctx);
/** Say so if the last scan of the charts folder left something out. */
void NoticeUnreadableFiles(AppContext &ctx);
/** Open a chart on its own, leaving the setlist. */
void OpenLibraryFile(AppContext &ctx, size_t libraryIndex);
void CloseDocument(AppContext &ctx);

/** The setlist shown in the panel, or nullptr. */
Setlist *OpenedSetlist(AppContext &ctx, int *index = nullptr);
/** Show a setlist and its current song: the last one used, else the first. */
void OpenSetlist(AppContext &ctx, int index);
/** Show the setlists, in the folder of the one that was open. */
void ShowHome(AppContext &ctx);
int CreateSetlistAndOpen(AppContext &ctx, const std::string &folder);
void DuplicateSetlist(AppContext &ctx, int index);
void DeleteSetlist(AppContext &ctx, int index);
/** Create a folder, optionally move a setlist into it, and start naming it. */
void CreateFolderAndRename(AppContext &ctx, int setlistToMove = -1);
/** Remove every song from a setlist. */
void ClearSongs(AppContext &ctx, int index);
/** Put a setlist in a folder, or in none if the name is empty. */
void MoveSetlist(AppContext &ctx, int index, const std::string &folder);
void DeleteFolder(AppContext &ctx, const std::string &name);
void MoveSong(AppContext &ctx, int setlistIndex, int from, int to);
void RemoveSong(AppContext &ctx, int setlistIndex, int itemIndex);
/** Show or hide the left panel. Hiding it also closes Add songs. */
void TogglePanel(AppContext &ctx);
/** Go back to where the app was closed. */
void RestoreSession(AppContext &ctx);

/** True if the chart is gone. Checked when a setlist opens, not every frame. */
bool SongFileMissing(AppContext &ctx, const std::string &fullPath);
void ShowNotice(AppUiState &ui, const std::string &text);

// --- Adding songs -------------------------------------------------------------

void OpenAddSongs(AppContext &ctx);
/** Close the panel and return to the song that was open before. */
void CloseAddSongs(AppContext &ctx);
void PreviewSong(AppContext &ctx, size_t libraryIndex);
/** Add a chart from the library to a setlist at a position. */
void AddSong(AppContext &ctx, int setlistIndex, size_t position,
             size_t libraryIndex);

// --- Pages --------------------------------------------------------------------

/** Make a song current and open it. */
bool PlaySetlist(AppContext &ctx, int setlistIndex, int itemIndex = 0);
bool CanGoNext(const AppContext &ctx);
bool CanGoPrevious(const AppContext &ctx);
void GoNext(AppContext &ctx);
void GoPrevious(AppContext &ctx);
/** Have the viewer load the next song ahead of time; call once per frame. */
void PrepareNextSong(AppContext &ctx);

void EnterPerformMode(AppContext &ctx);
void ExitPerformMode(AppContext &ctx);

/** A file or song name as shown: no ".pdf", Korean letters joined. */
std::string DisplayName(const std::string &name);
