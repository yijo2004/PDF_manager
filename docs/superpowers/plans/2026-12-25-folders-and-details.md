# Folders and song details plan

**Spec:** docs/superpowers/specs/2026-12-25-folders-and-details-design.md

Global constraints: branch `ui-redesign`; no change to the setlist file format;
yellow marks only the current song; typing never turns pages.

- [x] **1. Search** (`src/song_search.*`, tests): `SearchNames(names, contents,
  query)` returns name matches best first, then matches in the contents only.
- [x] **2. Fields** (`src/ui_theme.*`): `InputField` with the same events as
  `EditableText`; icons; buttons with icons.
- [x] **3. Layout** (`src/ui_app.*`, `src/ui_state.h`, `src/ui_settings.cpp`):
  toolbar and details regions, saved `songDetails` option, no page or zoom keys
  while the list of setlists covers the page.
- [x] **4. Setlists screen** (`src/ui_setlists_home.cpp`, `src/ui_panel.cpp`).
- [x] **5. Song details and toolbar** (`src/ui_song_details.cpp`,
  `src/ui_viewer.cpp`, `src/ui_setlist_view.cpp`).
- [x] **6. Check** in the running app against the mockups at three font sizes;
  README; builds on Windows and macOS.

Review focus: switching songs while a field is being edited; undo of one typed
edit; deleting or undoing the chosen folder; a very narrow window; Korean names.
