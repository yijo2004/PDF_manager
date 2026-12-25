#include "setlist_gen.h"

#include "path_utils.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

Setlist::Setlist(const std::string &name) : m_name(name) {}

bool Setlist::AddItem(const std::string &name, const std::string &fullPath)
{
    if (fullPath.empty())
        return false;

    m_items.push_back({name, fullPath, {}, {}, 0});
    return true;
}

bool Setlist::InsertItem(size_t index, const std::string &name,
                         const std::string &fullPath)
{
    if (fullPath.empty())
        return false;

    index = (std::min)(index, m_items.size());
    m_items.insert(m_items.begin() + static_cast<std::ptrdiff_t>(index),
                   SetlistItem{name, fullPath, {}, {}, 0});
    return true;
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

void Setlist::SetItemNotes(size_t index, const std::string &notes)
{
    if (index < m_items.size())
        m_items[index].notes = notes;
}

size_t SetlistManager::CreateSetlist(const std::string &name)
{
    std::string finalName = name;
    if (finalName.empty())
    {
        finalName = "Setlist " + std::to_string(m_setlists.size() + 1);
    }

    m_setlists.emplace_back(finalName);
    return m_setlists.size() - 1;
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

void SetlistManager::SetFolderExpanded(size_t index, bool expanded)
{
    if (index < m_folders.size())
        m_folders[index].expanded = expanded;
}

bool SetlistManager::MoveSetlistToFolder(size_t setlistIndex,
                                         const std::string &folder)
{
    Setlist *setlist = GetSetlist(setlistIndex);
    if (!setlist)
        return false;

    if (!folder.empty())
    {
        bool exists = false;
        for (const SetlistFolder &f : m_folders)
            exists = exists || f.name == folder;
        if (!exists)
            return false;
    }
    setlist->SetFolder(folder);
    return true;
}

int SetlistManager::DuplicateSetlist(size_t index)
{
    if (index >= m_setlists.size())
        return -1;

    Setlist copy = m_setlists[index];
    copy.SetName(copy.GetName() + " (copy)");
    const size_t newIndex = index + 1;
    m_setlists.insert(m_setlists.begin() + static_cast<std::ptrdiff_t>(newIndex),
                      std::move(copy));
    if (m_activeSetlistIndex >= static_cast<int>(newIndex))
        m_activeSetlistIndex++;
    if (m_lastPlayedSetlist >= static_cast<int>(newIndex))
        m_lastPlayedSetlist++;
    return static_cast<int>(newIndex);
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

bool SetlistManager::ActivateSetlist(size_t index, DocumentViewer &viewer)
{
    if (index >= m_setlists.size())
        return false;

    const Setlist &setlist = m_setlists[index];
    if (setlist.GetItemCount() == 0)
        return false;

    int previousSetlist = m_activeSetlistIndex;
    int previousItem = m_activeItemIndex;

    m_activeSetlistIndex = static_cast<int>(index);
    m_activeItemIndex = 0;

    if (!LoadActiveItem(viewer, m_activeItemIndex))
    {
        m_activeSetlistIndex = previousSetlist;
        m_activeItemIndex = previousItem;
        return false;
    }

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
//   SETLISTS_V1
//   SETLIST:<name>
//   ITEM:<display_name>\t<full_path>
//   ITEM:<display_name>\t<full_path>
//   SETLIST:<name>
//   ITEM:<display_name>\t<full_path>
//   END
//

namespace
{
bool ReplaceSaveFile(const std::filesystem::path &temporaryPath,
                     const std::filesystem::path &destinationPath)
{
#ifdef _WIN32
    if (MoveFileExW(temporaryPath.c_str(), destinationPath.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;

    std::error_code cleanupError;
    std::filesystem::remove(temporaryPath, cleanupError);
    return false;
#else
    std::error_code renameError;
    std::filesystem::rename(temporaryPath, destinationPath, renameError);
    if (!renameError)
        return true;

    std::error_code cleanupError;
    std::filesystem::remove(temporaryPath, cleanupError);
    return false;
#endif
}

/** Copy a file to the first free "<file>.unreadable[-N]" name. */
bool BackUpUnreadableFile(const std::filesystem::path &path)
{
    std::error_code error;
    std::filesystem::path backup = path;
    backup += ".unreadable";
    for (int n = 2; std::filesystem::exists(backup, error); n++)
    {
        backup = path;
        backup += ".unreadable-" + std::to_string(n);
    }
    if (error || !std::filesystem::is_regular_file(path, error))
        return false;
    if (std::filesystem::copy_file(path, backup, error))
        return true;

    std::error_code cleanupError;
    std::filesystem::remove(backup, cleanupError);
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

    out << "SETLISTS_V4\n";

    for (const auto &folder : m_folders)
        out << "FOLDER:" << SingleLine(folder.name) << "\t" << (folder.expanded ? 1 : 0)
            << "\n";

    for (const auto &setlist : m_setlists)
    {
        out << "SETLIST:" << SingleLine(setlist.GetName()) << "\n";
        if (!setlist.GetFolder().empty())
            out << "IN:" << SingleLine(setlist.GetFolder()) << "\n";
        for (const auto &item : setlist.GetItems())
        {
            out << "ITEM:" << SingleLine(item.name) << "\t" << item.fullPath
                << "\n";
            if (!item.key.empty())
                out << "KEY:" << SingleLine(item.key) << "\n";
            if (item.bpm > 0)
                out << "BPM:" << item.bpm << "\n";
            if (!item.notes.empty())
            {
                // Encode notes: replace newlines with \n literal for safe
                // single-line storage
                std::string encoded = item.notes;
                // Replace backslashes first to avoid double-encoding
                for (size_t pos = 0;
                     (pos = encoded.find('\\', pos)) != std::string::npos;
                     pos += 2)
                {
                    encoded.replace(pos, 1, "\\\\");
                }
                for (size_t pos = 0;
                     (pos = encoded.find('\n', pos)) != std::string::npos;
                     pos += 2)
                {
                    encoded.replace(pos, 1, "\\n");
                }
                out << "NOTES:" << encoded << "\n";
            }
        }
    }

    out << "END\n";
    out.flush();
    const bool writeSucceeded = out.good();
    out.close();
    if (!writeSucceeded || out.fail())
    {
        std::error_code cleanupError;
        std::filesystem::remove(temporaryPath, cleanupError);
        std::cerr << "[SetlistManager] Failed while writing: " << filepath
                  << "\n";
        return false;
    }

    if (filepath == m_unreadablePath)
    {
        if (!BackUpUnreadableFile(destinationPath))
        {
            std::error_code cleanupError;
            std::filesystem::remove(temporaryPath, cleanupError);
            std::cerr << "[SetlistManager] Not saving: could not back up "
                      << filepath << "\n";
            return false;
        }
        m_unreadablePath.clear();
    }

    if (!ReplaceSaveFile(temporaryPath, destinationPath))
    {
        std::cerr << "[SetlistManager] Failed to replace save file: "
                  << filepath << "\n";
        return false;
    }

    return true;
}

bool SetlistManager::LoadFromFile(const std::string &filepath)
{
    const std::filesystem::path path = PathFromUtf8(filepath);
    std::ifstream in(path, std::ios::in);
    if (in.is_open() && ParseSaveFile(in))
    {
        m_unreadablePath.clear();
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

bool SetlistManager::ParseSaveFile(std::istream &in)
{
    std::string line;
    if (!std::getline(in, line))
    {
        std::cerr << "[SetlistManager] Empty or unreadable save file\n";
        return false;
    }

    // A file written on Windows has CRLF line endings on other platforms.
    const bool crlf = !line.empty() && line.back() == '\r';
    const auto stripCr = [crlf](std::string &text) {
        if (crlf && !text.empty() && text.back() == '\r')
            text.pop_back();
    };
    stripCr(line);

    if ((line != "SETLISTS_V1" && line != "SETLISTS_V2" &&
         line != "SETLISTS_V3" && line != "SETLISTS_V4"))
    {
        std::cerr << "[SetlistManager] Invalid save file format\n";
        return false;
    }

    std::vector<Setlist> loadedSetlists;
    std::vector<SetlistFolder> loadedFolders;
    Setlist *current = nullptr;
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
        }
        else if (line.rfind("ITEM:", 0) == 0 && current)
        {
            // Item — format is "ITEM:<name>\t<path>"
            std::string rest = line.substr(5);
            size_t tabPos = rest.find('\t');
            if (tabPos != std::string::npos)
            {
                std::string name =
                    LegacyTextToUtf8(rest.substr(0, tabPos));
                std::string path =
                    LegacyTextToUtf8(rest.substr(tabPos + 1));
                current->AddItem(name, path);
            }
        }
        else if (line.rfind("FOLDER:", 0) == 0)
        {
            std::string rest = line.substr(7);
            SetlistFolder folder;
            size_t tabPos = rest.find('\t');
            folder.name = LegacyTextToUtf8(rest.substr(0, tabPos));
            if (tabPos != std::string::npos)
                folder.expanded = rest.substr(tabPos + 1) != "0";
            if (!folder.name.empty())
                loadedFolders.push_back(folder);
        }
        else if (line.rfind("IN:", 0) == 0 && current)
        {
            current->SetFolder(LegacyTextToUtf8(line.substr(3)));
        }
        else if (line.rfind("KEY:", 0) == 0 && current &&
                 current->GetItemCount() > 0)
        {
            current->GetItemsMut().back().key =
                LegacyTextToUtf8(line.substr(4));
        }
        else if (line.rfind("BPM:", 0) == 0 && current &&
                 current->GetItemCount() > 0)
        {
            try
            {
                current->GetItemsMut().back().bpm = std::stoi(line.substr(4));
            }
            catch (...)
            {
            }
        }
        else if (line.rfind("NOTES:", 0) == 0 && current &&
                 current->GetItemCount() > 0)
        {
            // Notes for the most recently added item
            std::string encoded = LegacyTextToUtf8(line.substr(6));
            // Decode: \\n -> \n, \\\\ -> backslash
            std::string decoded;
            decoded.reserve(encoded.size());
            for (size_t i = 0; i < encoded.size(); i++)
            {
                if (encoded[i] == '\\' && i + 1 < encoded.size())
                {
                    if (encoded[i + 1] == 'n')
                    {
                        decoded += '\n';
                        i++;
                    }
                    else if (encoded[i + 1] == '\\')
                    {
                        decoded += '\\';
                        i++;
                    }
                    else
                    {
                        decoded += encoded[i];
                    }
                }
                else
                {
                    decoded += encoded[i];
                }
            }
            current->SetItemNotes(current->GetItemCount() - 1, decoded);
        }
        // Skip unknown lines gracefully
    }

    if (!foundEnd || in.bad())
    {
        std::cerr << "[SetlistManager] Incomplete or unreadable save file\n";
        return false;
    }

    Deactivate();
    m_lastPlayedSetlist = -1;
    m_lastPlayedItem = 0;
    // A setlist may refer to a folder that has no FOLDER line; create it.
    for (const Setlist &setlist : loadedSetlists)
    {
        if (setlist.GetFolder().empty())
            continue;
        bool known = false;
        for (const SetlistFolder &f : loadedFolders)
            known = known || f.name == setlist.GetFolder();
        if (!known)
            loadedFolders.push_back({setlist.GetFolder(), true});
    }
    m_setlists = std::move(loadedSetlists);
    m_folders = std::move(loadedFolders);
    return true;
}

std::string SetlistManager::GetDefaultSavePath()
{
#ifdef __APPLE__
    // macOS application bundles are not a writable data location. Keep user
    // data in the standard per-user Application Support directory instead.
    if (const char *home = std::getenv("HOME"))
    {
        try
        {
            const std::filesystem::path dataDirectory =
                std::filesystem::path(home) / "Library" /
                "Application Support" / "PDF Manager";
            std::filesystem::create_directories(dataDirectory);
            return PathToUtf8(dataDirectory / "setlists.dat");
        }
        catch (const std::filesystem::filesystem_error &)
        {
            // Fall through to the existing working-directory behavior.
        }
    }
#endif

    return ExecutableSiblingPath("setlists.dat");
}

std::string SetlistManager::GetOldSavePath() { return "setlists.dat"; }
