#include "setlist_gen.h"

#include "path_utils.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

static uint64_t NewId()
{
    static uint64_t next = 0;
    return ++next;
}

Setlist::Setlist(const std::string &name) : m_name(name), m_id(NewId()) {}

void Setlist::AssignNewIds()
{
    m_id = NewId();
    for (SetlistItem &item : m_items)
        item.id = NewId();
}

bool Setlist::AddItem(const std::string &name, const std::string &fullPath)
{
    return InsertItem(m_items.size(), name, fullPath);
}

bool Setlist::InsertItem(size_t index, const std::string &name,
                         const std::string &fullPath)
{
    if (fullPath.empty())
        return false;

    index = (std::min)(index, m_items.size());
    m_items.insert(m_items.begin() + static_cast<std::ptrdiff_t>(index),
                   SetlistItem{{}, name, fullPath, NewId()});
    return true;
}

int Setlist::FindItemById(uint64_t id) const
{
    for (size_t i = 0; i < m_items.size(); i++)
    {
        if (m_items[i].id == id)
            return static_cast<int>(i);
    }
    return -1;
}

bool Setlist::RemoveItem(size_t index)
{
    if (index >= m_items.size())
        return false;

    m_items.erase(m_items.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool Setlist::MoveItem(size_t fromIndex, size_t toIndex)
{
    if (fromIndex >= m_items.size() || toIndex >= m_items.size())
        return false;

    if (fromIndex == toIndex)
        return true;

    SetlistItem item = m_items[fromIndex];
    m_items.erase(m_items.begin() + static_cast<std::ptrdiff_t>(fromIndex));
    m_items.insert(m_items.begin() + static_cast<std::ptrdiff_t>(toIndex), item);
    return true;
}

void Setlist::Clear()
{
    m_items.clear();
}

size_t SetlistManager::CreateSetlist(const std::string &name)
{
    std::string finalName = name;
    if (finalName.empty())
    {
        size_t number = m_setlists.size() + 1;
        const auto taken = [&](const Setlist &setlist) {
            return setlist.GetName() == finalName;
        };
        do
            finalName = "Setlist " + std::to_string(number++);
        while (std::any_of(m_setlists.begin(), m_setlists.end(), taken));
    }

    m_setlists.emplace_back(finalName);
    return m_setlists.size() - 1;
}

static int FindFolderIn(const std::vector<SetlistFolder> &folders,
                        const std::string &name)
{
    for (size_t i = 0; i < folders.size(); i++)
    {
        if (folders[i].name == name)
            return static_cast<int>(i);
    }
    return -1;
}

int SetlistManager::FindFolder(const std::string &name) const
{
    return FindFolderIn(m_folders, name);
}

static std::string UniqueFolderName(const std::vector<SetlistFolder> &folders,
                                    const std::string &requested,
                                    int ignoreIndex = -1)
{
    std::string base = requested.empty() ? "New Folder" : requested;
    std::string candidate = base;
    for (int n = 2;; n++)
    {
        bool taken = false;
        for (size_t i = 0; i < folders.size(); i++)
        {
            if (static_cast<int>(i) != ignoreIndex && folders[i].name == candidate)
                taken = true;
        }
        if (!taken)
            return candidate;
        candidate = base + " " + std::to_string(n);
    }
}

int SetlistManager::CreateFolder(const std::string &name)
{
    SetlistFolder folder;
    folder.name = UniqueFolderName(m_folders, name);
    m_folders.push_back(folder);
    return static_cast<int>(m_folders.size()) - 1;
}

bool SetlistManager::RenameFolder(size_t index, const std::string &name)
{
    if (index >= m_folders.size() || name.empty())
        return false;

    const std::string oldName = m_folders[index].name;
    const std::string newName =
        UniqueFolderName(m_folders, name, static_cast<int>(index));
    m_folders[index].name = newName;
    for (Setlist &setlist : m_setlists)
    {
        if (setlist.GetFolder() == oldName)
            setlist.SetFolder(newName);
    }
    return true;
}

bool SetlistManager::RemoveFolder(size_t index)
{
    if (index >= m_folders.size())
        return false;

    const std::string name = m_folders[index].name;
    for (Setlist &setlist : m_setlists)
    {
        if (setlist.GetFolder() == name)
            setlist.SetFolder("");
    }
    m_folders.erase(m_folders.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool SetlistManager::MoveSetlistToFolder(size_t setlistIndex,
                                         const std::string &folder)
{
    Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist || (!folder.empty() && FindFolder(folder) < 0))
        return false;

    setlist->SetFolder(folder);
    return true;
}

int SetlistManager::DuplicateSetlist(size_t index)
{
    if (index >= m_setlists.size())
        return -1;

    Setlist copy = m_setlists[index];
    copy.SetName(copy.GetName() + " (copy)");
    copy.AssignNewIds();
    const size_t newIndex = index + 1;
    m_setlists.insert(m_setlists.begin() + static_cast<std::ptrdiff_t>(newIndex),
                      std::move(copy));
    if (m_activeSetlistIndex >= static_cast<int>(newIndex))
        m_activeSetlistIndex++;
    if (m_lastPlayedSetlist >= static_cast<int>(newIndex))
        m_lastPlayedSetlist++;
    return static_cast<int>(newIndex);
}

const SongDetails *
SetlistManager::GetSongDetails(const std::string &fullPath) const
{
    const auto found = m_songDetails.find(fullPath);
    return found == m_songDetails.end() ? nullptr : &found->second;
}

bool SetlistManager::SetItemDetails(size_t setlistIndex, size_t itemIndex,
                                    const SongDetails &details)
{
    Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist || itemIndex >= setlist->GetItemCount())
        return false;

    SetlistItem &item = setlist->GetItemsMut()[itemIndex];
    // Remember only what changed: this copy may have older or missing details.
    SongDetails &remembered = m_songDetails[item.fullPath];
    if (details.key != item.key)
        remembered.key = details.key;
    if (details.bpm != item.bpm)
        remembered.bpm = details.bpm;
    if (details.notes != item.notes)
        remembered.notes = details.notes;
    if (remembered.IsEmpty())
        m_songDetails.erase(item.fullPath);
    item.SetDetails(details);
    return true;
}

bool SetlistManager::InsertItem(size_t setlistIndex, size_t position,
                                const std::string &name,
                                const std::string &fullPath)
{
    Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist)
        return false;

    position = (std::min)(position, setlist->GetItemCount());
    if (!setlist->InsertItem(position, name, fullPath))
        return false;
    if (const SongDetails *details = GetSongDetails(fullPath))
        setlist->GetItemsMut()[position].SetDetails(*details);

    if (static_cast<int>(setlistIndex) == m_activeSetlistIndex &&
        static_cast<int>(position) <= m_activeItemIndex)
        m_activeItemIndex++;
    return true;
}

const SetlistItem *SetlistManager::GetActiveItem() const
{
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist || m_activeItemIndex < 0 ||
        m_activeItemIndex >= static_cast<int>(setlist->GetItemCount()))
        return nullptr;
    return &setlist->GetItems()[static_cast<size_t>(m_activeItemIndex)];
}

int SetlistManager::FindSetlistById(uint64_t id) const
{
    for (size_t i = 0; i < m_setlists.size(); i++)
    {
        if (m_setlists[i].GetId() == id)
            return static_cast<int>(i);
    }
    return -1;
}

SetlistSnapshot SetlistManager::TakeSnapshot() const
{
    return {m_setlists, m_folders, m_songDetails};
}

void SetlistManager::RestoreSnapshot(const SetlistSnapshot &snapshot)
{
    const SetlistItem *activeItem = GetActiveItem();
    const uint64_t activeItemId = activeItem ? activeItem->id : 0;
    const Setlist *activeSetlist = GetActiveSetlist();
    const uint64_t activeSetlistId = activeSetlist ? activeSetlist->GetId() : 0;
    const Setlist *lastPlayed =
        m_lastPlayedSetlist >= 0
            ? GetSetlist(static_cast<size_t>(m_lastPlayedSetlist))
            : nullptr;
    const uint64_t lastPlayedId = lastPlayed ? lastPlayed->GetId() : 0;

    m_folders = snapshot.folders;
    m_setlists = snapshot.setlists;
    m_songDetails = snapshot.songDetails;

    m_lastPlayedSetlist = lastPlayedId ? FindSetlistById(lastPlayedId) : -1;
    if (!activeSetlistId)
        return;
    const int activeIndex = FindSetlistById(activeSetlistId);
    const int itemIndex =
        activeIndex >= 0 ? m_setlists[static_cast<size_t>(activeIndex)]
                               .FindItemById(activeItemId)
                         : -1;
    m_activeSetlistIndex = itemIndex >= 0 ? activeIndex : -1;
    m_activeItemIndex = itemIndex;
}

const SetlistItem *SetlistManager::GetNextItem() const
{
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist || m_activeItemIndex < 0)
        return nullptr;
    const size_t next = static_cast<size_t>(m_activeItemIndex) + 1;
    if (next >= setlist->GetItemCount())
        return nullptr;
    return &setlist->GetItems()[next];
}

bool SetlistManager::RemoveSetlist(size_t index)
{
    if (index >= m_setlists.size())
        return false;

    if (static_cast<int>(index) == m_activeSetlistIndex)
    {
        Deactivate();
    }
    else if (static_cast<int>(index) < m_activeSetlistIndex)
    {
        m_activeSetlistIndex--;
    }

    if (static_cast<int>(index) == m_lastPlayedSetlist)
        m_lastPlayedSetlist = -1;
    else if (static_cast<int>(index) < m_lastPlayedSetlist)
        m_lastPlayedSetlist--;

    m_setlists.erase(m_setlists.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool SetlistManager::RemoveItem(size_t setlistIndex, size_t itemIndex)
{
    Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist || itemIndex >= setlist->GetItemCount())
        return false;

    if (static_cast<int>(setlistIndex) == m_activeSetlistIndex)
    {
        const int removedIndex = static_cast<int>(itemIndex);
        if (removedIndex == m_activeItemIndex)
            Deactivate();
        else if (removedIndex < m_activeItemIndex)
            m_activeItemIndex--;
    }

    return setlist->RemoveItem(itemIndex);
}

bool SetlistManager::MoveItem(size_t setlistIndex,
                              size_t fromIndex,
                              size_t toIndex)
{
    Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist || fromIndex >= setlist->GetItemCount() ||
        toIndex >= setlist->GetItemCount())
        return false;

    if (static_cast<int>(setlistIndex) == m_activeSetlistIndex)
    {
        const int from = static_cast<int>(fromIndex);
        const int to = static_cast<int>(toIndex);
        if (m_activeItemIndex == from)
            m_activeItemIndex = to;
        else if (from < m_activeItemIndex && to >= m_activeItemIndex)
            m_activeItemIndex--;
        else if (from > m_activeItemIndex && to <= m_activeItemIndex)
            m_activeItemIndex++;
    }

    return setlist->MoveItem(fromIndex, toIndex);
}

bool SetlistManager::ClearSetlist(size_t setlistIndex)
{
    Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist)
        return false;

    if (static_cast<int>(setlistIndex) == m_activeSetlistIndex)
        Deactivate();
    setlist->Clear();
    return true;
}

Setlist *SetlistManager::GetSetlist(size_t index)
{
    if (index >= m_setlists.size())
        return nullptr;

    return &m_setlists[index];
}

const Setlist *SetlistManager::GetSetlist(size_t index) const
{
    if (index >= m_setlists.size())
        return nullptr;

    return &m_setlists[index];
}

const Setlist *SetlistManager::GetActiveSetlist() const
{
    if (m_activeSetlistIndex < 0 ||
        m_activeSetlistIndex >= static_cast<int>(m_setlists.size()))
        return nullptr;

    return &m_setlists[static_cast<size_t>(m_activeSetlistIndex)];
}

bool SetlistManager::SetActiveItem(size_t setlistIndex, size_t itemIndex)
{
    const Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist || itemIndex >= setlist->GetItemCount())
        return false;
    m_activeSetlistIndex = static_cast<int>(setlistIndex);
    m_activeItemIndex = static_cast<int>(itemIndex);
    return true;
}

void SetlistManager::Deactivate()
{
    if (m_activeSetlistIndex >= 0)
    {
        m_lastPlayedSetlist = m_activeSetlistIndex;
        m_lastPlayedItem = (std::max)(0, m_activeItemIndex);
    }
    m_activeSetlistIndex = -1;
    m_activeItemIndex = -1;
}

bool SetlistManager::JumpToItem(size_t setlistIndex,
                                size_t itemIndex,
                                DocumentViewer &viewer)
{
    if (setlistIndex >= m_setlists.size())
        return false;

    const Setlist &setlist = m_setlists[setlistIndex];
    if (itemIndex >= setlist.GetItemCount())
        return false;

    int previousSetlist = m_activeSetlistIndex;
    int previousItem = m_activeItemIndex;

    m_activeSetlistIndex = static_cast<int>(setlistIndex);
    m_activeItemIndex = static_cast<int>(itemIndex);

    if (!LoadActiveItem(viewer, m_activeItemIndex))
    {
        m_activeSetlistIndex = previousSetlist;
        m_activeItemIndex = previousItem;
        return false;
    }

    return true;
}

bool SetlistManager::LoadActiveItem(DocumentViewer &viewer, int itemIndex)
{
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist)
        return false;

    if (itemIndex < 0 ||
        itemIndex >= static_cast<int>(setlist->GetItemCount()))
        return false;

    const SetlistItem &item =
        setlist->GetItems()[static_cast<size_t>(itemIndex)];
    float currentZoom = viewer.GetZoom();
    if (!viewer.Load(item.fullPath))
        return false;
    viewer.SetZoom(currentZoom);

    m_activeItemIndex = itemIndex;
    return true;
}

bool SetlistManager::LoadNearestItem(DocumentViewer &viewer, int step)
{
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist)
        return false;

    const int count = static_cast<int>(setlist->GetItemCount());
    for (int i = m_activeItemIndex + step; i >= 0 && i < count; i += step)
    {
        if (LoadActiveItem(viewer, i))
            return true;
        m_unopenedSongs.push_back(
            setlist->GetItems()[static_cast<size_t>(i)].name);
    }
    return false;
}

bool SetlistManager::Next(DocumentViewer &viewer)
{
    m_unopenedSongs.clear();
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist)
        return false;

    if (viewer.IsLoaded() && viewer.CanGoNext())
    {
        viewer.NextPage();
        return true;
    }

    return LoadNearestItem(viewer, 1);
}

bool SetlistManager::Previous(DocumentViewer &viewer)
{
    m_unopenedSongs.clear();
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist)
        return false;

    if (viewer.IsLoaded() && viewer.CanGoPrevious())
    {
        viewer.PreviousPage();
        return true;
    }

    if (!LoadNearestItem(viewer, -1))
        return false;

    if (viewer.GetPageCount() > 0)
        viewer.GoToPage(viewer.GetPageCount() - 1);
    return true;
}

bool SetlistManager::CanGoNext(const DocumentViewer &viewer) const
{
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist)
        return false;

    if (viewer.IsLoaded() && viewer.CanGoNext())
        return true;

    int nextItem = m_activeItemIndex + 1;
    return nextItem < static_cast<int>(setlist->GetItemCount());
}

bool SetlistManager::CanGoPrevious(const DocumentViewer &viewer) const
{
    const Setlist *setlist = GetActiveSetlist();
    if (!setlist)
        return false;

    if (viewer.IsLoaded() && viewer.CanGoPrevious())
        return true;

    int prevItem = m_activeItemIndex - 1;
    return prevItem >= 0;
}

// =============================================================================
// Persistence
// =============================================================================
//
// File format (plain text, line-based):
//
//   SETLISTS_V5
//   SONG:<full_path>                    remembered details of a chart
//   KEY:<key>                           KEY, BPM and NOTES are optional and
//   BPM:<number>                        belong to the SONG or ITEM above them
//   NOTES:<text, with \n and \\ escaped>
//   FOLDER:<name>\t1                    the 1 is for older versions, which
//                                       could fold folders up
//   SETLIST:<name>
//   IN:<folder>
//   ITEM:<display_name>\t<full_path>
//   END
//
// V1 to V4 have no SONG lines.
//
// A path with a line break in it is escaped like NOTES, and its line starts with
// SONG_ESCAPED: or ITEM_ESCAPED: instead. Other paths are never escaped.
//

namespace
{
constexpr int kFileVersion = 5;

void RemoveIfPossible(const std::filesystem::path &path)
{
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

bool ReplaceSaveFile(const std::filesystem::path &temporaryPath,
                     const std::filesystem::path &destinationPath)
{
#ifdef _WIN32
    if (MoveFileExW(temporaryPath.c_str(), destinationPath.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
#else
    std::error_code renameError;
    std::filesystem::rename(temporaryPath, destinationPath, renameError);
    if (!renameError)
        return true;
#endif
    RemoveIfPossible(temporaryPath);
    return false;
}

/** Copy a file to the first free "<file><suffix>[-N]" name. */
bool BackUpFile(const std::filesystem::path &path, const std::string &suffix)
{
    std::error_code error;
    std::filesystem::path backup = path;
    backup += suffix;
    for (int n = 2; std::filesystem::exists(backup, error); n++)
    {
        backup = path;
        backup += suffix + "-" + std::to_string(n);
    }
    if (error || !std::filesystem::is_regular_file(path, error))
        return false;
    if (std::filesystem::copy_file(path, backup, error))
        return true;

    RemoveIfPossible(backup);
    return false;
}

/** Fields stored on one line can't contain the format's separators. */
std::string SingleLine(std::string text)
{
    for (char &c : text)
    {
        if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
    }
    return text;
}

std::string EscapeLines(const std::string &text)
{
    std::string escaped;
    escaped.reserve(text.size());
    for (char c : text)
    {
        if (c == '\\')
            escaped += "\\\\";
        else if (c == '\n')
            escaped += "\\n";
        else
            escaped += c;
    }
    return escaped;
}

std::string UnescapeLines(const std::string &escaped)
{
    std::string text;
    text.reserve(escaped.size());
    for (size_t i = 0; i < escaped.size(); i++)
    {
        const char next = i + 1 < escaped.size() ? escaped[i + 1] : '\0';
        if (escaped[i] == '\\' && (next == 'n' || next == '\\'))
        {
            text += next == 'n' ? '\n' : '\\';
            i++;
        }
        else
        {
            text += escaped[i];
        }
    }
    return text;
}

/** Write "<tag>:<before><path>", escaping the path if it needs that. */
void WritePath(std::ostream &out, const char *tag, const std::string &before,
               const std::string &path)
{
    if (path.find('\n') == std::string::npos)
        out << tag << ":" << before << path << "\n";
    else
        out << tag << "_ESCAPED:" << before << EscapeLines(path) << "\n";
}

void WriteDetails(std::ostream &out, const SongDetails &details)
{
    if (!details.key.empty())
        out << "KEY:" << SingleLine(details.key) << "\n";
    if (details.bpm > 0)
        out << "BPM:" << details.bpm << "\n";
    if (!details.notes.empty())
        out << "NOTES:" << EscapeLines(details.notes) << "\n";
}
} // namespace

bool SetlistManager::SaveToFile(const std::string &filepath)
{
    const std::filesystem::path destinationPath = PathFromUtf8(filepath);
    std::filesystem::path temporaryPath = destinationPath;
    temporaryPath += ".tmp";

    std::ofstream out(temporaryPath, std::ios::out | std::ios::trunc);
    if (!out.is_open())
    {
        std::cerr << "[SetlistManager] Failed to save: " << filepath << "\n";
        return false;
    }

    out << "SETLISTS_V" << kFileVersion << "\n";

    for (const auto &[path, details] : m_songDetails)
    {
        WritePath(out, "SONG", "", path);
        WriteDetails(out, details);
    }

    for (const auto &folder : m_folders)
        out << "FOLDER:" << SingleLine(folder.name) << "\t1\n";

    for (const auto &setlist : m_setlists)
    {
        out << "SETLIST:" << SingleLine(setlist.GetName()) << "\n";
        if (!setlist.GetFolder().empty())
            out << "IN:" << SingleLine(setlist.GetFolder()) << "\n";
        for (const auto &item : setlist.GetItems())
        {
            WritePath(out, "ITEM", SingleLine(item.name) + "\t", item.fullPath);
            WriteDetails(out, item);
        }
    }

    out << "END\n";
    out.flush();
    const bool writeSucceeded = out.good();
    out.close();
    if (!writeSucceeded || out.fail())
    {
        RemoveIfPossible(temporaryPath);
        std::cerr << "[SetlistManager] Failed while writing: " << filepath
                  << "\n";
        return false;
    }

    // Keep a copy of a file we are about to replace with something it wasn't.
    const auto backUpOnce = [&](std::string &path, const std::string &suffix) {
        if (filepath != path)
            return true;
        std::error_code error;
        const bool gone = !std::filesystem::exists(destinationPath, error) && !error;
        if (!gone && !BackUpFile(destinationPath, suffix))
            return false;
        path.clear();
        return true;
    };
    if (!backUpOnce(m_unreadablePath, ".unreadable") ||
        !backUpOnce(m_oldVersionPath, ".v" + std::to_string(m_oldVersion)))
    {
        RemoveIfPossible(temporaryPath);
        std::cerr << "[SetlistManager] Not saving: could not back up "
                  << filepath << "\n";
        return false;
    }

    if (!ReplaceSaveFile(temporaryPath, destinationPath))
    {
        std::cerr << "[SetlistManager] Failed to replace save file: "
                  << filepath << "\n";
        return false;
    }

    return true;
}

bool SetlistManager::SaveIfMissing(const std::string &filepath)
{
    std::error_code error;
    if (std::filesystem::exists(PathFromUtf8(filepath), error))
        return true;
    return !error && SaveToFile(filepath);
}

bool SetlistManager::LoadFromFile(const std::string &filepath)
{
    const std::filesystem::path path = PathFromUtf8(filepath);
    std::ifstream in(path, std::ios::in);
    if (const int version = in.is_open() ? ParseSaveFile(in) : 0)
    {
        m_unreadablePath.clear();
        m_oldVersionPath = version < kFileVersion ? filepath : "";
        m_oldVersion = version;
        return true;
    }

    // A missing file is normal on first run. Anything else is remembered so
    // that SaveToFile() doesn't overwrite setlists we failed to read.
    std::error_code error;
    if (in.is_open() || std::filesystem::exists(path, error) || error)
        m_unreadablePath = filepath;
    return false;
}

bool SetlistManager::LoadFromFile(const std::string &filepath,
                                  const std::string &oldFilepath)
{
    if (LoadFromFile(filepath))
        return true;
    // Never fall back when the current file exists but can't be read.
    return !HasUnreadableSaveFile() && LoadFromFile(oldFilepath);
}

int SetlistManager::ParseSaveFile(std::istream &in)
{
    std::string line;
    if (!std::getline(in, line))
    {
        std::cerr << "[SetlistManager] Empty or unreadable save file\n";
        return 0;
    }

    // A file written on Windows has CRLF line endings on other platforms.
    const bool crlf = !line.empty() && line.back() == '\r';
    const auto stripCr = [crlf](std::string &text) {
        if (crlf && !text.empty() && text.back() == '\r')
            text.pop_back();
    };
    stripCr(line);

    int version = 0;
    for (int v = 1; v <= kFileVersion; v++)
    {
        if (line == "SETLISTS_V" + std::to_string(v))
            version = v;
    }
    if (version == 0)
    {
        std::cerr << "[SetlistManager] Invalid save file format\n";
        return 0;
    }

    std::vector<Setlist> loadedSetlists;
    std::vector<SetlistFolder> loadedFolders;
    std::map<std::string, SongDetails> loadedDetails;
    Setlist *current = nullptr;
    // Where KEY, BPM and NOTES lines go: the latest SONG or ITEM.
    SongDetails *details = nullptr;
    bool foundEnd = false;

    while (std::getline(in, line))
    {
        stripCr(line);
        if (line == "END")
        {
            foundEnd = true;
            break;
        }

        if (line.rfind("SETLIST:", 0) == 0)
        {
            // New setlist — name is everything after "SETLIST:"
            std::string name = LegacyTextToUtf8(line.substr(8));
            loadedSetlists.emplace_back(name);
            current = &loadedSetlists.back();
            details = nullptr;
        }
        else if (line.rfind("SONG:", 0) == 0)
        {
            details = &loadedDetails[line.substr(5)];
        }
        else if (line.rfind("SONG_ESCAPED:", 0) == 0)
        {
            details = &loadedDetails[UnescapeLines(line.substr(13))];
        }
        else if ((line.rfind("ITEM:", 0) == 0 ||
                  line.rfind("ITEM_ESCAPED:", 0) == 0) &&
                 current)
        {
            // Item — format is "ITEM:<name>\t<path>"
            details = nullptr;
            const bool escaped = line[4] == '_';
            std::string rest = line.substr(escaped ? 13 : 5);
            size_t tabPos = rest.find('\t');
            if (tabPos != std::string::npos)
            {
                std::string name =
                    LegacyTextToUtf8(rest.substr(0, tabPos));
                std::string path =
                    LegacyTextToUtf8(rest.substr(tabPos + 1));
                if (escaped)
                    path = UnescapeLines(path);
                if (current->AddItem(name, path))
                    details = &current->GetItemsMut().back();
            }
        }
        else if (line.rfind("FOLDER:", 0) == 0)
        {
            const std::string rest = line.substr(7);
            const std::string name =
                LegacyTextToUtf8(rest.substr(0, rest.find('\t')));
            if (!name.empty())
                loadedFolders.push_back({name});
        }
        else if (line.rfind("IN:", 0) == 0 && current)
        {
            current->SetFolder(LegacyTextToUtf8(line.substr(3)));
        }
        else if (line.rfind("KEY:", 0) == 0 && details)
        {
            details->key = LegacyTextToUtf8(line.substr(4));
        }
        else if (line.rfind("BPM:", 0) == 0 && details)
        {
            try
            {
                details->bpm = std::stoi(line.substr(4));
            }
            catch (...)
            {
            }
        }
        else if (line.rfind("NOTES:", 0) == 0 && details)
        {
            details->notes = UnescapeLines(LegacyTextToUtf8(line.substr(6)));
        }
        // Skip unknown lines gracefully
    }

    if (!foundEnd || in.bad())
    {
        std::cerr << "[SetlistManager] Incomplete or unreadable save file\n";
        return 0;
    }

    Deactivate();
    m_lastPlayedSetlist = -1;
    m_lastPlayedItem = 0;
    // A setlist may refer to a folder that has no FOLDER line; create it.
    for (const Setlist &setlist : loadedSetlists)
    {
        if (!setlist.GetFolder().empty() &&
            FindFolderIn(loadedFolders, setlist.GetFolder()) < 0)
            loadedFolders.push_back({setlist.GetFolder()});
    }
    // Older files don't say what to remember, so learn it from their setlists.
    if (version < 5)
    {
        for (const Setlist &setlist : loadedSetlists)
        {
            for (const SetlistItem &item : setlist.GetItems())
            {
                SongDetails &known = loadedDetails[item.fullPath];
                if (!item.key.empty())
                    known.key = item.key;
                if (item.bpm > 0)
                    known.bpm = item.bpm;
                if (!item.notes.empty())
                    known.notes = item.notes;
            }
        }
    }
    std::erase_if(loadedDetails,
                  [](const auto &entry) { return entry.second.IsEmpty(); });

    m_setlists = std::move(loadedSetlists);
    m_folders = std::move(loadedFolders);
    m_songDetails = std::move(loadedDetails);
    return version;
}

std::string SetlistManager::GetDefaultSavePath()
{
    return UserDataPath("setlists.dat");
}

std::string SetlistManager::GetOldSavePath() { return "setlists.dat"; }
