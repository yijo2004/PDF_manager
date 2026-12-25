#include "test_support.h"

#include "page_spread.h"

TEST(portrait_pair_fits_a_wide_screen)
{
    const std::vector<PageSize> pages(3, {612, 792});
    CHECK(PairFits(pages, 1440, 842, 12));
    CHECK(!PairFits(pages, 1024, 768, 12));
}

TEST(one_landscape_page_turns_pairs_off)
{
    CHECK(!PairFits({{612, 792}, {792, 612}, {612, 792}}, 1440, 842, 12));
}

TEST(unusable_sizes_do_not_make_a_pair)
{
    CHECK(!PairFits({}, 1440, 842, 12));
    CHECK(!PairFits({{0, 0}}, 1440, 842, 12));
    CHECK(!PairFits({{612, 792}}, 0, 0, 12));
}

TEST(free_width_is_what_the_pages_leave_at_full_height)
{
    const std::vector<PageSize> pages(2, {500, 1000});
    CHECK(FreeWidth(pages, 1, 1600, 1000, 10) == 1100.0);
    CHECK(FreeWidth(pages, 2, 1600, 1000, 10) == 590.0);
    // The widest page counts, so it is the same on every page of the song.
    CHECK(FreeWidth({{500, 1000}, {1000, 1000}}, 1, 1600, 1000, 10) == 600.0);
}

TEST(no_free_width_when_pages_are_too_wide_or_unusable)
{
    CHECK(FreeWidth({{2000, 1000}}, 1, 1600, 1000, 10) < 0.0);
    CHECK(FreeWidth({}, 1, 1600, 1000, 10) < 0.0);
    CHECK(FreeWidth({{0, 0}}, 1, 1600, 1000, 10) < 0.0);
}
