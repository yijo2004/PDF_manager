#include "song_search.h"

#include <algorithm>
#include <sstream>
#include <utility>

namespace
{
constexpr int kLeadBase = 0x1100, kLeads = 19;
constexpr int kVowelBase = 0x1161, kVowels = 21;
constexpr int kTailBase = 0x11A7, kTails = 28; // tail 0 means none
constexpr int kSyllableBase = 0xAC00;

/** The code point of a 3-byte sequence at `at`, or -1. All jamo use 3 bytes. */
int ReadThreeBytes(const std::string &text, size_t at)
{
    if (at + 3 > text.size())
        return -1;
    const auto byte = [&](size_t i) {
        return static_cast<int>(static_cast<unsigned char>(text[at + i]));
    };
    if ((byte(0) & 0xF0) != 0xE0 || (byte(1) & 0xC0) != 0x80 ||
        (byte(2) & 0xC0) != 0x80)
        return -1;
    return ((byte(0) & 0x0F) << 12) | ((byte(1) & 0x3F) << 6) | (byte(2) & 0x3F);
}

void AppendThreeBytes(std::string &text, int codePoint)
{
    text += static_cast<char>(0xE0 | (codePoint >> 12));
    text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
    text += static_cast<char>(0x80 | (codePoint & 0x3F));
}

bool InRange(int value, int base, int count)
{
    return value >= base && value < base + count;
}

/** Composed, with ASCII letters in lower case. */
std::string Normalize(const std::string &text)
{
    std::string result = ComposeHangul(text);
    for (char &c : result)
    {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    }
    return result;
}

bool IsWordByte(char c)
{
    const auto byte = static_cast<unsigned char>(c);
    return byte >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
           c == '\'';
}

/** 4 for a whole word, 2 for the start of a word, 1 elsewhere, 0 if absent. */
int WordScore(const std::string &name, const std::string &word)
{
    int best = 0;
    for (size_t at = name.find(word); at != std::string::npos;
         at = name.find(word, at + 1))
    {
        const size_t end = at + word.size();
        const bool starts = at == 0 || !IsWordByte(name[at - 1]);
        const bool ends = end == name.size() || !IsWordByte(name[end]);
        best = (std::max)(best, starts && ends ? 4 : starts ? 2 : 1);
    }
    return best;
}
} // namespace

std::string ComposeHangul(const std::string &utf8)
{
    std::string result;
    result.reserve(utf8.size());
    size_t i = 0;
    while (i < utf8.size())
    {
        const int lead = ReadThreeBytes(utf8, i);
        const int vowel = ReadThreeBytes(utf8, i + 3);
        if (!InRange(lead, kLeadBase, kLeads) ||
            !InRange(vowel, kVowelBase, kVowels))
        {
            result += utf8[i++];
            continue;
        }
        i += 6;
        const int tail = ReadThreeBytes(utf8, i);
        const bool hasTail = InRange(tail, kTailBase + 1, kTails - 1);
        if (hasTail)
            i += 3;
        AppendThreeBytes(result,
                         kSyllableBase +
                             ((lead - kLeadBase) * kVowels + vowel - kVowelBase) *
                                 kTails +
                             (hasTail ? tail - kTailBase : 0));
    }
    return result;
}

int SearchScore(const std::string &name, const std::string &query)
{
    const std::string text = Normalize(name);
    std::istringstream words(Normalize(query));
    std::string word;
    int score = 0;
    bool first = true;
    while (words >> word)
    {
        const int wordScore = WordScore(text, word);
        if (wordScore == 0)
            return -1;
        score += wordScore;
        if (first && text.rfind(word, 0) == 0)
            score++;
        first = false;
    }
    return score;
}

std::vector<size_t> SearchNames(const std::vector<std::string> &names,
                                const std::string &query)
{
    std::vector<std::pair<int, size_t>> matches;
    for (size_t i = 0; i < names.size(); i++)
    {
        const int score = SearchScore(names[i], query);
        if (score >= 0)
            matches.emplace_back(score, i);
    }
    std::stable_sort(matches.begin(), matches.end(),
                     [](const auto &a, const auto &b) { return a.first > b.first; });

    std::vector<size_t> result;
    result.reserve(matches.size());
    for (const auto &match : matches)
        result.push_back(match.second);
    return result;
}

std::vector<size_t> SearchNames(const std::vector<std::string> &names,
                                const std::vector<std::string> &contents,
                                const std::string &query)
{
    std::vector<size_t> result = SearchNames(names, query);
    std::vector<bool> listed(names.size(), false);
    for (size_t index : result)
        listed[index] = true;
    for (size_t index : SearchNames(contents, query))
    {
        if (index < listed.size() && !listed[index])
            result.push_back(index);
    }
    return result;
}
