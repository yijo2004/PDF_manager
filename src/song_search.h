#pragma once

#include <cstddef>
#include <string>
#include <vector>

/**
 * Join separated Korean letters into syllables. macOS stores some file names
 * that way, which otherwise look broken and don't match typed text.
 * All other bytes, valid UTF-8 or not, are returned unchanged.
 */
std::string ComposeHangul(const std::string &utf8);

/**
 * How well a name matches: every word of the query must appear in it, in any
 * order. Higher is better; -1 means no match.
 */
int SearchScore(const std::string &name, const std::string &query);

/** Indices of the matching names, best first; equal matches keep their order. */
std::vector<size_t> SearchNames(const std::vector<std::string> &names,
                                const std::string &query);

/**
 * The same, followed by those that match only in their contents. `contents`
 * has one entry for each name. Nothing is listed twice.
 */
std::vector<size_t> SearchNames(const std::vector<std::string> &names,
                                const std::vector<std::string> &contents,
                                const std::string &query);
