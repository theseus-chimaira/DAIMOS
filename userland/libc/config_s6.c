/** @file config_s6.c
 * @brief Parse colon-delimited configuration fields directly in counted SIXBIT storage.
 */
#include "config_s6.h"

/** @brief Extract the raw SIXBIT character at the given packed character index. */
static unsigned int
digit(const kword_t *p, unsigned int i)
{
        return (unsigned int)((p[i / 6U] >> (30U - i % 6U * 6U)) & 077UL);
}

/* Read-only field slices. The caller owns the bounded record and fields.
 * SIXBIT space is zero; TAB has no native representation. */
int
u_config_fields_s6(const kword_t *line, unsigned int len,
    unsigned int delimiter, struct u_s6_field *field, unsigned int max)
{
        int cursor, stop, n;
        unsigned int ch;

        cursor = 0;
        /* The u_s6_find contract limits records to 0777777 characters. */
        for (;;) {
                if (cursor == (int)len)
                        return 0;
                ch = digit(line, cursor);
                if (ch != 0U)
                        break;
                ++cursor;
        }
        if (ch == 003U)
                return 0;
        n = 0;
        for (;;) {
                if ((unsigned int)n == max)
                        return -1;
                stop = u_s6_find(line, len, cursor, delimiter);
                if (stop < 0)
                        stop = (int)len;
                while (cursor < stop && digit(line, cursor) == 0U)
                        ++cursor;
                field->first = cursor;
                if (cursor < stop) {
                        /* The first non-space bounds the reverse scan. */
                        cursor = stop;
                        do {
                                --cursor;
                        } while (digit(line, cursor) == 0U);
                        ++cursor;
                }
                field->len = cursor - field->first;
                ++n;
                ++field;
                if (stop == (int)len)
                        return n;
                cursor = stop + 1;
        }
}

/** @brief Open a counted SIXBIT path only after checking that it names a regular file. */
int
u_config_open_s6(const kword_t *path)
{
        struct vfs_stat st;

        if (dsys_stat((kword_t *)path, &st) != 0 || st.type != VFS_TYPE_REG)
                return -1;
        return dsys_open((kword_t *)path, SYS_O_RDONLY);
}

/** @brief Return a single packed word for a selected field of at most six characters. */
kword_t
u_config_word_s6(const kword_t *line,
    const struct u_s6_field *field)
{
        kword_t word;

        if (field->len == 0U || field->len > 6U)
                return 0UL;
        u_s6_slice(&word, line, field->first, field->len);
        return word;
}
