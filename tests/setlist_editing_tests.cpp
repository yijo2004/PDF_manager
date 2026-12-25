#include "test_support.h"

namespace
{
/** Two setlists, with song "c" (index 2) of the second one playing. */
struct Playing
{
    SetlistManager manager;
    FakeViewer viewer;

    Playing()
    {
        viewer.documents = {{"x", 1}, {"a", 1}, {"b", 1}, {"c", 1}, {"d", 1}};
        AddSetlist(manager, "Other", {"x"});
        AddSetlist(manager, "Gig", {"a", "b", "c", "d"});
        CHECK(manager.JumpToItem(1, 2, viewer));
    }
    std::string ActiveSong() const
    {
        const SetlistItem *item = manager.GetActiveItem();
        return item ? item->fullPath : "";
    }
};
} // namespace

TEST(active_song_is_kept_for_every_move)
{
    for (size_t from = 0; from < 4; from++)
    {
        for (size_t to = 0; to < 4; to++)
        {
            Playing p;
            const std::string moved =
                p.manager.GetSetlist(1)->GetItems()[from].fullPath;
            CHECK(p.manager.MoveItem(1, from, to));
            CHECK_EQ(p.ActiveSong(), "c");
            CHECK_EQ(p.manager.GetSetlist(1)->GetItems()[to].fullPath, moved);
        }
    }
}

TEST(active_song_is_kept_for_every_insert_position)
{
    for (size_t position = 0; position <= 4; position++)
    {
        Playing p;
        CHECK(p.manager.InsertItem(1, position, "new", "new"));
        CHECK_EQ(p.ActiveSong(), "c");
        CHECK_EQ(p.manager.GetSetlist(1)->GetItems()[position].fullPath, "new");
    }
}

TEST(active_song_is_kept_when_another_is_removed)
{
    for (size_t index : {0, 1, 3})
    {
        Playing p;
        CHECK(p.manager.RemoveItem(1, index));
        CHECK_EQ(p.ActiveSong(), "c");
    }
}

TEST(removing_the_active_song_stops_playback)
{
    Playing p;
    CHECK(p.manager.RemoveItem(1, 2));
    CHECK(!p.manager.IsActive());
}

TEST(clearing_the_active_setlist_stops_playback)
{
    Playing p;
    CHECK(p.manager.ClearSetlist(1));
    CHECK(!p.manager.IsActive());
    CHECK_EQ(p.manager.GetSetlist(1)->GetItemCount(), 0u);
}

TEST(editing_another_setlist_does_not_affect_playback)
{
    Playing p;
    CHECK(p.manager.InsertItem(0, 0, "new", "new"));
    CHECK(p.manager.MoveItem(0, 0, 1));
    CHECK(p.manager.RemoveItem(0, 0));
    CHECK(p.manager.ClearSetlist(0));
    CHECK_EQ(p.ActiveSong(), "c");
}

TEST(active_song_is_kept_when_an_earlier_setlist_is_removed)
{
    Playing p;
    CHECK(p.manager.RemoveSetlist(0));
    CHECK_EQ(p.manager.GetActiveSetlistIndex(), 0);
    CHECK_EQ(p.ActiveSong(), "c");
}

TEST(removing_the_active_setlist_stops_playback)
{
    Playing p;
    CHECK(p.manager.RemoveSetlist(1));
    CHECK(!p.manager.IsActive());
    CHECK_EQ(p.manager.GetLastPlayedSetlistIndex(), -1);
}

TEST(active_song_is_kept_when_a_setlist_is_duplicated)
{
    for (size_t index : {0, 1})
    {
        Playing p;
        const int copy = p.manager.DuplicateSetlist(index);
        CHECK_EQ(copy, static_cast<int>(index) + 1);
        CHECK_EQ(p.ActiveSong(), "c");
        // The original keeps playing, not the copy.
        CHECK_EQ(p.manager.GetSetlist(static_cast<size_t>(
                     p.manager.GetActiveSetlistIndex()))->GetName(), "Gig");
    }
}

TEST(resume_position_follows_its_setlist)
{
    Playing p;
    p.manager.Deactivate();
    CHECK_EQ(p.manager.GetLastPlayedSetlistIndex(), 1);
    CHECK_EQ(p.manager.GetLastPlayedItemIndex(), 2);
    p.manager.DuplicateSetlist(0);
    CHECK_EQ(p.manager.GetLastPlayedSetlistIndex(), 2);
    p.manager.RemoveSetlist(0);
    CHECK_EQ(p.manager.GetLastPlayedSetlistIndex(), 1);
}

TEST(out_of_range_edits_are_rejected)
{
    Playing p;
    CHECK(!p.manager.MoveItem(1, 0, 4));
    CHECK(!p.manager.MoveItem(1, 4, 0));
    CHECK(!p.manager.RemoveItem(1, 4));
    CHECK(!p.manager.RemoveItem(9, 0));
    CHECK(!p.manager.RemoveSetlist(9));
    CHECK(!p.manager.InsertItem(9, 0, "n", "n"));
    CHECK(!p.manager.InsertItem(1, 0, "no path", ""));
    CHECK_EQ(p.manager.DuplicateSetlist(9), -1);
    CHECK_EQ(p.ActiveSong(), "c");
}

TEST(folder_names_stay_unique_and_setlists_follow_renames)
{
    SetlistManager manager;
    AddSetlist(manager, "Gig", {});
    manager.CreateFolder("Tour");
    manager.CreateFolder("Tour");
    CHECK_EQ(manager.GetFolders()[1].name, "Tour 2");

    CHECK(manager.MoveSetlistToFolder(0, "Tour 2"));
    CHECK(!manager.MoveSetlistToFolder(0, "No such folder"));
    CHECK(manager.RenameFolder(1, "Summer"));
    CHECK_EQ(manager.GetSetlist(0)->GetFolder(), "Summer");
    CHECK(manager.RemoveFolder(1));
    CHECK_EQ(manager.GetSetlist(0)->GetFolder(), "");
    CHECK_EQ(manager.GetSetlistCount(), 1u);
}

TEST(added_song_starts_with_remembered_details)
{
    SetlistManager manager;
    AddSetlist(manager, "One", {"/song.pdf"});
    CHECK(manager.SetItemDetails(0, 0, {"G", 92, "Capo 2"}));
    AddSetlist(manager, "Two", {"/song.pdf"});
    const SetlistItem &item = manager.GetSetlist(1)->GetItems()[0];
    CHECK_EQ(item.key, "G");
    CHECK_EQ(item.bpm, 92);
    CHECK_EQ(item.notes, "Capo 2");
}

TEST(editing_details_leaves_other_setlists_alone)
{
    SetlistManager manager;
    AddSetlist(manager, "One", {"/song.pdf"});
    manager.SetItemDetails(0, 0, {"G", 92, ""});
    AddSetlist(manager, "Two", {"/song.pdf"});
    manager.SetItemDetails(1, 0, {"A", 92, ""});
    AddSetlist(manager, "Three", {"/song.pdf"});
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].key, "G");
    CHECK_EQ(manager.GetSetlist(1)->GetItems()[0].key, "A");
    CHECK_EQ(manager.GetSetlist(2)->GetItems()[0].key, "A");
    CHECK(!manager.SetItemDetails(0, 5, {}));
    CHECK(!manager.SetItemDetails(9, 0, {}));
}

TEST(clearing_a_detail_is_remembered)
{
    SetlistManager manager;
    AddSetlist(manager, "One", {"/song.pdf"});
    manager.SetItemDetails(0, 0, {"G", 92, ""});
    manager.SetItemDetails(0, 0, {"", 92, ""});
    AddSetlist(manager, "Two", {"/song.pdf"});
    CHECK_EQ(manager.GetSetlist(1)->GetItems()[0].key, "");
    CHECK_EQ(manager.GetSetlist(1)->GetItems()[0].bpm, 92);
}

TEST(editing_one_detail_keeps_newer_remembered_ones)
{
    SetlistManager manager;
    AddSetlist(manager, "One", {"/song.pdf"});
    AddSetlist(manager, "Two", {"/song.pdf"});
    manager.SetItemDetails(1, 0, {"G", 0, "Capo 2"});
    manager.SetItemDetails(0, 0, {"", 90, ""});
    AddSetlist(manager, "Three", {"/song.pdf"});
    const SetlistItem &item = manager.GetSetlist(2)->GetItems()[0];
    CHECK_EQ(item.key, "G");
    CHECK_EQ(item.bpm, 90);
    CHECK_EQ(item.notes, "Capo 2");
}

TEST(new_setlists_do_not_reuse_a_name)
{
    SetlistManager manager;
    manager.CreateSetlist("");
    manager.CreateSetlist("");
    manager.RemoveSetlist(0);
    const size_t added = manager.CreateSetlist("");
    CHECK(manager.GetSetlist(added)->GetName() !=
          manager.GetSetlist(0)->GetName());
}
