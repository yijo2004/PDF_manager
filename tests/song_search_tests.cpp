#include "test_support.h"

#include "song_search.h"

namespace
{
std::string Order(const std::vector<std::string> &names, const std::string &query)
{
    std::string order;
    for (size_t index : SearchNames(names, query))
        order += std::to_string(index);
    return order;
}
} // namespace

TEST(words_match_in_any_order)
{
    CHECK(SearchScore("Amazing Grace", "grace amaz") >= 0);
    CHECK(SearchScore("Amazing Grace", "AMAZING") >= 0);
    CHECK_EQ(SearchScore("Amazing Grace", "grace holy"), -1);
}

TEST(scattered_letters_do_not_match)
{
    CHECK_EQ(SearchScore("Amazing Grace", "azgr"), -1);
}

TEST(better_matches_come_first)
{
    CHECK_EQ(Order({"How Great Thou Art", "Great Is Thy Faithfulness",
                    "The Greatest"},
                   "great"),
             "102");
    // A later whole word beats an earlier part of a word.
    CHECK_EQ(Order({"Partial Art", "Party"}, "art"), "01");
    CHECK_EQ(SearchScore("Partial Art", "art"), SearchScore("Modern Art", "art"));
}

TEST(empty_query_keeps_everything_in_order)
{
    CHECK_EQ(Order({"B", "A"}, ""), "01");
    CHECK_EQ(Order({"B", "A"}, "   "), "01");
}

TEST(separated_korean_letters_match_typed_korean)
{
    const std::string separated = "\xE1\x84\x92\xE1\x85\xA1\xE1\x86\xAB"; // ㅎㅏㄴ
    const std::string whole = "\xED\x95\x9C";                             // 한
    CHECK_EQ(ComposeHangul(separated), whole);
    // Without a final consonant, followed by another syllable: 하나
    CHECK_EQ(ComposeHangul("\xE1\x84\x92\xE1\x85\xA1\xE1\x84\x82\xE1\x85\xA1"),
             "\xED\x95\x98\xEB\x82\x98");
    CHECK(SearchScore("1. " + separated + " song", whole) >= 0);
    CHECK(SearchScore(whole, separated) >= 0);
}

TEST(other_text_is_not_changed)
{
    for (const std::string &text :
         {std::string("Caf\xC3\xA9 \xE8\xAE\x9A\xE9\xA0\x8C \xF0\x9F\x8E\xB5"),
          std::string("bad \xFF\xE1\x84 \xC0"), std::string("\xE1\x84\x92"),
          std::string("\xE1\x86\xAB"), std::string()})
        CHECK_EQ(ComposeHangul(text), text);
}

TEST(names_are_found_before_contents)
{
    const std::vector<std::string> names = {"Sunday", "Grace night", "Easter",
                                            "Youth"};
    const std::vector<std::string> contents = {"Amazing Grace\nIt Is Well",
                                               "Amazing Grace", "Holy Holy Holy",
                                               "Grace Alone"};
    const auto order = [&](const std::string &query) {
        std::string found;
        for (size_t index : SearchNames(names, contents, query))
            found += std::to_string(index);
        return found;
    };
    CHECK_EQ(order("grace"), "130");
    CHECK_EQ(order("holy"), "2");
    CHECK_EQ(order("nothing"), "");
    CHECK_EQ(order(""), "0123");
}
