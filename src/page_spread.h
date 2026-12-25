#pragma once

#include <vector>

/** Size of a page in points. */
struct PageSize
{
    double width = 0.0;
    double height = 0.0;
};

/**
 * True if any two pages of a file fit side by side at full height. Decided for
 * the whole file, so pairs never shift partway through a song.
 */
bool PairFits(const std::vector<PageSize> &pages, double areaWidth,
              double areaHeight, double gap);
