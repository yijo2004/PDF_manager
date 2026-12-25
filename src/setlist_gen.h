#pragma once

#include <cstdint>
#include <istream>
#include <map>
#include <string>
#include <vector>

#include "document_viewer.h"

/**
 * @brief Represents a single PDF file entry within a setlist.
 */
struct SetlistItem
{
    std::string name;
    std::string fullPath;
    std::string notes;
    std::string key;
    int bpm = 0;
    /** Tells copies of a song apart while the app runs. Not saved. */
    uint64_t id = 0;
};

/** What the app remembers about a chart, whichever setlist it is in. */
struct SongDetails
{
    std::string key;
    int bpm = 0;
    std::string notes;

    bool IsEmpty() const { return key.empty() && bpm == 0 && notes.empty(); }
};

/**
 * @brief An ordered collection of PDF files that can be played through
 *        sequentially as a single combined document.
 */
class Setlist
{
public:
    explicit Setlist(const std::string &name);

    const std::string &GetName() const { return m_name; }
    void SetName(const std::string &name) { m_name = name; }

    /** Name of the folder this setlist is in, or empty for none. */
    const std::string &GetFolder() const { return m_folder; }
    void SetFolder(const std::string &folder) { m_folder = folder; }

    const std::vector<SetlistItem> &GetItems() const { return m_items; }
    std::vector<SetlistItem> &GetItemsMut() { return m_items; }
    size_t GetItemCount() const { return m_items.size(); }
    /** Identifies this setlist while the app runs. Not saved. */
    uint64_t GetId() const { return m_id; }
    /** Give a copied setlist and its songs identities of their own. */
    void AssignNewIds();

    /**
     * @brief Set the notes for an item by index.
     * @param index Zero-based index of the item.
     * @param notes The notes text to set.
     */
    void SetItemNotes(size_t index, const std::string &notes);

    /**
     * @brief Add a PDF file to the end of the setlist by name and path.
     * @param name Display name for the item.
     * @param fullPath Absolute path to the PDF file.
     * @return true if added successfully, false if the path was empty.
     */
    bool AddItem(const std::string &name, const std::string &fullPath);

    /**
     * @brief Insert an item at a position (clamped to the end).
     */
    bool InsertItem(size_t index, const std::string &name,
                    const std::string &fullPath);

    /**
     * @brief Remove an item from the setlist by index.
     * @param index Zero-based index of the item to remove.
     * @return true if removed, false if index was out of range.
     */
    bool RemoveItem(size_t index);

    /**
     * @brief Reorder an item by moving it from one position to another.
     * @param fromIndex Current index of the item.
     * @param toIndex Target index to move the item to.
     * @return true if moved, false if either index was out of range.
     */
    bool MoveItem(size_t fromIndex, size_t toIndex);

    /**
     * @brief Remove all items from the setlist.
     */
    void Clear();

private:
    std::string m_name;
    std::string m_folder;
    std::vector<SetlistItem> m_items;
    uint64_t m_id = 0;
};

/** A named, collapsible group of setlists (one level, no nesting). */
struct SetlistFolder
{
    std::string name;
    bool expanded = true;
};

/** A copy of everything that is saved. See SetlistHistory. */
struct SetlistSnapshot
{
    std::vector<Setlist> setlists;
    std::vector<SetlistFolder> folders;
    std::map<std::string, SongDetails> songDetails;
};

/**
 * @brief Manages multiple setlists and handles combined PDF navigation
 *        across files within the active setlist.
 *
 * When a setlist is activated, Next/Previous will traverse pages within
 * each PDF and automatically advance to the next/previous PDF in the
 * setlist when the end/start of a file is reached.
 */
class SetlistManager
{
public:
    /**
     * @brief Create a new empty setlist.
     * @param name Name for the setlist. If empty, a default name is generated.
     * @return Index of the newly created setlist.
     */
    size_t CreateSetlist(const std::string &name);

    /**
     * @brief Copy a setlist (items, keys, tempos, notes) right after the
     *        original. The copy is named "<name> (copy)".
     * @return Index of the copy, or -1 if index was out of range.
     */
    int DuplicateSetlist(size_t index);

    // --- Folders ---
    const std::vector<SetlistFolder> &GetFolders() const { return m_folders; }
    /** Create a folder; the name is made unique. Returns its index. */
    int CreateFolder(const std::string &name);
    bool RenameFolder(size_t index, const std::string &name);
    /** Remove a folder. Its setlists are kept and moved out of it. */
    bool RemoveFolder(size_t index);
    void SetFolderExpanded(size_t index, bool expanded);
    /** Move a setlist into a folder (empty name = no folder). */
    bool MoveSetlistToFolder(size_t setlistIndex, const std::string &folder);

    /**
     * Insert an item into a setlist at a position (clamped to the end). It
     * starts with the details remembered for that file.
     */
    bool InsertItem(size_t setlistIndex, size_t position,
                    const std::string &name, const std::string &fullPath);

    /** Latest details entered for a file in any setlist, or nullptr. */
    const SongDetails *GetSongDetails(const std::string &fullPath) const;
    /** Change one item's details and remember them for the next use. */
    bool SetItemDetails(size_t setlistIndex, size_t itemIndex,
                        const SongDetails &details);

    SetlistSnapshot TakeSnapshot() const;
    /**
     * Go back to a snapshot. The active song stays active if it still exists.
     * Folders keep their current open or closed state.
     */
    void RestoreSnapshot(const SetlistSnapshot &snapshot);

    /** The item that follows the active one, or nullptr. */
    const SetlistItem *GetNextItem() const;
    const SetlistItem *GetActiveItem() const;

    /**
     * @brief Remove a setlist by index.
     * @param index Zero-based index of the setlist to remove.
     * @return true if removed, false if index was out of range.
     */
    bool RemoveSetlist(size_t index);

    /** Mutate setlist items while keeping active playback indices valid. */
    bool RemoveItem(size_t setlistIndex, size_t itemIndex);
    bool MoveItem(size_t setlistIndex, size_t fromIndex, size_t toIndex);
    bool ClearSetlist(size_t setlistIndex);

    size_t GetSetlistCount() const { return m_setlists.size(); }
    const std::vector<Setlist> &GetSetlists() const { return m_setlists; }

    Setlist *GetSetlist(size_t index);
    const Setlist *GetSetlist(size_t index) const;
    /** Index of the setlist with this id, or -1. */
    int FindSetlistById(uint64_t id) const;

    bool IsActive() const { return m_activeSetlistIndex >= 0; }
    int GetActiveSetlistIndex() const { return m_activeSetlistIndex; }
    int GetActiveItemIndex() const { return m_activeItemIndex; }

    /** Most recently played setlist (-1 if none) and the song it was on. */
    int GetLastPlayedSetlistIndex() const { return m_lastPlayedSetlist; }
    int GetLastPlayedItemIndex() const { return m_lastPlayedItem; }

    /**
     * @brief Activate a setlist, loading the first item into the viewer.
     * @param index Zero-based index of the setlist to activate.
     * @param viewer The DocumentViewer to load the first file into.
     * @return true if activated, false if the setlist was empty or load failed.
     */
    bool ActivateSetlist(size_t index, DocumentViewer &viewer);

    /** Make an item current when its file is already open in the viewer. */
    bool SetActiveItem(size_t setlistIndex, size_t itemIndex);

    /**
     * @brief Deactivate the current setlist, returning to normal navigation.
     */
    void Deactivate();

    bool JumpToItem(size_t setlistIndex, size_t itemIndex, DocumentViewer &viewer);

    /**
     * Turn the page, moving to the next/previous song at the end/start of a
     * file. Songs that cannot be opened are skipped; see GetUnopenedSongs().
     */
    bool Next(DocumentViewer &viewer);
    bool Previous(DocumentViewer &viewer);

    bool CanGoNext(const DocumentViewer &viewer) const;
    bool CanGoPrevious(const DocumentViewer &viewer) const;

    /** Names of the songs the last Next/Previous tried but could not open. */
    const std::vector<std::string> &GetUnopenedSongs() const
    {
        return m_unopenedSongs;
    }

    /**
     * @brief Save all setlists, replacing the file atomically.
     *
     * If the file exists but could not be loaded, it is first copied to
     * "<file>.unreadable". A file from an older version of the app is copied
     * to "<file>.v<N>" the first time. If a copy fails, nothing is saved.
     */
    bool SaveToFile(const std::string &filepath);
    /** @return false if the file is missing or unreadable. */
    bool LoadFromFile(const std::string &filepath);
    /**
     * Load a file, or, if it does not exist, the one an older version of the
     * app used. Later saves should still go to filepath.
     */
    bool LoadFromFile(const std::string &filepath,
                      const std::string &oldFilepath);
    /** True while a save file that failed to load has not been backed up. */
    bool HasUnreadableSaveFile() const { return !m_unreadablePath.empty(); }
    const std::string &GetUnreadableSaveFile() const
    {
        return m_unreadablePath;
    }
    static std::string GetDefaultSavePath();
    /** Where older versions saved: the working directory. */
    static std::string GetOldSavePath();

private:
    bool LoadActiveItem(DocumentViewer &viewer, int itemIndex);
    /** Load the nearest song that opens, stepping by +1 or -1. */
    bool LoadNearestItem(DocumentViewer &viewer, int step);
    /** Returns the version of the file, or 0 if it can't be read. */
    int ParseSaveFile(std::istream &in);
    const Setlist *GetActiveSetlist() const;

    std::vector<Setlist> m_setlists;
    std::vector<SetlistFolder> m_folders;
    std::map<std::string, SongDetails> m_songDetails; // by full path
    int m_activeSetlistIndex = -1;
    int m_activeItemIndex = -1;
    int m_lastPlayedSetlist = -1;
    int m_lastPlayedItem = 0;
    std::vector<std::string> m_unopenedSongs;
    std::string m_unreadablePath;
    /** Loaded from an older version and not backed up yet. */
    std::string m_oldVersionPath;
    int m_oldVersion = 0;
};
