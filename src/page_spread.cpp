#include "page_spread.h"

#include <algorithm>

double FreeWidth(const std::vector<PageSize> &pages, int count, double areaWidth,
                 double areaHeight, double gap)
{
    if (pages.empty() || areaWidth <= 0.0 || areaHeight <= 0.0)
        return -1.0;

    double widest = 0.0;
    for (const PageSize &page : pages)
    {
        if (page.width <= 0.0 || page.height <= 0.0)
            return -1.0;
        widest = (std::max)(widest, areaHeight * page.width / page.height);
    }
    return areaWidth - widest * count - gap * (count - 1);
}

bool PairFits(const std::vector<PageSize> &pages, double areaWidth,
              double areaHeight, double gap)
{
    return FreeWidth(pages, 2, areaWidth, areaHeight, gap) >= 0.0;
}
