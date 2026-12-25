#include "ui_actions.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <vector>

#include "file_dialog.h"
#include "imgui.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"

// -----------------------------------------------------------------------------
// Persistence
// -----------------------------------------------------------------------------

static void SetSaveStatus(AppUiState &ui, bool ok)
{
    ui.saveStatusVisible = true;
    ui.saveStatusOk = ok;
    ui.saveStatusTimer = 2.5f;
}

void MarkSetlistsDirty(AppUiState &ui)
{
    ui.setlistsDirty = true;
    ui.setlistsDirtyAt = ImGui::GetTime();
}

bool SaveSetlistsNow(AppContext &ctx)
{
    bool ok = ctx.setlists.SaveToFile(SetlistManager::GetDefaultSavePath());
    if (ok)
        ctx.ui.setlistsDirty = false;
    else
        ctx.ui.setlistsDirtyAt = ImGui::GetTime(); // don't retry every frame
    SetSaveStatus(ctx.ui, ok);
    return ok;
}

bool ConfirmExit(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    ui.exitRequested = false;
    if (!ui.setlistsDirty || ui.discardOnExit)
        return true;
    if (ui.autoSaveSetlists && SaveSetlistsNow(ctx))
        return true;

    // The prompt isn't drawn in performance mode.
    if (ui.performMode)
        ExitPerformMode(ctx);
    ui.unsavedPromptOpen = true;
    return false;
}

void TickAutosave(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (ui.setlistsDirty && ui.autoSaveSetlists &&
        ImGui::GetTime() - ui.setlistsDirtyAt > 1.5)
        SaveSetlistsNow(ctx);
}

// -----------------------------------------------------------------------------
// Library / document
// -----------------------------------------------------------------------------

void OpenLibraryFolder(AppContext &ctx)
{
    std::string folderPath = FileDialog::OpenFolder();
    if (!folderPath.empty() && ctx.library.LoadFolder(folderPath))
    {
        ctx.ui.sidebarVisible = true;
        ctx.ui.sidebarTab = SidebarTab::Songs;
    }
}

void RefreshLibrary(AppContext &ctx) { ctx.library.Refresh(); }

void OpenLibraryFile(AppContext &ctx, size_t libraryIndex)
{
    const auto &files = ctx.library.GetFiles();
    if (libraryIndex >= files.size())
        return;

    const PdfEntry &entry = files[libraryIndex];

    // Showing a song from the library ends setlist playback.
    ctx.setlists.Deactivate();
    ctx.ui.selectedItemIndex = -1;
    if (ctx.viewer.GetFilepath() != entry.fullPath)
        ctx.viewer.Load(entry.fullPath);
}

void CloseDocument(AppContext &ctx)
{
    ctx.setlists.Deactivate();
    ctx.viewer.Close();
    if (ctx.ui.performMode)
        ExitPerformMode(ctx);
}

// -----------------------------------------------------------------------------
// Playback
// -----------------------------------------------------------------------------

static void ShowUnopenedSongs(AppUiState &ui,
                              const std::vector<std::string> &names)
{
    if (names.empty())
        return;
    ui.notice = "Can't open " + DisplayName(names.front());
    if (names.size() > 1)
        ui.notice += " and " + std::to_string(names.size() - 1) + " more";
    ui.noticeUntil = ImGui::GetTime() + 5.0;
}

bool PlaySetlist(AppContext &ctx, int setlistIndex, int itemIndex)
{
    if (setlistIndex < 0 || itemIndex < 0)
        return false;
    bool ok = ctx.setlists.JumpToItem(static_cast<size_t>(setlistIndex),
                                      static_cast<size_t>(itemIndex),
                                      ctx.viewer);
    if (ok)
        SyncSelectionToPlayback(ctx);
    else if (const Setlist *sl =
                 ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex));
             sl && static_cast<size_t>(itemIndex) < sl->GetItemCount())
        ShowUnopenedSongs(
            ctx.ui, {sl->GetItems()[static_cast<size_t>(itemIndex)].name});
    return ok;
}

void StopSetlist(AppContext &ctx)
{
    ctx.setlists.Deactivate();
    if (ctx.ui.performMode)
        ExitPerformMode(ctx);
}

bool CanGoNext(const AppContext &ctx)
{
    if (!ctx.viewer.IsLoaded())
        return false;
    return ctx.setlists.IsActive() ? ctx.setlists.CanGoNext(ctx.viewer)
                                   : ctx.viewer.CanGoNext();
}

bool CanGoPrevious(const AppContext &ctx)
{
    if (!ctx.viewer.IsLoaded())
        return false;
    return ctx.setlists.IsActive() ? ctx.setlists.CanGoPrevious(ctx.viewer)
                                   : ctx.viewer.CanGoPrevious();
}

void GoNext(AppContext &ctx)
{
    if (ctx.setlists.IsActive())
    {
        ctx.setlists.Next(ctx.viewer);
        ShowUnopenedSongs(ctx.ui, ctx.setlists.GetUnopenedSongs());
    }
    else
        ctx.viewer.NextPage();
}

void GoPrevious(AppContext &ctx)
{
    if (ctx.setlists.IsActive())
    {
        ctx.setlists.Previous(ctx.viewer);
        ShowUnopenedSongs(ctx.ui, ctx.setlists.GetUnopenedSongs());
    }
    else
        ctx.viewer.PreviousPage();
}

void EnterPerformMode(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;

    // Make sure something is playing: the active setlist, else the selected
    // setlist (from the selected song), else just the open document.
    if (!ctx.setlists.IsActive() && ui.selectedSetlistIndex >= 0)
    {
        const Setlist *sl = ctx.setlists.GetSetlist(
            static_cast<size_t>(ui.selectedSetlistIndex));
        if (sl && sl->GetItemCount() > 0)
        {
            int start = ui.selectedItemIndex >= 0 ? ui.selectedItemIndex : 0;
            PlaySetlist(ctx, ui.selectedSetlistIndex, start);
        }
    }

    if (!ctx.viewer.IsLoaded())
        return;

    ui.performMode = true;
    ui.perfLastActivity = ImGui::GetTime();
}

void ExitPerformMode(AppContext &ctx) { ctx.ui.performMode = false; }

void SyncSelectionToPlayback(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    const int activeSetlist = ctx.setlists.IsActive()
                                  ? ctx.setlists.GetActiveSetlistIndex()
                                  : -1;
    const int activeItem =
        ctx.setlists.IsActive() ? ctx.setlists.GetActiveItemIndex() : -1;

    if (activeSetlist != ui.lastActiveSetlist ||
        activeItem != ui.lastActiveItem)
    {
        ui.lastActiveSetlist = activeSetlist;
        ui.lastActiveItem = activeItem;
        if (activeSetlist >= 0 && activeItem >= 0)
        {
            ui.selectedSetlistIndex = activeSetlist;
            ui.selectedItemIndex = activeItem;
        }
    }
}

bool GetInspectorTarget(const AppContext &ctx, int &setlistIndex,
                        int &itemIndex)
{
    const AppUiState &ui = ctx.ui;
    const Setlist *sl = ctx.setlists.GetSetlist(
        static_cast<size_t>((std::max)(0, ui.selectedSetlistIndex)));
    if (ui.selectedSetlistIndex >= 0 && sl && ui.selectedItemIndex >= 0 &&
        ui.selectedItemIndex < static_cast<int>(sl->GetItemCount()))
    {
        setlistIndex = ui.selectedSetlistIndex;
        itemIndex = ui.selectedItemIndex;
        return true;
    }
    if (ctx.setlists.IsActive())
    {
        setlistIndex = ctx.setlists.GetActiveSetlistIndex();
        itemIndex = ctx.setlists.GetActiveItemIndex();
        return true;
    }
    return false;
}

// -----------------------------------------------------------------------------
// Formatting
// -----------------------------------------------------------------------------

std::string DisplayName(const std::string &name)
{
    if (name.size() > 4)
    {
        std::string ext = name.substr(name.size() - 4);
        for (char &c : ext)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".pdf")
            return name.substr(0, name.size() - 4);
    }
    return name;
}
