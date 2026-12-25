#include "ui_actions.h"

#include <cstdio>
#include <filesystem>
#include <system_error>
#include <vector>

#include "file_dialog.h"
#include "imgui.h"
#include "path_utils.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "setlist_history.h"
#include "song_search.h"

// -----------------------------------------------------------------------------
// Editing
// -----------------------------------------------------------------------------

void MarkSetlistsDirty(AppUiState &ui)
{
    ui.setlistsDirty = true;
    ui.setlistsRevision++;
    ui.setlistsDirtyAt = ImGui::GetTime();
}

void CommitEdit(AppContext &ctx, const std::string &label, bool offerUndo)
{
    AppUiState &ui = ctx.ui;
    ctx.history.Commit(label);
    MarkSetlistsDirty(ui);
    ui.pendingEdit.clear();
    ui.undoMessage = offerUndo ? label : "";
    ui.undoMessageUntil = ImGui::GetTime() + 6.0;
    ui.missingFilesStale = true;
    if (!offerUndo)
        ui.removedCurrentId = 0;
}

void NoteTyping(AppContext &ctx, const std::string &label)
{
    if (ctx.ui.pendingEdit != label)
        CommitTyping(ctx);
    ctx.ui.pendingEdit = label;
    MarkSetlistsDirty(ctx.ui);
}

void CommitTyping(AppContext &ctx)
{
    if (!ctx.ui.pendingEdit.empty())
        CommitEdit(ctx, ctx.ui.pendingEdit);
}

void RevertTyping(AppContext &ctx)
{
    if (ctx.ui.pendingEdit.empty())
        return;
    ctx.history.Revert();
    ctx.ui.pendingEdit.clear();
    MarkSetlistsDirty(ctx.ui);
}

/** Tidy up after undo or redo, when any setlist or song may have changed. */
static void AfterTravel(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    ui.undoMessage.clear();
    ui.missingFilesStale = true;
    MarkSetlistsDirty(ui);

    // Bringing back the song whose page is still open makes it current again.
    int index = -1;
    const Setlist *setlist = OpenedSetlist(ctx, &index);
    if (!setlist || ctx.setlists.IsActive() || ui.previewing ||
        ui.removedCurrentId == 0)
        return;
    const int item = setlist->FindItemById(ui.removedCurrentId);
    if (item >= 0 && setlist->GetItems()[static_cast<size_t>(item)].fullPath ==
                         ctx.viewer.GetFilepath())
        ctx.setlists.SetActiveItem(static_cast<size_t>(index),
                                   static_cast<size_t>(item));
}

void UndoEdit(AppContext &ctx)
{
    CommitTyping(ctx);
    if (!ctx.history.Undo().empty())
        AfterTravel(ctx);
}

void RedoEdit(AppContext &ctx)
{
    CommitTyping(ctx);
    if (!ctx.history.Redo().empty())
        AfterTravel(ctx);
}

// -----------------------------------------------------------------------------
// Persistence
// -----------------------------------------------------------------------------

bool SaveSetlistsNow(AppContext &ctx)
{
    const bool ok = ctx.setlists.SaveToFile(SetlistManager::GetDefaultSavePath());
    if (ok)
        ctx.ui.setlistsDirty = false;
    else
        ctx.ui.setlistsDirtyAt = ImGui::GetTime(); // don't retry every frame
    ctx.ui.saveFailed = !ok;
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
// Library and setlists
// -----------------------------------------------------------------------------

void ShowNotice(AppUiState &ui, const std::string &text)
{
    ui.notice = text;
    ui.noticeUntil = ImGui::GetTime() + 5.0;
}

void NoticeUnreadableFiles(AppContext &ctx)
{
    if (ctx.library.HasUnreadableFiles())
        ShowNotice(ctx.ui, "Some files in the charts folder can't be read");
}

void OpenLibraryFolder(AppContext &ctx)
{
    std::string folderPath;
    if (!FileDialog::OpenFolder(folderPath))
        ShowNotice(ctx.ui, "The folder picker can't be opened");
    if (folderPath.empty() || !ctx.library.LoadFolder(folderPath))
        return;
    NoticeUnreadableFiles(ctx);
    ctx.ui.panelVisible = true;
    // Stay with a setlist that is being filled; otherwise show the songs.
    if (!ctx.ui.addSongsOpen)
        ctx.ui.panelView = PanelView::AllSongs;
}

void RefreshLibrary(AppContext &ctx)
{
    ctx.library.Refresh();
    NoticeUnreadableFiles(ctx);
    ctx.ui.missingFilesStale = true;
}

/** Open a chart unless it is open already. Says so if that fails. */
static bool LoadChart(AppContext &ctx, const PdfEntry &entry)
{
    if (ctx.viewer.GetFilepath() == entry.fullPath ||
        ctx.viewer.Load(entry.fullPath))
        return true;
    ShowNotice(ctx.ui, "Can't open " + DisplayName(entry.filename));
    return false;
}

void OpenLibraryFile(AppContext &ctx, size_t libraryIndex)
{
    const auto &files = ctx.library.GetFiles();
    if (libraryIndex < files.size() && LoadChart(ctx, files[libraryIndex]))
        ctx.setlists.Deactivate();
}

/** Close the chart; no song is current any more. */
static void CloseChart(AppContext &ctx)
{
    ctx.setlists.Deactivate();
    ctx.viewer.Close();
}

void CloseDocument(AppContext &ctx)
{
    CloseChart(ctx);
    if (ctx.ui.performMode)
        ExitPerformMode(ctx);
}

Setlist *OpenedSetlist(AppContext &ctx, int *index)
{
    const int found = ctx.setlists.FindSetlistById(ctx.ui.openSetlistId);
    if (index)
        *index = found;
    return found >= 0 ? ctx.setlists.GetSetlist(static_cast<size_t>(found))
                      : nullptr;
}

/** Make the last used song current, or the first one that can be opened. */
static void OpenAnySong(AppContext &ctx, int index)
{
    const Setlist *setlist = ctx.setlists.GetSetlist(static_cast<size_t>(index));
    if (!setlist)
        return;
    const int count = static_cast<int>(setlist->GetItemCount());
    if (ctx.setlists.GetLastPlayedSetlistIndex() == index)
    {
        const int last = ctx.setlists.GetLastPlayedItemIndex();
        if (last < count && PlaySetlist(ctx, index, last))
            return;
    }
    for (int i = 0; i < count; i++)
    {
        if (PlaySetlist(ctx, index, i))
            return;
    }
}

/**
 * Make sure the current song belongs to this setlist. If none of its songs can
 * be opened, close the chart rather than leave another setlist's on screen.
 */
static void PlayOnly(AppContext &ctx, int index)
{
    if (ctx.setlists.GetActiveSetlistIndex() == index)
        return;
    OpenAnySong(ctx, index);
    if (ctx.setlists.GetActiveSetlistIndex() != index)
        CloseChart(ctx);
}

/** Go back from a previewed chart to the current song, if there is one. */
static void EndPreview(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (!ui.previewing)
        return;
    ui.previewing = false;
    if (PlaySetlist(ctx, ctx.setlists.GetActiveSetlistIndex(),
                    ctx.setlists.GetActiveItemIndex()))
    {
        ctx.viewer.GoToPage(ui.previewReturnPage);
        return;
    }
    CloseChart(ctx);
}

void OpenSetlist(AppContext &ctx, int index)
{
    AppUiState &ui = ctx.ui;
    const Setlist *setlist =
        index >= 0 ? ctx.setlists.GetSetlist(static_cast<size_t>(index)) : nullptr;
    if (!setlist)
        return;

    ui.panelVisible = true;
    ui.panelView = PanelView::Setlist;
    ui.openSetlistId = setlist->GetId();
    ui.focusedItemId = 0;
    ui.missingFilesStale = true;
    const bool empty = setlist->GetItemCount() == 0;
    EndPreview(ctx);
    PlayOnly(ctx, index);
    if (empty)
        OpenAddSongs(ctx);
}

void ShowHome(AppContext &ctx)
{
    if (ctx.ui.addSongsOpen)
        CloseAddSongs(ctx);
    if (ctx.ui.panelView == PanelView::Setlist)
    {
        const Setlist *setlist = OpenedSetlist(ctx);
        ctx.ui.homeFolder = setlist ? setlist->GetFolder() : "";
    }
    ctx.ui.panelVisible = true;
    ctx.ui.panelView = PanelView::Home;
}

int CreateSetlistAndOpen(AppContext &ctx, const std::string &folder)
{
    const size_t index = ctx.setlists.CreateSetlist("");
    ctx.setlists.MoveSetlistToFolder(index, folder);
    CommitEdit(ctx, "New setlist");
    OpenSetlist(ctx, static_cast<int>(index));
    ctx.ui.renameId = ctx.setlists.GetSetlist(index)->GetId();
    return static_cast<int>(index);
}

void DuplicateSetlist(AppContext &ctx, int index)
{
    const int copy = ctx.setlists.DuplicateSetlist(static_cast<size_t>(index));
    if (copy < 0)
        return;
    CommitEdit(ctx, "Duplicate setlist");
    if (ctx.ui.panelView == PanelView::Setlist)
        OpenSetlist(ctx, copy);
}

/** Id of the current song if it is in this setlist, or 0. */
static uint64_t CurrentSongIn(const AppContext &ctx, int index)
{
    const SetlistItem *item = ctx.setlists.GetActiveItem();
    return item && ctx.setlists.GetActiveSetlistIndex() == index ? item->id : 0;
}

void ClearSongs(AppContext &ctx, int index)
{
    const Setlist *setlist = ctx.setlists.GetSetlist(static_cast<size_t>(index));
    if (!setlist)
        return;
    const std::string label = "Cleared " + setlist->GetName();
    ctx.ui.removedCurrentId = CurrentSongIn(ctx, index);
    ctx.setlists.ClearSetlist(static_cast<size_t>(index));
    CommitEdit(ctx, label, true);
}

void MoveSetlist(AppContext &ctx, int index, const std::string &folder)
{
    const Setlist *setlist = ctx.setlists.GetSetlist(static_cast<size_t>(index));
    if (setlist && setlist->GetFolder() != folder &&
        ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(index), folder))
        CommitEdit(ctx, "Move setlist");
}

void DeleteSetlist(AppContext &ctx, int index)
{
    const Setlist *setlist = ctx.setlists.GetSetlist(static_cast<size_t>(index));
    if (!setlist)
        return;
    const std::string label = "Deleted " + setlist->GetName();
    if (setlist->GetId() == ctx.ui.openSetlistId)
        ShowHome(ctx);
    ctx.ui.removedCurrentId = CurrentSongIn(ctx, index);
    ctx.setlists.RemoveSetlist(static_cast<size_t>(index));
    CommitEdit(ctx, label, true);
}

void CreateFolderAndRename(AppContext &ctx, int setlistToMove)
{
    const int folder = ctx.setlists.CreateFolder("");
    const std::string name =
        ctx.setlists.GetFolders()[static_cast<size_t>(folder)].name;
    if (setlistToMove >= 0)
        ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(setlistToMove),
                                         name);
    CommitEdit(ctx, "New folder");
    ShowHome(ctx);
    ctx.ui.homeFolder = name;
    ctx.ui.renameFolder = name;
}

void DeleteFolder(AppContext &ctx, const std::string &name)
{
    const int index = ctx.setlists.FindFolder(name);
    if (index >= 0 && ctx.setlists.RemoveFolder(static_cast<size_t>(index)))
        CommitEdit(ctx, "Deleted " + name, true);
}

void TogglePanel(AppContext &ctx)
{
    if (ctx.ui.panelVisible && ctx.ui.addSongsOpen)
        CloseAddSongs(ctx);
    ctx.ui.panelVisible = !ctx.ui.panelVisible;
}

void MoveSong(AppContext &ctx, int setlistIndex, int from, int to)
{
    if (ctx.setlists.MoveItem(static_cast<size_t>(setlistIndex),
                              static_cast<size_t>(from), static_cast<size_t>(to)))
        CommitEdit(ctx, "Move song");
}

void RemoveSong(AppContext &ctx, int setlistIndex, int itemIndex)
{
    const Setlist *setlist =
        ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex));
    if (!setlist || itemIndex < 0 ||
        itemIndex >= static_cast<int>(setlist->GetItemCount()))
        return;
    const SetlistItem &item = setlist->GetItems()[static_cast<size_t>(itemIndex)];
    const std::string label = "Removed " + DisplayName(item.name);
    ctx.ui.removedCurrentId =
        CurrentSongIn(ctx, setlistIndex) == item.id ? item.id : 0;
    ctx.setlists.RemoveItem(static_cast<size_t>(setlistIndex),
                            static_cast<size_t>(itemIndex));
    CommitEdit(ctx, label, true);
}

void RestoreSession(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    const auto &setlists = ctx.setlists.GetSetlists();
    int index = -1;
    for (size_t i = 0; i < setlists.size() && index < 0; i++)
    {
        if (!ui.lastSetlistName.empty() &&
            setlists[i].GetName() == ui.lastSetlistName)
            index = static_cast<int>(i);
    }
    // Prefer the saved position when several setlists share the name.
    if (ui.lastSetlistIndex >= 0 &&
        ui.lastSetlistIndex < static_cast<int>(setlists.size()) &&
        (index < 0 ||
         setlists[static_cast<size_t>(ui.lastSetlistIndex)].GetName() ==
             ui.lastSetlistName))
        index = ui.lastSetlistIndex;
    if (index < 0)
        return;

    const Setlist &setlist = setlists[static_cast<size_t>(index)];
    if (ui.lastItemIndex < static_cast<int>(setlist.GetItemCount()))
        PlaySetlist(ctx, index, ui.lastItemIndex);
    const bool addSongs = ui.addSongsOpen;
    OpenSetlist(ctx, index);
    ui.addSongsOpen = addSongs; // don't start with that panel open
}

bool SongFileMissing(AppContext &ctx, const std::string &fullPath)
{
    AppUiState &ui = ctx.ui;
    if (ui.missingFilesStale)
    {
        ui.missingFilesStale = false;
        ui.missingFiles.clear();
        if (const Setlist *setlist = OpenedSetlist(ctx))
        {
            for (const SetlistItem &item : setlist->GetItems())
            {
                std::error_code error;
                if (!std::filesystem::exists(PathFromUtf8(item.fullPath), error))
                    ui.missingFiles.insert(item.fullPath);
            }
        }
    }
    return ui.missingFiles.count(fullPath) > 0;
}

// -----------------------------------------------------------------------------
// Adding songs
// -----------------------------------------------------------------------------

void OpenAddSongs(AppContext &ctx)
{
    ctx.ui.addSongsOpen = true;
    ctx.ui.panelVisible = true;
    ctx.ui.focusedItemId = 0; // Delete shouldn't reach the setlist from there
    EndPreview(ctx);
}

void CloseAddSongs(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    ui.addSongsOpen = false;
    EndPreview(ctx);

    int index = -1;
    if (OpenedSetlist(ctx, &index))
        PlayOnly(ctx, index);
}

void PreviewSong(AppContext &ctx, size_t libraryIndex)
{
    const auto &files = ctx.library.GetFiles();
    if (libraryIndex >= files.size())
        return;
    const PdfEntry &entry = files[libraryIndex];
    if (ctx.viewer.GetFilepath() == entry.fullPath)
        return;
    const int page = ctx.viewer.GetCurrentPage();
    if (!LoadChart(ctx, entry))
        return;
    if (!ctx.ui.previewing)
        ctx.ui.previewReturnPage = page;
    ctx.ui.previewing = true;
}

void AddSong(AppContext &ctx, int setlistIndex, size_t position,
             size_t libraryIndex)
{
    const auto &files = ctx.library.GetFiles();
    if (setlistIndex < 0 || libraryIndex >= files.size())
        return;
    const PdfEntry &entry = files[libraryIndex];
    const std::string name = DisplayName(entry.filename);
    if (ctx.setlists.InsertItem(static_cast<size_t>(setlistIndex), position, name,
                                entry.fullPath))
        CommitEdit(ctx, "Add " + name);
}

// -----------------------------------------------------------------------------
// Pages
// -----------------------------------------------------------------------------

static void ShowUnopenedSongs(AppUiState &ui,
                              const std::vector<std::string> &names)
{
    if (names.empty())
        return;
    std::string text = "Can't open " + DisplayName(names.front());
    if (names.size() > 1)
        text += " and " + std::to_string(names.size() - 1) + " more";
    ShowNotice(ui, text);
}

bool PlaySetlist(AppContext &ctx, int setlistIndex, int itemIndex)
{
    if (setlistIndex < 0 || itemIndex < 0)
        return false;
    const Setlist *setlist =
        ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex));
    if (!setlist || itemIndex >= static_cast<int>(setlist->GetItemCount()))
        return false;
    const std::string name =
        setlist->GetItems()[static_cast<size_t>(itemIndex)].name;
    if (!ctx.setlists.JumpToItem(static_cast<size_t>(setlistIndex),
                                 static_cast<size_t>(itemIndex), ctx.viewer))
    {
        ShowUnopenedSongs(ctx.ui, {name});
        return false;
    }
    ctx.ui.previewing = false;
    return true;
}

/** Turning pages moves through the setlist, except while looking at a chart. */
static bool FollowsSetlist(const AppContext &ctx)
{
    return ctx.setlists.IsActive() && !ctx.ui.previewing;
}

bool CanGoNext(const AppContext &ctx)
{
    if (!ctx.viewer.IsLoaded())
        return false;
    return FollowsSetlist(ctx) ? ctx.setlists.CanGoNext(ctx.viewer)
                               : ctx.viewer.CanGoNext();
}

bool CanGoPrevious(const AppContext &ctx)
{
    if (!ctx.viewer.IsLoaded())
        return false;
    return FollowsSetlist(ctx) ? ctx.setlists.CanGoPrevious(ctx.viewer)
                               : ctx.viewer.CanGoPrevious();
}

void GoNext(AppContext &ctx)
{
    ctx.ui.perfNotesOpen = false;
    if (FollowsSetlist(ctx))
    {
        ctx.setlists.Next(ctx.viewer);
        ShowUnopenedSongs(ctx.ui, ctx.setlists.GetUnopenedSongs());
    }
    else
        ctx.viewer.NextPage();
}

void GoPrevious(AppContext &ctx)
{
    ctx.ui.perfNotesOpen = false;
    if (FollowsSetlist(ctx))
    {
        const std::string before = ctx.viewer.GetFilepath();
        ctx.setlists.Previous(ctx.viewer);
        // Start from the true last page. If the two songs differ in whether
        // they show pairs, the last page would otherwise be skipped.
        if (ctx.viewer.GetFilepath() != before)
        {
            ctx.viewer.SetPagesPerView(1);
            ctx.viewer.GoToPage(ctx.viewer.GetPageCount() - 1);
        }
        ShowUnopenedSongs(ctx.ui, ctx.setlists.GetUnopenedSongs());
    }
    else
        ctx.viewer.PreviousPage();
}

void PrepareNextSong(AppContext &ctx)
{
    const SetlistItem *next =
        FollowsSetlist(ctx) ? ctx.setlists.GetNextItem() : nullptr;
    ctx.viewer.Prepare(next ? next->fullPath : "");
}

void EnterPerformMode(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    // Nothing on the setlists screen says which setlist this would perform.
    if (ui.panelView == PanelView::Home)
        return;
    if (ui.addSongsOpen)
        CloseAddSongs(ctx);

    // Perform the setlist on screen, never one opened before it.
    int index = -1;
    if (ui.panelView == PanelView::Setlist && OpenedSetlist(ctx, &index))
        PlayOnly(ctx, index);

    if (!ctx.viewer.IsLoaded())
        return;

    ui.performMode = true;
    ui.perfNotesOpen = false;
    ui.perfLastActivity = ImGui::GetTime();
}

void ExitPerformMode(AppContext &ctx)
{
    ctx.ui.performMode = false;
    ctx.viewer.SetPagesPerView(1);
}

// -----------------------------------------------------------------------------
// Formatting
// -----------------------------------------------------------------------------

std::string DisplayName(const std::string &name)
{
    if (name.size() > 4 && HasPdfExtension(name))
        return ComposeHangul(name.substr(0, name.size() - 4));
    return ComposeHangul(name);
}
