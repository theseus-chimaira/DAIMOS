/** @file volume_id_time.c
 * @brief Convert Gregorian UTC and packed kernel timestamps into volume-ID time slots.
 */
#include "volume_id.h"

/** @brief Validate Gregorian UTC components and convert to four-second slots since 2000 within the supported range. */
int volume_id_time(unsigned int year, unsigned int month,
    unsigned int day, unsigned int hour, unsigned int minute,
    unsigned int second, unsigned long *result)
{
        /* Common-year offsets, with a sentinel for December's end. */
        static const unsigned int start[] = {
            0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365
        };
        unsigned int y, offset, limit;
        int leap;
        unsigned long n;

        if (!result || year < 2000U || year > 2136U || month < 1U ||
            month > 12U || hour > 23U || minute > 59U || second > 59U)
                return -1;
        /* In 2000 through 2136 the only skipped leap year is 2100. */
        leap = (year & 3U) == 0U && year != 2100U;
        offset = start[month - 1U];
        limit = start[month] - offset + (month == 2U && leap);
        if (day < 1U || day > limit)
                return -1;
        y = year - 2000U;
        /* Count leap years before this year, including 2000, not 2100. */
        n = (unsigned long)y * 365UL + (y + 3U) / 4U;
        if (year > 2100U)
                --n;
        n += offset + day - 1U;
        if (month > 2U && leap)
                ++n;
        n = (n * 24UL + hour) * 60UL + minute;
        n = n * 15UL + second / 4U;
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
