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
