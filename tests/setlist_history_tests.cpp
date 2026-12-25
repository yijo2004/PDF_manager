#include "test_support.h"

#include <utility>

#include "setlist_history.h"

namespace
{
/** Everything that would be saved, as text. */
std::string Contents(SetlistManager &manager)
{
    TempDir dir;
    CHECK(manager.SaveToFile(dir.File("setlists.dat")));
    return ReadFile(dir.File("setlists.dat"));
}
} // namespace

TEST(undo_and_redo_restore_every_edit)
{
    const std::vector<std::pair<const char *, std::function<void(SetlistManager &)>>>
        edits = {
            {"add", [](auto &m) { m.InsertItem(0, 1, "New", "/new.pdf"); }},
            {"remove", [](auto &m) { m.RemoveItem(0, 1); }},
            {"move", [](auto &m) { m.MoveItem(0, 0, 2); }},
            {"clear", [](auto &m) { m.ClearSetlist(0); }},
            {"delete", [](auto &m) { m.RemoveSetlist(0); }},
            {"duplicate", [](auto &m) { m.DuplicateSetlist(0); }},
            {"create", [](auto &m) { m.CreateSetlist("Third"); }},
            {"rename", [](auto &m) { m.GetSetlist(0)->SetName("Renamed"); }},
            {"details", [](auto &m) { m.SetItemDetails(0, 0, {"A", 90, "x"}); }},
            {"folder create", [](auto &m) { m.CreateFolder("New"); }},
            {"folder rename", [](auto &m) { m.RenameFolder(0, "Other"); }},
            {"folder delete", [](auto &m) { m.RemoveFolder(0); }},
            {"folder move", [](auto &m) { m.MoveSetlistToFolder(1, "Tour"); }},
        };
    for (const auto &[name, edit] : edits)
    {
        SetlistManager manager;
        manager.CreateFolder("Tour");
        AddSetlist(manager, "Gig", {"/a.pdf", "/b.pdf", "/c.pdf"});
        AddSetlist(manager, "Other gig", {"/a.pdf"});
        manager.MoveSetlistToFolder(0, "Tour");
        SetlistHistory history(manager);
        const std::string before = Contents(manager);
        edit(manager);
        const std::string after = Contents(manager);
        if (before == after)
            ReportFailure(__FILE__, __LINE__, std::string("no change: ") + name);
        history.Commit(name);

        CHECK(history.CanUndo());
        CHECK_EQ(history.Undo(), std::string(name));
        CHECK_EQ(Contents(manager), before);
        CHECK(!history.CanUndo());
        CHECK(history.CanRedo());
        CHECK_EQ(history.Redo(), std::string(name));
        CHECK_EQ(Contents(manager), after);
        CHECK(!history.CanRedo());
    }
}

TEST(undo_keeps_the_active_song)
{
    FakeViewer viewer;
    viewer.documents = {{"a", 1}, {"b", 1}, {"c", 1}};
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"a", "b", "c"});
    SetlistHistory history(manager);
    CHECK(manager.JumpToItem(0, 1, viewer));
    manager.RemoveItem(0, 0);
    history.Commit("remove");
    CHECK_EQ(manager.GetActiveItemIndex(), 0);
    history.Undo();
    CHECK_EQ(manager.GetActiveSetlistIndex(), 0);
    CHECK_EQ(manager.GetActiveItemIndex(), 1);
    CHECK_EQ(viewer.path, "b");
}

TEST(undo_affects_only_the_chosen_copy)
{
    FakeViewer viewer;
    viewer.documents = {{"x", 1}, {"y", 1}};
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"x", "y", "x"});
    SetlistHistory history(manager);
    CHECK(manager.JumpToItem(0, 2, viewer));
    manager.RemoveItem(0, 0);
    history.Commit("remove");
    CHECK_EQ(manager.GetActiveItemIndex(), 1);
    history.Undo();
    CHECK_EQ(manager.GetSetlist(0)->GetItemCount(), 3u);
    CHECK_EQ(manager.GetActiveItemIndex(), 2);
}

TEST(undoing_the_active_songs_addition_stops_playback)
{
    FakeViewer viewer;
    viewer.documents = {{"a", 1}, {"b", 1}};
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"a"});
    SetlistHistory history(manager);
    manager.InsertItem(0, 1, "b", "b");
    history.Commit("add");
    CHECK(manager.JumpToItem(0, 1, viewer));
    history.Undo();
    CHECK(!manager.IsActive());
    CHECK_EQ(viewer.path, "b");
}

TEST(undo_follows_the_active_setlist_past_a_copy)
{
    FakeViewer viewer;
    viewer.documents = {{"a", 1}, {"b", 1}};
    SetlistManager manager;
    AddSetlist(manager, "One", {"a"});
    AddSetlist(manager, "Two", {"b"});
    SetlistHistory history(manager);
    manager.DuplicateSetlist(0);
    history.Commit("duplicate");
    CHECK(manager.JumpToItem(2, 0, viewer));
    history.Undo();
    CHECK_EQ(manager.GetActiveSetlistIndex(), 1);
    history.Redo();
    CHECK_EQ(manager.GetActiveSetlistIndex(), 2);
}

TEST(a_new_edit_clears_redo)
{
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"a", "b"});
    SetlistHistory history(manager);
    manager.RemoveItem(0, 0);
    history.Commit("remove");
    history.Undo();
    manager.MoveItem(0, 0, 1);
    history.Commit("move");
    CHECK(!history.CanRedo());
}

TEST(history_keeps_fifty_steps)
{
    SetlistManager manager;
    AddSetlist(manager, "0", {});
    SetlistHistory history(manager);
    for (int i = 1; i <= 60; i++)
    {
        manager.GetSetlist(0)->SetName(std::to_string(i));
        history.Commit("rename");
    }
    int steps = 0;
    while (history.CanUndo())
    {
        history.Undo();
        steps++;
    }
    CHECK_EQ(steps, 50);
    CHECK_EQ(manager.GetSetlist(0)->GetName(), "10");
}

TEST(undo_with_no_history_does_nothing)
{
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"a"});
    SetlistHistory history(manager);
    CHECK_EQ(history.Undo(), "");
    CHECK_EQ(history.Redo(), "");
    CHECK_EQ(manager.GetSetlistCount(), 1u);
}

TEST(opening_a_folder_is_not_an_undo_step)
{
    SetlistManager manager;
    manager.CreateFolder("Tour");
    manager.SetFolderExpanded(0, false);
    AddSetlist(manager, "Gig", {"a"});
    SetlistHistory history(manager);
    manager.RemoveItem(0, 0);
    history.Commit("remove");
    manager.SetFolderExpanded(0, true);
    history.Amend();
    history.Undo();
    CHECK(manager.GetFolders()[0].expanded);
    CHECK_EQ(manager.GetSetlist(0)->GetItemCount(), 1u);
    CHECK(!history.CanUndo());
}

TEST(revert_drops_changes_since_the_last_step)
{
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"a"});
    SetlistHistory history(manager);
    manager.SetItemDetails(0, 0, {"G", 0, ""});
    history.Revert();
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].key, "");
    CHECK(manager.GetSongDetails("a") == nullptr);
    CHECK(!history.CanUndo());
}

TEST(a_song_can_be_made_current_without_reloading_it)
{
    SetlistManager manager;
    AddSetlist(manager, "Gig", {"a", "b"});
    CHECK(manager.SetActiveItem(0, 1));
    CHECK_EQ(manager.GetActiveItemIndex(), 1);
    CHECK(!manager.SetActiveItem(0, 2));
    CHECK(!manager.SetActiveItem(1, 0));
    CHECK_EQ(manager.GetActiveItemIndex(), 1);
}
