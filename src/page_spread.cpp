#include "page_spread.h"

#include <algorithm>

bool PairFits(const std::vector<PageSize> &pages, double areaWidth,
              double areaHeight, double gap)
{
    if (pages.empty() || areaWidth <= 0.0 || areaHeight <= 0.0)
        return false;

    double widest = 0.0;
    for (const PageSize &page : pages)
    {
        if (page.width <= 0.0 || page.height <= 0.0)
            return false;
        widest = (std::max)(widest, areaHeight * page.width / page.height);
    }
    return widest * 2.0 + gap <= areaWidth;
}
