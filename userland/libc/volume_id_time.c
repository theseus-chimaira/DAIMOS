/** @file volume_id_time.c
 * @brief Convert Gregorian UTC and packed kernel timestamps into volume-ID time slots.
 */
#include "volume_id.h"

/** @brief Determine whether the Gregorian year includes February 29. */
static int leap(unsigned int y)
{
        return y % 4U == 0U && (y % 100U != 0U || y % 400U == 0U);
}

/** @brief Validate Gregorian UTC components and convert to four-second slots since 2000 within the supported range. */
int volume_id_time(unsigned int year, unsigned int month,
    unsigned int day, unsigned int hour, unsigned int minute,
    unsigned int second, unsigned long *result)
{
        static const unsigned char days[] = {
            31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
        };
        unsigned int y, m, limit;
        unsigned long n;

        if (!result || year < 2000U || year > 2136U || month < 1U ||
            month > 12U || hour > 23U || minute > 59U || second > 59U)
                return -1;
        limit = days[month - 1U] + (month == 2U && leap(year));
        if (day < 1U || day > limit)
                return -1;
        y = year - 2000U;
        /* Count leap years before this year, including 2000, not 2100. */
        n = (unsigned long)y * 365UL + (y + 3U) / 4U;
        if (year > 2100U)
                --n;
        for (m = 1U; m < month; ++m)
                n += days[m - 1U];
        if (month > 2U && leap(year))
                ++n;
        n = (n + day - 1U) * 21600UL + hour * 900UL +
            minute * 15UL + second / 4U;
        if (n > VOLUME_ID_SLOT_MAX)
                return -1;
        *result = n;
        return 0;
}

/** @brief Decode the packed kernel UTC timestamp and convert it to the volume-ID time-slot representation. */
int volume_id_clock(unsigned long utc, unsigned long *result)
{
        unsigned int bcd, year;

        if (utc == 0UL || (utc & ~VOLUME_ID_MASK) != 0UL ||
            (utc & 0400000000000UL) != 0UL || (utc & 077UL) > 59UL)
                return -1;
        bcd = (unsigned int)((utc >> 26U) & 0377UL);
        if ((bcd >> 4U) > 9U || (bcd & 017U) > 9U)
                return -1;
        year = ((bcd >> 4U) * 10U) + (bcd & 017U) +
            ((utc & 0200000000000UL) != 0UL ? 2100U : 2000U);
        return volume_id_time(year, (unsigned int)((utc >> 22U) & 017UL),
            (unsigned int)((utc >> 17U) & 037UL),
            (unsigned int)((utc >> 12U) & 037UL),
            (unsigned int)((utc >> 6U) & 077UL),
            (unsigned int)(utc & 077UL), result);
}
