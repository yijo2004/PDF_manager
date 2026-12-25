# UI redesign

Status: waiting for approval

## Why

The app feels clunky and looks generated. It should feel like a well-made tool
for someone who prepares setlists of charts and then plays from them live.
(That use is our reading of the app; correct it if it's wrong.)

Two causes, both addressed here:

- **Flow.** Songs and setlists are on separate tabs, so you can't build one from
  the other. Song details have to be retyped. "Play", "Live" and "Perform"
  overlap. Mistakes can't be undone.
- **Styling.** Near-black panels, one bright blue accent, colored pills, small
  all-caps labels, and a single font weight.

## Goals

- Build a setlist with songs and setlist visible together.
- Type a song's key, tempo and notes once.
- One obvious way to go on stage, with the chart as large as possible.
- Any edit to a setlist can be undone.
- A dark look with its own character that stays readable in a dim room.

Not included: annotating charts, transposing, syncing, a light theme, or
changing the toolkit. White pages stay white; dimming them is a possible later
option.

It fails if existing setlists are lost or altered, if a pedal press ever does
something unexpected, or if building setlists takes more steps than today.

## Approaches considered

| Approach | Trade-off |
| --- | --- |
| Restyle only | Quick and low risk, but dragging songs into a setlist still wouldn't work |
| **Restyle and reorganize, same toolkit (chosen)** | Fixes both causes and keeps the tested setlist, file and PDF code. Dear ImGui needs custom drawing for some controls |
| Rebuild in another UI toolkit | Most native feel, but a rewrite of everything on screen with no gain in how setlists work |

The mockups were liked, with a request to go darker. The mockups below use the
darker colors. Songs and charts in them are samples.

## Look

| Use | Color |
| --- | --- |
| Setlist panel | `#172127` |
| Notes under the current song | `#10181D` |
| Area behind the page | `#26333B` |
| Add songs panel | `#202C34` |
| Hovered row | `#2A3942` |
| Text | `#E6ECEE` |
| Secondary text | `#93A5AE` |
| Outlines | `#6A7F8A` |
| Current song | `#E8BC3A` with `#172127` text |
| Errors and delete | `#F0908A` |
| Perform mode background | `#000000` |

The panels are dark slate, and the area behind the page is slightly lighter, so
the white sheet is less harsh than against today's near-black. Every text pairing
has a contrast ratio of at least 4.5:1.

- **Yellow means one thing: the song you are on.** Buttons, links, focus rings
  and selections never use it. The main button on a screen is light with dark
  text; others are outlined.
- **Font:** IBM Plex Sans KR, Regular and SemiBold (SIL Open Font License; ship
  the license file). SemiBold is for titles, the current song and "Add". It has
  full Hangul but no hanja or kana, so `font.ttf` stays as a fallback and no
  title that displays today turns into boxes.
- **Sizes:** body 16, secondary 14, panel title 19, setlist name 25, at the 16
  base. Everything scales together with the font size preference.
  These are letter sizes as in the mockups (1440 x 900). ImGui measures full line
  height, so match text to the mockups by eye rather than reusing the numbers.
- **Shape:** buttons and fields have 4 px corners. Rows run the full panel width
  with square corners. No pills, shadows or cards. Rows are 44 px high.
- **Labels:** sentence case. No all-caps headings.
- **Long names** end in "…". The tooltip shows the full name, never the path.
  "Show in folder" isn't added; the path appears only in error messages.
- **Icons:** redraw the few that remain on one grid with one stroke width. The
  folder icon is removed; an arrow is enough.

## Screens

### Setlists

![Setlists](2026-12-25-ui-redesign/setlists-home.png)

Folders expand in place, as today. **New setlist** creates one and opens it with
its name selected, with no dialog. **All songs** shows the library in the same
panel. The search field appears once there are more than 10 setlists.

The panel on the left replaces the tabs, toolbar and song details panel. It can
still be resized and hidden.

With no folder chosen yet, the only thing on screen is one "Choose your charts
folder" button, not two.

### A setlist

![A setlist](2026-12-25-ui-redesign/setlist.png)

- Clicking a song opens it and makes it current. There is no separate Play, Stop
  or Resume. Next and Previous continue through the setlist, as they do today.
- The current song shows its notes below it. Name, key, tempo and notes are
  edited by clicking them; empty ones show "Key", "BPM" or "Add notes" on hover.
- Drag to reorder. A line shows where the song will land. The grip appears on
  hover, over the number.
- Right-click: Rename, Move to top, Move to bottom, Remove.
- The page control at the bottom right has previous, page number (click to type
  one), next, and the zoom menu, which keeps every option it has now.
- Reopening the app returns to the last setlist and its song.

The **…** menu replaces the menu bar. It holds actions for the open setlist
first, then the library folder, page thumbnails and Preferences. All current
keyboard shortcuts keep working and are shown beside their menu items. Ctrl+B
hides the panel; a small button at the top left brings it back. Ctrl+I, which
toggled the removed details panel, now shows or hides the notes.

### Adding songs

![Adding songs](2026-12-25-ui-redesign/add-songs.png)

- Opens beside the setlist, so both are visible.
- **Add**, double-click or Enter puts the song at the end. Dragging puts it where
  you drop it. Songs already present say "In setlist" and can be added again.
- A single click previews the chart. **Done** or Esc returns to the song you were
  on.
- Search matches words in the name in any order, best match first, instead of
  scattered letters.
- An empty setlist opens with this panel already showing.
- In a narrow window, this panel covers the page instead of squeezing it.

### Perform

![Perform](2026-12-25-ui-redesign/perform.png)

- Covers the whole screen, not just the window. Esc or F5 leaves.
- Shows two pages when both fit at full height, otherwise one. Preferences can
  turn two pages off.
- With two pages, a turn moves two pages. Pages from different songs never appear
  together, so a last odd page stands alone. Going back into the previous song
  shows its last pages.
- The bar shows song, key and tempo, notes on one line, and the next song. If the
  notes don't fit, N opens them above the bar; N or a page turn closes them.
  U still hides the next song.
- The Exit button appears when the mouse moves, in the bar, never over the page.
- Held pedals still don't repeat. Clicking the left or right half still turns.
- Without a setlist, it shows just the open chart and its name.

### Preferences

Changes apply and save at once, so there is one **Done** button. Options: font
size (applies immediately, no restart), two pages, show next song, reopen last
setlist, and save setlists automatically. Panel visibility moves out; it is
already in the menu.

## Behavior

### Remembered song details

The app keeps the latest key, tempo and notes for each chart, identified by its
full file path. Adding a song fills them in. Editing them in a setlist changes
that setlist and what the next use starts with; **other setlists don't change**.
Renaming a song stays within its setlist.

The first time the new version opens existing setlists, it learns from them. If a
chart appears more than once, the last nonempty value in file order wins.

These are stored in the same file as the setlists, as format `SETLISTS_V5`. All
older versions still load. An older app won't open a V5 file, but it already
preserves files it can't read. Before first replacing a V4 file, the app keeps a
copy as `setlists.dat.v4`.

### Undo

Ctrl+Z undoes and Ctrl+Shift+Z or Ctrl+Y redoes: add, remove, reorder, clear,
delete, duplicate, rename, folder changes, and finished edits to song details.
While typing, they apply to the text field. At least 50 steps are kept until the
app closes. On macOS the shortcut is Cmd.

Removing or deleting shows "Removed Amazing Grace" with an **Undo** button for
six seconds. This replaces the "This cannot be undone" confirmations. Undo never
changes the open page unless its song no longer exists in the setlist.

### Problems

- A chart that has moved stays in the setlist, dimmed, with "File not found".
  Clicking it gives the path. Next still skips it and says so.
- Failed saves stay visible until a save works. Successful saves show nothing.
- The unreadable-file and unsaved-changes prompts keep their behavior.

## Building it

Three stages, each usable on its own:

1. **Look:** colors, fonts, icons, labels, row and button styles, Preferences.
2. **Setlists:** the new panel, adding songs, remembered details, undo.
3. **Perform:** full screen, two pages, the bar.

Constraints:

- C++20, Dear ImGui, PDFium, GLFW and OpenGL on Windows and macOS, as now.
- **macOS full screen:** the app deliberately avoids the native kind because it
  can stop accepting input (`src/macos_window.mm`). Use a borderless window that
  covers the display instead. If that proves unreliable, fill the window as today.
- Two pages need a second page texture; today `PdfViewer` holds one. Prepare the
  next pages early so turns don't wait.
- Setlist, undo, search and paired-page logic belong in the core library, tested
  without a window. Existing tests must keep passing.
- New tests: V1 to V4 files load and convert unchanged; details are remembered
  without affecting other setlists; undo and redo restore every listed edit; page
  turns with odd, even and single-page songs in both directions.
- Check each stage with screenshots at small, normal and large font sizes, and
  with Korean titles. The macOS and Windows full-screen behavior and a real pedal
  need a check on real machines.

Left to the builder: file layout, how undo stores its history, animation (none is
required), and exact spacing not shown in the mockups.

## Decisions made on your behalf

These weren't discussed. Change any of them:

1. Two-page view turns two pages at a time.
2. Editing a song's details doesn't change other setlists.
3. The menu bar becomes a **…** menu.
4. Undo replaces the delete confirmations.
