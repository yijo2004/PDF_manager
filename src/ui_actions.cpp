#include "ui_actions.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>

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
    SetSaveStatus(ctx.ui, ok);
    return ok;
}

bool LoadSetlistsNow(AppContext &ctx)
{
    bool ok = ctx.setlists.LoadFromFile(SetlistManager::GetDefaultSavePath());
    if (ok)
    {
        ctx.ui.selectedSetlistIndex =
            ctx.setlists.GetSetlistCount() > 0 ? 0 : -1;
        ctx.ui.selectedItemIndex = -1;
        ctx.ui.setlistEditorOpen = false;
        ctx.ui.setlistsDirty = false;
    }
    SetSaveStatus(ctx.ui, ok);
    return ok;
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
        ctx.ui.sidebarTab = SidebarTab::Library;
    }
}

void RefreshLibrary(AppContext &ctx) { ctx.library.Refresh(); }

void OpenLibraryFile(AppContext &ctx, size_t libraryIndex)
{
    const auto &files = ctx.library.GetFiles();
    if (libraryIndex >= files.size())
        return;

    const PdfEntry &entry = files[libraryIndex];
    if (ctx.viewer.GetFilepath() == entry.fullPath &&
        !ctx.setlists.IsActive())
        return;

    ctx.setlists.Deactivate();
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

bool PlaySetlist(AppContext &ctx, int setlistIndex, int itemIndex)
{
    if (setlistIndex < 0 || itemIndex < 0)
        return false;
    bool ok = ctx.setlists.JumpToItem(static_cast<size_t>(setlistIndex),
                                      static_cast<size_t>(itemIndex),
                                      ctx.viewer);
    if (ok)
        SyncSelectionToPlayback(ctx);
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
        ctx.setlists.Next(ctx.viewer);
    else
        ctx.viewer.NextPage();
}

void GoPrevious(AppContext &ctx)
{
    if (ctx.setlists.IsActive())
        ctx.setlists.Previous(ctx.viewer);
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

std::string TodayIso()
{
    std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &local);
    return buf;
}

bool IsValidIsoDate(const std::string &iso)
{
    int y = 0, m = 0, d = 0;
    if (iso.size() != 10 || std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) != 3)
        return false;
    return y >= 1970 && y < 3000 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

std::string FormatDate(const std::string &iso)
{
    if (!IsValidIsoDate(iso))
        return iso;
    int y = 0, m = 0, d = 0;
    std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d);
    std::tm tm{};
    tm.tm_year = y - 1900;
    tm.tm_mon = m - 1;
    tm.tm_mday = d;
    tm.tm_hour = 12;
    std::mktime(&tm);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%a, %b %d", &tm);
    return buf;
}
