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
        unsigned int first, end, stop, n;
        int pos;

        first = 0U;
        while (first < len && digit(line, first) == 0U)
                ++first;
        if (first == len || digit(line, first) == 003U)
                return 0;
        n = 0U;
        for (;;) {
                if (n == max)
                        return -1;
                pos = u_s6_find(line, len, first, delimiter);
                stop = pos < 0 ? len : (unsigned int)pos;
                end = stop;
                while (first < end && digit(line, first) == 0U)
                        ++first;
                while (end > first && digit(line, end - 1U) == 0U)
                        --end;
                field[n].first = first;
                field[n].len = end - first;
                ++n;
                if (pos < 0)
                        return (int)n;
                first = stop + 1U;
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
