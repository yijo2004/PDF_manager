#include "test_support.h"

#include <filesystem>

namespace fs = std::filesystem;

namespace
{
/** Is a file with exactly these contents anywhere in the directory? */
bool ContentsSurvive(const TempDir &dir, const std::string &contents)
{
    for (const auto &entry : fs::directory_iterator(dir.path))
    {
        if (entry.is_regular_file() &&
            ReadFile(entry.path().string()) == contents)
            return true;
    }
    return false;
}

const char *kTruncated = "SETLISTS_V4\nSETLIST:Gig\nITEM:Song\t/song.pdf\n";
} // namespace

// --- Never lose a file that could not be read --------------------------------

TEST(saving_after_truncated_file_keeps_the_original)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, kTruncated);

    SetlistManager manager;
    CHECK(!manager.LoadFromFile(file));
    CHECK(manager.HasUnreadableSaveFile());
    manager.CreateSetlist("New");
    CHECK(manager.SaveToFile(file));
    CHECK(!manager.HasUnreadableSaveFile());

    CHECK(ContentsSurvive(dir, kTruncated));
    SetlistManager reloaded;
    CHECK(reloaded.LoadFromFile(file));
    CHECK_EQ(reloaded.GetSetlistCount(), 1u);
}

TEST(saving_after_newer_format_keeps_the_original)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    const std::string newer = "SETLISTS_V99\nSETLIST:Gig\nEND\n";
    WriteFile(file, newer);

    SetlistManager manager;
    CHECK(!manager.LoadFromFile(file));
    CHECK(manager.SaveToFile(file));
    CHECK(ContentsSurvive(dir, newer));
}

TEST(a_second_bad_file_does_not_replace_the_first_backup)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    for (const char *contents : {"first bad file", "second bad file"})
    {
        WriteFile(file, contents);
        SetlistManager manager;
        CHECK(!manager.LoadFromFile(file));
        CHECK(manager.SaveToFile(file));
    }
    CHECK(ContentsSurvive(dir, "first bad file"));
    CHECK(ContentsSurvive(dir, "second bad file"));
}

TEST(saving_repeatedly_after_a_bad_file_makes_one_backup)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, kTruncated);

    SetlistManager manager;
    CHECK(!manager.LoadFromFile(file));
    for (int i = 0; i < 3; i++)
        CHECK(manager.SaveToFile(file));

    const auto count = std::distance(fs::directory_iterator(dir.path),
                                     fs::directory_iterator());
    CHECK_EQ(count, 2);
}

TEST(save_is_refused_when_the_original_cannot_be_backed_up)
{
    // A directory in the file's place can be neither read nor copied as a file.
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    fs::create_directories(file);

    SetlistManager manager;
    CHECK(!manager.LoadFromFile(file));
    CHECK(!manager.SaveToFile(file));
    CHECK(fs::is_directory(file));
    CHECK(!fs::exists(file + ".tmp"));
}

TEST(missing_file_is_a_normal_first_run)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");

    SetlistManager manager;
    CHECK(!manager.LoadFromFile(file));
    CHECK(!manager.HasUnreadableSaveFile());
    CHECK(manager.SaveToFile(file));
    const auto count = std::distance(fs::directory_iterator(dir.path),
                                     fs::directory_iterator());
    CHECK_EQ(count, 1);
}

TEST(failed_load_keeps_setlists_already_in_memory)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, kTruncated);

    SetlistManager manager;
    manager.CreateSetlist("Existing");
    CHECK(!manager.LoadFromFile(file));
    CHECK_EQ(manager.GetSetlistCount(), 1u);
}

// --- Moving from an old save location ----------------------------------------

TEST(old_location_is_used_until_the_new_one_exists)
{
    TempDir dir;
    const std::string current = dir.File("setlists.dat");
    const std::string old = dir.File("old.dat");
    const std::string oldContents = "SETLISTS_V4\nSETLIST:Old\nEND\n";
    WriteFile(old, oldContents);

    SetlistManager manager;
    CHECK(manager.LoadFromFile(current, old));
    if (manager.GetSetlistCount() == 0)
        return;
    CHECK_EQ(manager.GetSetlist(0)->GetName(), "Old");
    manager.GetSetlist(0)->SetName("New");
    CHECK(manager.SaveToFile(current));
    CHECK_EQ(ReadFile(old), oldContents);

    SetlistManager reloaded;
    CHECK(reloaded.LoadFromFile(current, old));
    CHECK_EQ(reloaded.GetSetlist(0)->GetName(), "New");
}

TEST(old_location_does_not_hide_an_unreadable_file)
{
    TempDir dir;
    const std::string current = dir.File("setlists.dat");
    const std::string old = dir.File("old.dat");
    WriteFile(current, kTruncated);
    WriteFile(old, "SETLISTS_V4\nSETLIST:Old\nEND\n");

    SetlistManager manager;
    CHECK(!manager.LoadFromFile(current, old));
    CHECK_EQ(manager.GetUnreadableSaveFile(), current);
    CHECK_EQ(manager.GetSetlistCount(), 0u);
}

// --- Formats -----------------------------------------------------------------

TEST(round_trip_preserves_everything)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    const std::string notes = "line 1\nC:\\new\\\n\ttabbed \xED\x95\x9C\r\n";

    SetlistManager manager;
    AddSetlist(manager, "Gig", {"C:\\new\\a.pdf", "/b.pdf"});
    AddSetlist(manager, "Empty", {});
    manager.CreateFolder("\xEC\x97\xAC\xEB\xA6\x84");
    manager.MoveSetlistToFolder(0, manager.GetFolders()[0].name);
    SetlistItem &item = manager.GetSetlist(0)->GetItemsMut()[0];
    item.name = "Song: \xED\x95\x9C";
    item.key = "F#m";
    item.bpm = 128;
    item.notes = notes;
    CHECK(manager.SaveToFile(file));

    SetlistManager loaded;
    CHECK(loaded.LoadFromFile(file));
    CHECK_EQ(loaded.GetSetlistCount(), 2u);
    CHECK_EQ(loaded.GetFolders().size(), 1u);
    CHECK_EQ(loaded.GetFolders()[0].name, "\xEC\x97\xAC\xEB\xA6\x84");
    CHECK_EQ(loaded.GetSetlist(0)->GetName(), "Gig");
    CHECK_EQ(loaded.GetSetlist(0)->GetFolder(), loaded.GetFolders()[0].name);
    CHECK_EQ(loaded.GetSetlist(0)->GetItemCount(), 2u);
    const SetlistItem &result = loaded.GetSetlist(0)->GetItems()[0];
    CHECK_EQ(result.name, "Song: \xED\x95\x9C");
    CHECK_EQ(result.fullPath, "C:\\new\\a.pdf");
    CHECK_EQ(result.key, "F#m");
    CHECK_EQ(result.bpm, 128);
    CHECK_EQ(result.notes, notes);
    CHECK_EQ(loaded.GetSetlist(1)->GetName(), "Empty");
}

TEST(loads_every_older_version)
{
    for (const char *version : {"V1", "V2", "V3", "V4", "V5"})
    {
        TempDir dir;
        const std::string file = dir.File("setlists.dat");
        WriteFile(file, std::string("SETLISTS_") + version +
                            "\nSETLIST:Gig\nITEM:Song\t/song.pdf\nEND\n");
        SetlistManager manager;
        CHECK(manager.LoadFromFile(file));
        CHECK_EQ(manager.GetSetlistCount(), 1u);
        CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].fullPath, "/song.pdf");
    }
}

TEST(loads_windows_line_endings)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, "SETLISTS_V4\r\nSETLIST:Gig\r\nITEM:Song\t/song.pdf\r\n"
                    "NOTES:Capo 2\r\nEND\r\n");
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    CHECK_EQ(manager.GetSetlistCount(), 1u);
    if (manager.GetSetlistCount() != 1)
        return;
    CHECK_EQ(manager.GetSetlist(0)->GetName(), "Gig");
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].fullPath, "/song.pdf");
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].notes, "Capo 2");
}

TEST(tabs_and_newlines_in_names_do_not_damage_the_file)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    SetlistManager manager;
    AddSetlist(manager, "Gig\nEND", {"/a.pdf", "/b.pdf"});
    manager.CreateFolder("My\tFolder");
    manager.MoveSetlistToFolder(0, "My\tFolder");
    manager.GetSetlist(0)->GetItemsMut()[0].name = "a\tb\nc";
    manager.GetSetlist(0)->GetItemsMut()[0].key = "C\nEND";
    CHECK(manager.SaveToFile(file));

    SetlistManager loaded;
    CHECK(loaded.LoadFromFile(file));
    CHECK_EQ(loaded.GetSetlistCount(), 1u);
    CHECK_EQ(loaded.GetFolders().size(), 1u);
    CHECK_EQ(loaded.GetFolders()[0].name, "My Folder");
    if (loaded.GetSetlistCount() != 1 ||
        loaded.GetSetlist(0)->GetItemCount() != 2)
    {
        CHECK(!"both songs should survive");
        return;
    }
    CHECK_EQ(loaded.GetSetlist(0)->GetName(), "Gig END");
    CHECK_EQ(loaded.GetSetlist(0)->GetFolder(), "My Folder");
    CHECK_EQ(loaded.GetSetlist(0)->GetItems()[0].name, "a b c");
    CHECK_EQ(loaded.GetSetlist(0)->GetItems()[0].fullPath, "/a.pdf");
    CHECK_EQ(loaded.GetSetlist(0)->GetItems()[0].key, "C END");
}

TEST(damaged_or_unknown_lines_are_skipped)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, "SETLISTS_V4\nITEM:orphan\t/x.pdf\nSETLIST:Gig\n"
                    "ITEM:no path\nFUTURE:thing\nITEM:Song\t/song.pdf\n"
                    "BPM:fast\nEND\n");
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    CHECK_EQ(manager.GetSetlist(0)->GetItemCount(), 1u);
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].bpm, 0);
}

TEST(folder_without_its_own_line_is_recreated)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, "SETLISTS_V4\nSETLIST:Gig\nIN:Tour\nEND\n");
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    CHECK_EQ(manager.GetFolders().size(), 1u);
    CHECK_EQ(manager.GetFolders()[0].name, "Tour");
}

// --- Remembered song details --------------------------------------------------

namespace
{
const std::string kOldFile = "SETLISTS_V4\nSETLIST:Gig\n"
                             "ITEM:Song\t/song.pdf\nKEY:G\nEND\n";
}

TEST(old_files_teach_song_details)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, "SETLISTS_V4\nSETLIST:A\nITEM:Song\t/song.pdf\nKEY:G\n"
                    "SETLIST:B\nITEM:Song\t/song.pdf\nBPM:80\nEND\n");
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    const SongDetails *details = manager.GetSongDetails("/song.pdf");
    CHECK(details != nullptr);
    if (!details)
        return;
    CHECK_EQ(details->key, "G");
    CHECK_EQ(details->bpm, 80);
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].bpm, 0);
    CHECK_EQ(manager.GetSetlist(1)->GetItems()[0].key, "");
}

TEST(details_survive_deleting_the_setlist)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"/song.pdf"});
    CHECK(manager.SetItemDetails(0, 0, {"Eb", 104, "Capo 2\nSlow end"}));
    manager.RemoveSetlist(0);
    CHECK(manager.SaveToFile(file));

    SetlistManager loaded;
    CHECK(loaded.LoadFromFile(file));
    AddSetlist(loaded, "Next", {"/song.pdf"});
    const SetlistItem &item = loaded.GetSetlist(0)->GetItems()[0];
    CHECK_EQ(item.key, "Eb");
    CHECK_EQ(item.bpm, 104);
    CHECK_EQ(item.notes, "Capo 2\nSlow end");
}

TEST(first_v5_save_keeps_the_old_file)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, kOldFile);
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    CHECK(manager.SaveToFile(file));
    CHECK(manager.SaveToFile(file));
    CHECK_EQ(ReadFile(file).substr(0, 11), "SETLISTS_V5");
    CHECK_EQ(ReadFile(file + ".v4"), kOldFile);
    CHECK(!std::filesystem::exists(file + ".v4-2"));
}

TEST(existing_v4_backup_is_not_replaced)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, kOldFile);
    WriteFile(file + ".v4", "earlier");
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    CHECK(manager.SaveToFile(file));
    CHECK_EQ(ReadFile(file + ".v4"), "earlier");
    CHECK_EQ(ReadFile(file + ".v4-2"), kOldFile);
}

TEST(save_is_refused_when_the_old_version_cannot_be_backed_up)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, kOldFile);
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    // A folder in the file's place can't be copied as a file.
    std::filesystem::remove(file);
    std::filesystem::create_directories(file);
    WriteFile(dir.File("setlists.dat/keep"), "x");
    CHECK(!manager.SaveToFile(file));
    CHECK_EQ(ReadFile(dir.File("setlists.dat/keep")), "x");
}

TEST(old_location_needs_no_version_backup)
{
    TempDir dir;
    WriteFile(dir.File("old.dat"), kOldFile);
    SetlistManager manager;
    CHECK(manager.LoadFromFile(dir.File("new.dat"), dir.File("old.dat")));
    CHECK(manager.SaveToFile(dir.File("new.dat")));
    CHECK_EQ(ReadFile(dir.File("old.dat")), kOldFile);
}

// --- Leaving the app ----------------------------------------------------------

TEST(leaving_without_edits_keeps_what_another_window_saved)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    SetlistManager first;
    AddSetlist(first, "Original", {});
    CHECK(first.SaveToFile(file));
    SetlistManager second;
    CHECK(second.LoadFromFile(file));

    AddSetlist(first, "Added later", {});
    CHECK(first.SaveToFile(file));
    CHECK(second.SaveIfMissing(file));

    SetlistManager loaded;
    CHECK(loaded.LoadFromFile(file));
    CHECK_EQ(loaded.GetSetlistCount(), 2u);
}

TEST(leaving_moves_setlists_from_the_old_location)
{
    TempDir dir;
    const std::string current = dir.File("new.dat");
    const std::string old = dir.File("old.dat");
    SetlistManager writer;
    AddSetlist(writer, "Old", {});
    CHECK(writer.SaveToFile(old));

    SetlistManager manager;
    CHECK(manager.LoadFromFile(current, old));
    CHECK(manager.SaveIfMissing(current));
    SetlistManager loaded;
    CHECK(loaded.LoadFromFile(current));
    CHECK_EQ(loaded.GetSetlistCount(), 1u);
}

TEST(line_breaks_in_paths_survive)
{
    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    const std::string odd = "/a\\n\nEND\n.pdf"; // has a real \\n as well
    SetlistManager manager;
    AddSetlist(manager, "Set", {odd, "C:\\new\\b.pdf"});
    SongDetails details;
    details.key = "G";
    CHECK(manager.SetItemDetails(0, 0, details));
    CHECK(manager.SaveToFile(file));

    SetlistManager loaded;
    CHECK(loaded.LoadFromFile(file));
    CHECK_EQ(loaded.GetSetlist(0)->GetItemCount(), 2u);
    if (loaded.GetSetlist(0)->GetItemCount() != 2)
        return;
    CHECK_EQ(loaded.GetSetlist(0)->GetItems()[0].fullPath, odd);
    CHECK_EQ(loaded.GetSetlist(0)->GetItems()[0].key, "G");
    CHECK_EQ(loaded.GetSetlist(0)->GetItems()[1].fullPath, "C:\\new\\b.pdf");
    CHECK(loaded.GetSongDetails(odd) != nullptr);
}
