# PDF Manager

PDF Manager is a desktop PDF viewer and setlist manager built with C++20,
Dear ImGui, PDFium, GLFW, and OpenGL 3.

## Using the App

1. Choose the folder with your charts. Every PDF in it becomes a song.
2. Make a setlist with **New setlist**, then add songs from the list beside it:
   click a song to look at it, press **Add** or double-click to put it at the
   end, or drag it to where you want it.
3. Group setlists with **New folder**, and drag a setlist onto a folder to move
   it. Search looks through the names of setlists and the songs in them.
4. Click a song to open it. Its name, key, tempo and notes are in **Song
   details** on the right; Tab moves to the next field. Key, tempo and notes are
   remembered for the next time you add that chart.
5. Press **Perform** (F5) to show the chart, with your notes and the songs of the
   setlist on the right. Click a song there to go to it.

| Key | Action |
| --- | --- |
| Left / Right, Page Up / Page Down | Turn the page, through the whole setlist |
| Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y | Undo, redo |
| Delete | Remove the song you last clicked from the setlist |
| Ctrl+B, Ctrl+I | Show or hide the left panel, the song details |
| Ctrl+S, Ctrl+O, Ctrl+, | Save, choose charts folder, Preferences |
| F5 | Start or leave Perform |

In Perform, Space and Up / Down also turn pages, as does clicking the left or
right half of the chart. F fills the whole screen or goes back to the window, N
hides the notes, and U hides the next song. **Exit** or Esc leaves. On macOS, use Cmd instead of Ctrl.

Setlists are saved in a format that older versions of the app can't open. The
first save keeps the old file next to the new one, as `setlists.dat.v4`.

## Supported Platforms

| Platform | Architecture | Toolchain |
| --- | --- | --- |
| macOS 13 or later | Apple Silicon (`arm64`) | Xcode Command Line Tools |
| Windows | 64-bit (`x64`) | Visual Studio 2022 |

Linux and Intel macOS builds are not currently configured.

## Dependencies

The repository includes the Dear ImGui sources used by both platforms. Other
dependencies are handled differently:

- **macOS:** CMake downloads pinned GLFW 3.4 and ARM64 PDFium archives during
  the first configure. Internet access is therefore required for a clean build.
- **Windows:** GLFW headers/libraries and PDFium headers/import library are read
  from `vendor/`. The runtime `pdfium.dll` is stored at the repository root.

The interface uses IBM Plex Sans KR from `src/assets/fonts/`, with `font.ttf` at
the repository root for characters it lacks. CMake packages the fonts and the
PDFium runtime with the application automatically.

## Build on macOS

Install CMake and the Xcode Command Line Tools first:

```sh
xcode-select --install
brew install cmake
```

The macOS generator is single-configuration, so Debug and Release use separate
build directories.

### Debug

```sh
cmake -S . -B build-macos-debug \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build-macos-debug --target PdfApp --parallel
open "build-macos-debug/PDF Manager.app"
```

### Release

```sh
cmake -S . -B build-macos-release \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build-macos-release --target PdfApp --parallel
open "build-macos-release/PDF Manager.app"
```

The result is a self-contained application bundle containing the fonts and
`libpdfium.dylib`:

```text
build-macos-<configuration>/PDF Manager.app
```

The build adjusts the PDFium runtime path and applies an ad-hoc signature. This
is suitable for local use; distributing the app requires a Developer ID
signature and notarization.

## Build on Windows

Install CMake and Visual Studio 2022 with the **Desktop development with C++**
workload. Run these commands from PowerShell. Visual Studio is a
multi-configuration generator, so Debug and Release share one build directory.

### Configure

```powershell
cmake -S . -B build-windows -G "Visual Studio 17 2022" -A x64
```

### Debug

```powershell
cmake --build build-windows --config Debug --target PdfApp --parallel
.\build-windows\Debug\PdfApp.exe
```

### Release

```powershell
cmake --build build-windows --config Release --target PdfApp --parallel
.\build-windows\Release\PdfApp.exe
```

CMake copies `pdfium.dll` and the fonts beside the executable after each
build.

## Tests

Setlists, the library scan, file paths, and PDF loading have unit tests that need
no window, PDFium, or downloads (`tests/fakes/` stands in for PDFium and OpenGL). On Windows and macOS they are built along with
the app when no `--target` is given. To build only the tests, on any platform:

```sh
cmake -S . -B build/tests -DPDF_MANAGER_BUILD_APP=OFF
cmake --build build/tests --config Debug
ctest --test-dir build/tests -C Debug --output-on-failure
```

GitHub Actions builds the app and runs the tests on Windows and macOS, and runs
the tests on Linux, on every push (`.github/workflows/build.yml`).

## Debug and Release Differences

- **Debug** prioritizes debugging: compiler optimizations are reduced and debug
  information is generated. It is larger and slower but easier to inspect in a
  debugger.
- **Release** enables compiler optimizations and is the appropriate build for
  normal use and distribution testing.
- PDFium is a prebuilt dependency on both platforms; selecting Debug does not
  rebuild PDFium as a debug library.

## Platform Behavior Differences

- Both platforms use native file and folder dialogs.
- On macOS, the green window button uses zoom/maximize instead of native
  fullscreen Space. Native fullscreen can leave the deprecated NSOpenGL/GLFW
  surface rendering without functional keyboard or mouse input on current
  macOS versions.
- In full screen, Perform covers the screen with a borderless window on both
  platforms, for the same reason. On macOS it also hides the Dock and menu bar.
- On Windows, menus and tooltips can extend past the edge of the main window. On
  macOS they stay inside it.
- macOS produces an application bundle named `PDF Manager.app`; Windows
  produces `PdfApp.exe`.

## Repository Layout

```text
src/                 Application source
tests/               Unit tests
macos/               macOS bundle metadata
vendor/imgui/        Dear ImGui source and backends
vendor/glfw/         Windows GLFW headers and libraries
vendor/pdfium/       Windows PDFium headers and import library
src/assets/fonts/    UI fonts and their license
font.ttf             Fallback font for other characters
pdfium.dll           Windows PDFium runtime
CMakeLists.txt       Cross-platform build configuration
```
