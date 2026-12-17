#pragma once

#include <string>

#include "ui_state.h"

// Shared actions used by the menu, toolbar, sidebar, keyboard and perform mode.

void MarkSetlistsDirty(AppUiState &ui);
bool SaveSetlistsNow(AppContext &ctx);
bool LoadSetlistsNow(AppContext &ctx);
/** Debounced autosave; call once per frame. */
void TickAutosave(AppContext &ctx);

void OpenLibraryFolder(AppContext &ctx);
void RefreshLibrary(AppContext &ctx);
void OpenLibraryFile(AppContext &ctx, size_t libraryIndex);
void CloseDocument(AppContext &ctx);

/** Start playing a setlist at the given item (loads it into the viewer). */
bool PlaySetlist(AppContext &ctx, int setlistIndex, int itemIndex = 0);
void StopSetlist(AppContext &ctx);

bool CanGoNext(const AppContext &ctx);
bool CanGoPrevious(const AppContext &ctx);
void GoNext(AppContext &ctx);
void GoPrevious(AppContext &ctx);

void EnterPerformMode(AppContext &ctx);
void ExitPerformMode(AppContext &ctx);

/** Keep the selected setlist item following playback. Call once per frame. */
void SyncSelectionToPlayback(AppContext &ctx);

/** The setlist item shown in the inspector, if any. */
bool GetInspectorTarget(const AppContext &ctx, int &setlistIndex,
                        int &itemIndex);

// Formatting helpers
std::string DisplayName(const std::string &name);
std::string TodayIso();
/** "2025-12-21" -> "Sun, Dec 21". Returns the input if it can't be parsed. */
std::string FormatDate(const std::string &iso);
bool IsValidIsoDate(const std::string &iso);
