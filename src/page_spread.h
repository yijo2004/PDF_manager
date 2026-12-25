#pragma once

#include <vector>

/** Size of a page in points. */
struct PageSize
{
    double width = 0.0;
    double height = 0.0;
};

/**
 * Width left over when `count` pages of a file stand side by side at full
 * height. Negative if they don't fit. Decided for the whole file, like PairFits.
 */
double FreeWidth(const std::vector<PageSize> &pages, int count, double areaWidth,
                 double areaHeight, double gap);

/**
 * True if any two pages of a file fit side by side at full height. Decided for
 * the whole file, so pairs never shift partway through a song.
 */
bool PairFits(const std::vector<PageSize> &pages, double areaWidth,
              double areaHeight, double gap);
