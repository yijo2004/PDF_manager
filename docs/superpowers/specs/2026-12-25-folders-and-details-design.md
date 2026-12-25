# Visible folders and a song details panel

Status: approved 2026-12-25. Changes the
[UI redesign](2026-12-25-ui-redesign-design.md); where they differ, this wins.

## Why

After using the redesign: it is too minimal, folders seem to be gone (they were
only reachable from menus), and key, tempo and notes are hard to enter in the
narrow list on the left.

## Approaches

| Approach | Trade-off |
| --- | --- |
| Only add a "New folder" button and bigger fields on the left | Smallest change, but the left side gets more crowded |
| **Folders on the left, setlists in the main area, details on the right (chosen)** | Uses the empty space; less room for the page while editing |
| Bring back the old tabs and toolbar | Familiar, but brings back what felt clunky |

## Setlists

![Setlists](2026-12-25-folders-and-details/home.png)

- Left: All setlists, the folders with counts, **New folder**, and All songs.
- Main area: the setlists of the chosen folder, each with its songs in one line.
  Click to open. Pointing at one shows **Perform** and a "…" menu.
- Drag a setlist onto a folder to move it. New setlists go in the chosen folder.
- Search is always there. It looks through every setlist, by name first and then
  by the songs in it.
- A chosen folder has its own "…" menu beside its name: rename, delete.

## A setlist

![A setlist](2026-12-25-folders-and-details/setlist.png)

- Right: name, key, tempo and notes of the current song in labeled fields. Tab
  moves on. The key can be typed or picked. Ctrl+I hides or shows the panel, and
  the app remembers that. It makes way for Add songs.
- Left: only the list. A small icon marks songs with notes. Details are no longer
  edited there; Rename in the right-click menu still works.
- Toolbar above the page: both panels, the song's name, page, zoom, thumbnails.
  It replaces the control at the bottom right.

Colors, Add songs, undo, Perform and the file format don't change.
