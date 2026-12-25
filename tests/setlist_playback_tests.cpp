#include "test_support.h"

TEST(next_walks_pages_then_songs_and_stops_at_the_end)
{
    SetlistManager manager;
    FakeViewer viewer;
    viewer.documents = {{"a", 2}, {"b", 1}};
    AddSetlist(manager, "Gig", {"a", "b"});
    CHECK(manager.ActivateSetlist(0, viewer));
    CHECK(!manager.CanGoPrevious(viewer));
    CHECK(!manager.Previous(viewer));

    CHECK(manager.Next(viewer));
    CHECK_EQ(viewer.path, "a");
    CHECK_EQ(viewer.page, 1);
    CHECK(manager.Next(viewer));
    CHECK(manager.GetUnopenedSongs().empty());
    CHECK_EQ(viewer.path, "b");
    CHECK_EQ(viewer.page, 0);
    CHECK(!manager.CanGoNext(viewer));
    CHECK(!manager.Next(viewer));
    CHECK_EQ(manager.GetActiveItemIndex(), 1);
}

TEST(previous_into_a_song_opens_its_last_page)
{
    SetlistManager manager;
    FakeViewer viewer;
    viewer.documents = {{"a", 3}, {"b", 1}};
    AddSetlist(manager, "Gig", {"a", "b"});
    CHECK(manager.JumpToItem(0, 1, viewer));
    CHECK(manager.Previous(viewer));
    CHECK_EQ(viewer.path, "a");
    CHECK_EQ(viewer.page, 2);
}

TEST(zoom_is_kept_between_songs)
{
    SetlistManager manager;
    FakeViewer viewer;
    viewer.documents = {{"a", 1}, {"b", 1}};
    AddSetlist(manager, "Gig", {"a", "b"});
    CHECK(manager.ActivateSetlist(0, viewer));
    viewer.SetZoom(1.5f);
    CHECK(manager.Next(viewer));
    CHECK_EQ(viewer.GetZoom(), 1.5f);
}

TEST(next_skips_songs_that_cannot_be_opened)
{
    SetlistManager manager;
    FakeViewer viewer;
    viewer.documents = {{"a", 1}, {"d", 1}};
    AddSetlist(manager, "Gig", {"a", "missing 1", "missing 2", "d"});
    CHECK(manager.ActivateSetlist(0, viewer));
    CHECK(manager.Next(viewer));
    CHECK_EQ(viewer.path, "d");
    CHECK(manager.GetUnopenedSongs() ==
          (std::vector<std::string>{"missing 1", "missing 2"}));
    CHECK_EQ(manager.GetActiveItemIndex(), 3);
}

TEST(previous_skips_songs_that_cannot_be_opened)
{
    SetlistManager manager;
    FakeViewer viewer;
    viewer.documents = {{"a", 2}, {"c", 1}};
    AddSetlist(manager, "Gig", {"a", "missing", "c"});
    CHECK(manager.JumpToItem(0, 2, viewer));
    CHECK(manager.Previous(viewer));
    CHECK_EQ(viewer.path, "a");
    CHECK_EQ(viewer.page, 1);
    CHECK_EQ(manager.GetActiveItemIndex(), 0);
}

TEST(current_song_stays_when_no_later_song_opens)
{
    SetlistManager manager;
    FakeViewer viewer;
    viewer.documents = {{"a", 1}};
    AddSetlist(manager, "Gig", {"a", "missing 1", "missing 2"});
    CHECK(manager.ActivateSetlist(0, viewer));
    CHECK(!manager.Next(viewer));
    CHECK_EQ(manager.GetUnopenedSongs().size(), 2u);
    CHECK_EQ(viewer.path, "a");
    CHECK_EQ(manager.GetActiveItemIndex(), 0);
}

TEST(jumping_to_a_missing_song_keeps_the_current_one)
{
    SetlistManager manager;
    FakeViewer viewer;
    viewer.documents = {{"a", 1}};
    AddSetlist(manager, "Gig", {"a", "missing"});
    AddSetlist(manager, "Empty", {});
    CHECK(manager.ActivateSetlist(0, viewer));
    CHECK(!manager.JumpToItem(0, 1, viewer));
    CHECK(!manager.JumpToItem(0, 9, viewer));
    CHECK(!manager.ActivateSetlist(1, viewer));
    CHECK_EQ(manager.GetActiveSetlistIndex(), 0);
    CHECK_EQ(manager.GetActiveItemIndex(), 0);
}
