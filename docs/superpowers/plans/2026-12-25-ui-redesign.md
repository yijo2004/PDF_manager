# UI Redesign Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make PDF Manager calm, dark and quick to use: build setlists side by side, remember song details, undo edits, and perform full screen with two pages.

**Architecture:** Logic that can be tested without a window (song details, undo, search, page pairs) goes in `pdf_core`. The tabs, toolbar and inspector are replaced by one left panel, with one file per screen. Work lands in three stages: Look (1-2), Setlists (3-9), Perform (10-12).

**Tech Stack:** C++20, Dear ImGui 1.92.6, PDFium, GLFW, OpenGL 3, CMake.

**Spec:** `docs/superpowers/specs/2026-12-25-ui-redesign-design.md` and its mockups. Read both before any UI task.

## Global Constraints

- Work and push only on branch `ui-redesign`.
- Windows x64 and macOS 13+ arm64 must build. No new library dependencies.
- Colors, text sizes and copy come from the spec's Look and Screens sections, exactly.
- Yellow `#E8BC3A` is used only for the current song.
- Corners 4 px on buttons and fields. No pills, shadows, cards or all-caps headings.
- User text is never in all caps, names end in "…" when cut, and tooltips never show paths.
- `SETLISTS_V1` to `V4` files must load. Existing tests must keep passing.
- Page-turn keys never repeat in Perform mode.

**Test command** (called "run tests" below):

```bash
cmake -S . -B build/tests -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-Wall -Wextra -Werror -fsanitize=address,undefined" && cmake --build build/tests --parallel && ctest --test-dir build/tests --output-on-failure
```

**Screen check** (called "screen check" below): the app doesn't officially build on Linux, but compiles with system GLFW and the matching `pdfium-linux-x64` release (chromium/7665). Build outside the repository, run under Xvfb with a sample library that includes a Korean title and a long title, drive it with xdotool, and compare screenshots with the mockups at 18, Auto and 30 px font sizes.

## Review Focus

1. Korean file names from macOS are stored as separated letters: searching for normally typed Korean must find them, and they must display as whole syllables. (Task 6)
2. The same song twice in a setlist: highlighting, removing and undoing must affect only the chosen copy. (Task 4)
3. Going back to an older app version and then upgrading again: an existing `.v4` backup must not be overwritten. (Task 3)
4. Landscape or mixed-size charts in Perform: they must show one page when a pair doesn't fit, without skipping pages. (Task 10)
5. Typing spaces, arrows or Ctrl+Z in notes must edit the text, never turn pages or undo setlist edits. (Task 8)

## File Map

| File | Responsibility |
| --- | --- |
| `src/assets/fonts/` (new) | Plex Regular, SemiBold and `OFL.txt` |
| `src/ui_theme.*` | Colors, fonts, icons, shared controls |
| `src/setlist_gen.*` | Setlists, song details, save format, snapshots |
| `src/setlist_history.*` (new, core) | Undo and redo |
| `src/song_search.*` (new, core) | Matching and Hangul composition |
| `src/page_spread.*` (new, core) | Which pages show together |
| `src/ui_panel.cpp` (new) | Panel frame, "…" menu, undo message |
| `src/ui_setlists_home.cpp` (new) | List of setlists and folders |
| `src/ui_setlist_view.cpp` (new) | One setlist and its song details |
| `src/ui_song_list.cpp` (new) | Library list used by All songs and Add songs |
| `src/ui_viewer.cpp` | Page area, page control, thumbnails |
| `src/ui_perform.cpp` (new) | Perform mode |
| `src/fullscreen.*` (new) | Borderless full screen |
| `src/ui_sidebar.cpp`, `src/ui_inspector.cpp` | Deleted in Task 8 |

---

## Stage 1: Look

### Task 1: Fonts and immediate font size

**Files:**
- Create: `src/assets/fonts/IBMPlexSansKR-Regular.ttf`, `IBMPlexSansKR-SemiBold.ttf`, `OFL.txt`
- Modify: `src/app_init.cpp`, `src/app_init.h`, `src/main.cpp`, `src/ui_theme.*`, `src/ui_settings.cpp`, `src/ui_state.h`, `CMakeLists.txt`, `.github/workflows/build.yml`

**Interfaces:**
- Produces: `enum class TextStyle { Body, Secondary, PanelTitle, SetlistName, Strong };`, `void PushText(TextStyle)`, `void PopText()`, `void SetAppFonts(ImFont *regular, ImFont *semibold)`.
- Ratios to body size: Secondary 14/16, PanelTitle 19/16 SemiBold, SetlistName 25/16 SemiBold, Strong 1 SemiBold.

- [ ] **Step 1:** Take the fonts and license from the npm package `@ibm/plex-sans-kr`, converting the complete WOFF files to TTF with fontTools. Check that each has 11,172 Hangul syllables.
- [ ] **Step 2:** Load each font once with `font.ttf` merged behind it (`ImFontConfig::MergeMode`), without glyph ranges. Remove the fixed size buckets. If a Plex file is missing, use `font.ttf` alone.
- [ ] **Step 3:** Set `ImGui::GetStyle().FontSizeBase` each frame from the preference or `ChooseAutoAppFontSizePx`. Remove `activeFontMode`, `activeFontSizePx`, `fontRestartPromptOpen` and the restart popup.
- [ ] **Step 4:** Package both fonts and the license beside `font.ttf` on both platforms, before macOS signing. Add them to the `ls` checks in CI.
- [ ] **Step 5:** Screen check: Korean, hanja (`讚頌`) and kana titles show no boxes; changing font size applies at once.
- [ ] **Step 6:** Commit `Use IBM Plex Sans KR and apply font size immediately`.

### Task 2: Colors, controls and Preferences

**Files:** Modify `src/ui_theme.*`, `src/ui_settings.cpp`, `src/ui_state.h`, and callers in `src/ui_*.cpp`

**Interfaces:**
- Produces, in `namespace Theme`: `Panel, NotesBg, Canvas, AddPanel, Hover, Text, TextDim, Outline, Current, OnCurrent, Danger`, mapped to the spec's Look table in order (`OnCurrent` is `#172127`).
- Produces: `std::string FitText(const std::string &text, float width)`, which cuts at a UTF-8 character boundary and adds "…". `TextClipped` uses it.
- `PrimaryButton` is `#E6ECEE` with `#172127` text; `SecondaryButton` is outlined.

- [ ] **Step 1:** Replace the palette and style metrics. Remove `Accent*`, `Live`, `StatusBadge`, `SectionLabel`, `DrawChip` and the page shadow; show key and tempo as aligned plain text.
- [ ] **Step 2:** Redraw the remaining icons with one stroke width. Remove the folder icon and path tooltips.
- [ ] **Step 3:** Rebuild Preferences: Font size, Show two pages when they fit, Show the next song, Reopen the last setlist, Save setlists automatically, and **Done**. Every change calls `SaveUiSettings` at once. Add `bool perfTwoPages = true` saved as `perfTwoPages`; leave it out of the dialog until Task 11 makes it work.
- [ ] **Step 4:** Screen check all existing screens, including disabled buttons, keyboard focus and prompts. Run tests.
- [ ] **Step 5:** Commit `Apply the slate theme and simplify Preferences`.

---

## Stage 2: Setlists

### Task 3: Remembered song details and V5 files

**Files:** Modify `src/setlist_gen.*`; test `tests/setlist_persistence_tests.cpp`, `tests/setlist_editing_tests.cpp`

**Interfaces:**
- Produces:

```cpp
struct SongDetails { std::string key; int bpm = 0; std::string notes; };
const SongDetails *SetlistManager::GetSongDetails(const std::string &fullPath) const;
bool SetlistManager::SetItemDetails(size_t setlist, size_t item, const SongDetails &details);
```

- `SetlistManager::InsertItem` fills in remembered details. `SetItemDetails` changes that item and the remembered details, and nothing else.
- V5 writes each remembered song before the folders as `SONG:<path>`, then the existing `KEY:`, `BPM:` and `NOTES:` lines. Those lines apply to the latest `SONG:` or `ITEM:`.

- [ ] **Step 1:** Write failing tests:
  - `added_song_starts_with_remembered_details`: set `{"G", 92, "Capo 2"}` in one setlist, insert the path into another, expect the same three values.
  - `editing_details_leaves_other_setlists_alone`: change the second copy to key `A`; the first stays `G`, and a third insert gets `A`.
  - `clearing_a_detail_is_remembered`: set the key to empty; the next insert has an empty key.
  - `old_files_teach_song_details`: a V4 file with the same path twice, keys `G` then none, tempos none then `80`; expect `G` and `80`, with both items unchanged.
  - `details_survive_deleting_the_setlist`: remove the setlist, save, load, insert; expect the details.
  - `first_v5_save_keeps_the_old_file`: load V4 and save; the file starts `SETLISTS_V5` and `setlists.dat.v4` equals the original bytes.
  - `existing_v4_backup_is_not_replaced`: with a `.v4` file already there, the backup goes to `setlists.dat.v4-2` and the first is unchanged.
  - `save_is_refused_when_the_old_version_cannot_be_backed_up`: expect `false` and the original bytes unchanged.
  - Extend `loads_every_older_version` with V5, and `round_trip_preserves_everything` with details.
- [ ] **Step 2:** Run tests. Expected: they fail to compile because `SongDetails` is missing.
- [ ] **Step 3:** Implement. Share the free-name logic with `BackUpUnreadableFile`. Use the loaded version number for the suffix, so V1 to V3 are kept as `.v1` to `.v3`. Back up only once per load.
- [ ] **Step 4:** Run tests. Expected: all pass.
- [ ] **Step 5:** Commit `Remember song details across setlists`.

### Task 4: Undo history

**Files:** Create `src/setlist_history.h`, `src/setlist_history.cpp`, `tests/setlist_history_tests.cpp`; modify `src/setlist_gen.*`, both `CMakeLists.txt`

**Interfaces:**

```cpp
struct SetlistSnapshot; // setlists, folders and song details
SetlistSnapshot SetlistManager::TakeSnapshot() const;
void SetlistManager::RestoreSnapshot(const SetlistSnapshot &snapshot);

class SetlistHistory
{
public:
    static constexpr size_t kMaxSteps = 50;
    explicit SetlistHistory(SetlistManager &manager);
    void Reset();                          // after loading
    void Commit(const std::string &label); // after a finished edit
    void Amend();                          // after a change that isn't an undo step
    bool CanUndo() const;
    bool CanRedo() const;
    std::string Undo();                    // returns the label, or "" if none
    std::string Redo();
};
```

- `Setlist` and `SetlistItem` gain `uint64_t id`, unique per run, never saved, new for copies. `RestoreSnapshot` uses ids to keep the active and last-played positions, and deactivates if the active song is gone. It never touches the viewer.
- `Amend` is for folder expansion only.

- [ ] **Step 1:** Write failing tests:
  - `undo_and_redo_restore_every_edit`: for add, remove, move, clear, delete setlist, duplicate, rename, set details, and folder create, rename, delete and move, compare saved file contents before and after Undo and Redo.
  - `undo_keeps_the_active_song`: with song B active in A, B, C, remove A and undo; the active item is index 1.
  - `undo_affects_only_the_chosen_copy`: in `{x, y, x}` with the last x active, remove index 0 and undo; three items, active index 2.
  - `undoing_the_active_songs_addition_stops_playback`.
  - `a_new_edit_clears_redo`, `history_keeps_fifty_steps`, `undo_with_no_history_does_nothing`.
  - `opening_a_folder_is_not_an_undo_step`: Amend adds no step, and undoing an earlier edit keeps the folder open.
- [ ] **Step 2:** Run tests. Expected: fail to compile.
- [ ] **Step 3:** Implement with whole snapshots. `Commit` pushes the previous snapshot and stores the new one. On restore, keep the live expanded state for folders that still exist.
- [ ] **Step 4:** Run tests, then commit `Add undo and redo for setlists`.

### Task 5: Route every edit through history

**Files:** Modify `src/ui_actions.*`, `src/ui_app.h`, `src/ui_state.h`, `src/main.cpp`, `src/ui_app.cpp`, `src/ui_sidebar.cpp`, `src/ui_inspector.cpp`

**Interfaces:**
- Produces: `AppContext::history` (`SetlistHistory &`); `void CommitEdit(AppContext &, const std::string &label, bool offerUndo = false)`; `void UndoEdit(AppContext &)`; `void RedoEdit(AppContext &)`; `AppUiState::undoMessage`, `undoMessageUntil`.
- `CommitEdit` commits and marks the setlists as changed. With `offerUndo` it shows `label` with **Undo** for six seconds.

- [ ] **Step 1:** Replace every setlist `MarkSetlistsDirty` call with `CommitEdit`, or `Amend` plus dirty for folder expansion. Text fields mark dirty while typing and commit on `IsItemDeactivatedAfterEdit`.
- [ ] **Step 2:** Add Ctrl+Z, Ctrl+Shift+Z and Ctrl+Y, ignored while a text field is active and in Perform. After undo or redo, clamp the selection.
- [ ] **Step 3:** Use "Removed <name>" for songs and "Deleted <name>" for setlists and folders. Remove the delete and clear confirmations.
- [ ] **Step 4:** Drive the app: remove a song and undo with the button and the keys; undo inside notes changes only the notes. Run tests.
- [ ] **Step 5:** Commit `Offer undo instead of delete confirmations`.

### Task 6: Song search

**Files:** Create `src/song_search.h`, `src/song_search.cpp`, `tests/song_search_tests.cpp`; modify both `CMakeLists.txt`, `src/ui_actions.cpp`

**Interfaces:**

```cpp
std::string ComposeHangul(const std::string &utf8);
int SearchScore(const std::string &name, const std::string &query); // -1: no match; higher is better
std::vector<size_t> SearchNames(const std::vector<std::string> &names, const std::string &query); // best first, ties keep order
```

- `DisplayName` returns composed text. Paths are never changed.

- [ ] **Step 1:** Write failing tests:
  - `words_match_in_any_order`: `"grace amaz"` matches `Amazing Grace`.
  - `scattered_letters_do_not_match`: `"azgr"` gives -1.
  - `better_matches_come_first`: `"great"` over `{"How Great Thou Art", "Great Is Thy Faithfulness", "The Greatest"}` gives `1, 0, 2`.
  - `empty_query_keeps_everything_in_order`; spaces only counts as empty.
  - `separated_korean_letters_match_typed_korean`: `"\u1112\u1161\u11ab"` composes to `한`, and typed `한` finds it.
  - `other_text_is_not_changed`: Latin, hanja, emoji and invalid UTF-8 come back byte for byte.
- [ ] **Step 2:** Run tests. Expected: fail to compile.
- [ ] **Step 3:** Implement. Every query word must appear in the name, ignoring ASCII case. Each word scores 4 for a whole word, 2 for a word start and 1 elsewhere; add 1 if the name starts with the first query word. Compose with the standard Unicode Hangul arithmetic.
- [ ] **Step 4:** Run tests, then commit `Search by words and handle macOS Korean names`.

### Task 7: The panel, home screen and All songs

**Files:** Create `src/ui_panel.cpp`, `src/ui_setlists_home.cpp`, `src/ui_song_list.cpp`; modify `src/ui_app.*`, `src/ui_state.h`, `src/ui_actions.*`, `src/ui_viewer.cpp`, `src/ui_settings.cpp`, `src/main.cpp`, `CMakeLists.txt`

**Interfaces:**

```cpp
enum class PanelView { Home, Setlist, AllSongs }; // AppUiState::panelView, replaces SidebarTab and setlistEditorOpen
void RenderPanel(AppContext &ctx, const Layout &l);
void DrawSetlistsHome(AppContext &ctx);
void DrawAppMenu(AppContext &ctx);              // contents of the "…" popup
enum class SongListMode { Browse, Add };
void DrawSongList(AppContext &ctx, SongListMode mode);
void OpenSetlist(AppContext &ctx, int index);   // shows it; opens its first song unless it is already active
int CreateSetlistAndOpen(AppContext &ctx, const std::string &folder);
```

- [ ] **Step 1:** Build the panel frame and "…" menu in the order the spec gives. Every item now in the menu bar needs a place there, except Play and Stop. Remove the menu bar and toolbar, and move the page control and zoom menu to the bottom right of the page area. Show the hidden-panel button at the top left.
- [ ] **Step 2:** Build Home: folders, setlists, drag between folders, right-click actions, search above 10 setlists, **New setlist** and **All songs**. New setlists get a default name, selected for typing.
- [ ] **Step 3:** Build All songs with key and tempo columns, `SearchNames`, click to open, and right-click "Add to setlist". Compute search results only when the query or library changes.
- [ ] **Step 4:** With no library, show one "Choose your charts folder" button in the page area. Still list saved setlists.
- [ ] **Step 5:** Save `lastItemIndex` with the session and reopen the last setlist at that song. If the song no longer opens, show the setlist and the normal message.
- [ ] **Step 6:** Show failed saves in the panel until one succeeds; show nothing for successful saves.
- [ ] **Step 7:** Screen check against `setlists-home.png`, with an empty app, and with the panel hidden. Run tests.
- [ ] **Step 8:** Commit `Replace tabs, menu bar and toolbar with one panel`.

### Task 8: The setlist screen

**Files:** Create `src/ui_setlist_view.cpp`; delete `src/ui_sidebar.cpp`, `src/ui_inspector.cpp`; modify `src/ui_viewer.cpp`, `src/ui_actions.*`, `src/ui_state.h`, `CMakeLists.txt`

**Interfaces:**
- Produces: `void DrawSetlistView(AppContext &ctx)`; `bool SongFileMissing(AppContext &ctx, const std::string &fullPath)`, cached and refreshed when a setlist opens, the library refreshes, or the window regains focus; `AppUiState::showSongNotes` (saved, Ctrl+I).

- [ ] **Step 1:** Build the header and rows to match `setlist.png`: back link, editable name, count, and number, name, key and tempo columns. Clicking a row calls `PlaySetlist`.
- [ ] **Step 2:** Edit name, key, tempo and notes in place on the current song. Key stays at most 8 bytes without splitting a character; tempo is 0 to 400, where 0 shows empty. Enter or clicking away saves, and Esc cancels. Details go through `SetItemDetails`.
- [ ] **Step 3:** Reorder with an insertion line between rows, landing exactly where the line was drawn when moving up or down. Add the right-click menu, and the Delete key when no field is active.
- [ ] **Step 4:** Dim missing songs with "File not found". Clicking one shows its path in the notice and leaves the open page alone.
- [ ] **Step 5:** Move the thumbnails to `ui_viewer.cpp`, then delete the old sidebar and inspector files and unused state.
- [ ] **Step 6:** Drive the app: type `a b`, arrow keys and Ctrl+Z in notes and confirm that the page and setlist don't change. Test a duplicate song, a missing file, and dragging in both directions. Screen check and run tests.
- [ ] **Step 7:** Commit `Redesign the setlist screen`.

### Task 9: Add songs panel

**Files:** Modify `src/ui_song_list.cpp`, `src/ui_setlist_view.cpp`, `src/ui_app.*`, `src/ui_actions.*`, `src/ui_state.h`, `README.md`

**Interfaces:**
- Produces: `void OpenAddSongs(AppContext &)`, `void CloseAddSongs(AppContext &)`, `void PreviewSong(AppContext &, size_t libraryIndex)`, `AppUiState::addSongsOpen`, `Layout::addSongsW`.
- `OpenAddSongs` remembers the active setlist, song and page. Preview loads a chart without changing which song is active; page controls use the previewed file alone. `CloseAddSongs` restores the remembered song by id and page.

- [ ] **Step 1:** Build the panel to match `add-songs.png`, using `DrawSongList` in Add mode. Focus the search field on opening. Up and Down move the highlight, Enter adds, and Esc closes.
- [ ] **Step 2:** Accept drops at the insertion line in the setlist. Adding or dropping doesn't change the current song.
- [ ] **Step 3:** Open it automatically for an empty setlist, or offer the folder button when there is no library. Closing it with songs added but none active opens the first song. Entering Perform closes it first.
- [ ] **Step 4:** When fewer than 280 px would remain for the page, draw the panel over the page.
- [ ] **Step 5:** Drive the app: build a five-song setlist by button, double-click, keyboard and drag; preview and press Done; remove the original song while previewing. Screen check at 1440x900 and 900x600. Run tests.
- [ ] **Step 6:** Update the README for the new layout. Commit `Add songs beside the setlist`.

---

## Stage 3: Perform

### Task 10: Two-page logic

**Files:** Create `src/page_spread.h`, `src/page_spread.cpp`, `tests/page_spread_tests.cpp`; modify `src/pdf_viewer.*`, `tests/pdf_viewer_tests.cpp`, both `CMakeLists.txt`

**Interfaces:**

```cpp
struct PageSize { double width = 0; double height = 0; };
bool PairFits(const std::vector<PageSize> &pages, double areaWidth, double areaHeight, double gap);

struct PageTexture { GLuint texture = 0; int width = 0; int height = 0; };
void PdfViewer::SetPagesPerView(int count);     // 1 or 2
int PdfViewer::GetVisiblePageCount() const;     // 1 on a last odd page
const PageTexture &PdfViewer::GetPageTexture(int page) const;
const std::vector<PageSize> &PdfViewer::GetPageSizes() const;
```

- `PairFits` is true only when the widest page, scaled to full height, fits twice plus the gap. The choice is made for the whole file, so page pairs never shift partway through.
- With 2 per view, the current page is always even (counting from 0). `NextPage`, `PreviousPage`, `CanGoNext`, `CanGoPrevious` and `GoToPage` work in pairs, so `SetlistManager` needs no change.

- [ ] **Step 1:** Write failing tests:
  - `portrait_pair_fits_a_wide_screen`: 612x792 pages in 1440x842, gap 12, true; in 1024x768, false.
  - `one_landscape_page_turns_pairs_off`: a file with one 792x612 page is false; empty lists and zero sizes are false.
  - `pairs_turn_together`: five pages visit 0, 2, 4 and back; one page is visible at 4 and `CanGoNext` is false there.
  - `going_back_into_a_song_shows_its_last_pages`: `GoToPage(3)` on four pages gives 2; on three pages, `GoToPage(2)` gives 2.
  - `switching_to_pairs_keeps_the_page_visible`: page 3 becomes 2, and returning to single keeps 2.
  - `broken_page_in_a_pair_does_not_block_the_other`: `"4:1"` has a texture for 0 and none for 1.
  - `next_pages_are_ready_before_the_turn`: after enough `Update()` calls, turning causes no new page load.
- [ ] **Step 2:** Run tests. Expected: fail to compile.
- [ ] **Step 3:** Implement with a small texture cache holding the visible, next and previous pages. Visible pages render at once; `Update` prepares at most one other page per frame. Read sizes with `FPDF_GetPageSizeByIndexF`, and add it to the fake.
- [ ] **Step 4:** Run tests, including `viewer_releases_everything`. Commit `Show and turn pages in pairs`.

### Task 11: Perform screen

**Files:** Create `src/ui_perform.cpp`; modify `src/ui_viewer.cpp`, `src/ui_app.cpp`, `src/ui_state.h`, `src/ui_settings.cpp`, `CMakeLists.txt`

**Interfaces:** Consumes `PairFits`, `SetPagesPerView` and `GetPageTexture`. Produces `AppUiState::perfNotesOpen` (not saved), replacing `perfShowNotes`.

- [ ] **Step 1:** Build the screen to match `perform.png`. The pages fill everything above the bar. Choose pairs each frame from `PairFits` and `perfTwoPages`, and return to one page on exit.
- [ ] **Step 2:** Build the bar: name, key and tempo, notes on one line, next song. As space shrinks, shorten notes first, then the next song; the current name goes last. Without a setlist, show only the chart name.
- [ ] **Step 3:** N opens the full notes above the bar, scrolling if very long; N or a page turn closes them. U hides the next song. Mouse movement shows **Exit** in the bar for 2.6 seconds, and the pointer hides with it.
- [ ] **Step 4:** Show **Show two pages when they fit** in Preferences.
- [ ] **Step 5:** Drive a setlist of one-, two- and three-page songs forward and back, hold a page key, use a landscape chart, and resize the window. No page may be skipped. Screen check and run tests.
- [ ] **Step 6:** Commit `Redesign Perform mode`.

### Task 12: Full screen

**Files:** Create `src/fullscreen.h`, `src/fullscreen.cpp`; modify `src/macos_window.*`, `src/main.cpp`, `CMakeLists.txt`, `README.md`

**Interfaces:** Produces `void SetPerformFullscreen(GLFWwindow *window, bool on)`, safe to call repeatedly. `main.cpp` calls it when `performMode` changes, outside the ImGui frame.

- [ ] **Step 1:** Save the window position, size and maximized state, remove its borders, and cover the monitor that contains most of the window. Restore all of it on exit, including when the app quits from Perform.
- [ ] **Step 2:** On macOS, also hide the Dock and menu bar through `NSApplicationPresentationOptions`, keep the window key, and restore both on exit. Keep native full screen disabled.
- [ ] **Step 3:** If the monitor can't be found or the size doesn't take effect, stay in Perform filling the window.
- [ ] **Step 4:** Check entering, leaving and quitting under Xvfb. Push and confirm that the Windows, macOS and Linux CI jobs pass.
- [ ] **Step 5:** Update the README's platform notes. Commit `Perform in full screen`.
- [ ] **Step 6:** Ask the user to check on their own computer: keyboard and mouse after entering full screen, a second monitor, switching apps and back, sleep and wake, and a pedal. Don't report full screen as verified before that.
