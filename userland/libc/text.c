/** @file text.c
 * @brief Read SIXBIT text records with a bounded buffered reader and parse configuration lines.
 */
#include "text.h"

#define U_S6REC_TYPE_SHIFT 30U
#define U_S6REC_TYPE_MASK  077UL
#define U_S6REC_TEXT       1U
#define U_S6REC_LEN_MASK   077777777UL

/** @brief Initialize a text reader around an existing nonnegative descriptor. */
int
u_text_open_fd(struct u_text_reader *r, int fd)
{
        if (r == 0 || fd < 0)
                return -1;
        U_TEXT_READER_INIT(r, fd);
        return 0;
}

/* Packed-only clients do not need C-string path or record helpers. */
#ifndef U_LIBC_PACKED_ONLY
int
u_text_open(struct u_text_reader *r, const char *path)
{
        kword_t packed[U_PATH_WORDS];
        struct vfs_stat st;
        int fd;

        if (r == 0 || path == 0)
                return -1;
        if (u_s6_pack(packed, U_PATH_WORDS, path) != 0)
                return -1;
        if (dsys_stat(packed, &st) != 0 || st.type != VFS_TYPE_REG)
                return -1;
        fd = dsys_open(packed, SYS_O_RDONLY);
        if (fd < 0)
                return -1;
        return u_text_open_fd(r, fd);
}

#endif

/** @brief Consume a buffered word, refilling the reader when necessary. */
static int
u_text_next_word(struct u_text_reader *r, kword_t *wordp)
{
        int rc;

        if (r->pos == r->used) {
                rc = dsys_read_words(r->fd, r->words, U_TEXT_READ_WORDS);
                if (rc <= 0)
                        return rc;
                r->pos = 0U;
                r->used = (unsigned int)rc;
        }
        *wordp = r->words[r->pos++];
        return 1;
}

#ifndef U_LIBC_PACKED_ONLY
/** @brief Decode the next text record to a NUL-terminated character buffer, checking its capacity. */
int
u_text_getline(struct u_text_reader *r, char *buf, unsigned int size)
{
        kword_t header;
        kword_t word;
        kword_t len;
        unsigned int i;
        unsigned int words;
        unsigned int slot;
        unsigned int shift;
        int rc;

        if (r == 0 || r->fd < 0 || buf == 0 || size < 2U)
                return U_TEXT_ERROR;

        rc = u_text_next_word(r, &header);
        if (rc == 0)
                return U_TEXT_EOF;
        if (rc != 1 ||
            (unsigned int)((header >> U_S6REC_TYPE_SHIFT) &
            U_S6REC_TYPE_MASK) != U_S6REC_TEXT)
                return U_TEXT_ERROR;

        len = header & U_S6REC_LEN_MASK;
        words = (unsigned int)((len + 5UL) / 6UL);
        if (len + 1UL > (kword_t)size)
                return U_TEXT_ERROR;

        word = 0UL;
        slot = 6U;
        for (i = 0U; (kword_t)i < len; ++i) {
                if (slot == 6U) {
                        if (words == 0U ||
                            u_text_next_word(r, &word) != 1)
                                return U_TEXT_ERROR;
                        --words;
                        slot = 0U;
                }
                shift = 30U - slot * 6U;
                buf[i] = (char)(((word >> shift) & 077UL) + 040UL);
                ++slot;
        }
        while (words != 0U) {
                if (u_text_next_word(r, &word) != 1)
                        return U_TEXT_ERROR;
                --words;
        }
        buf[i] = 0;
        return (int)i;
}

#endif

#ifndef U_LIBC_CONFIG
/* Read exactly one bounded record. A private buffered reader may read
 * ahead; a shared descriptor must not consume any later record. The
 * header, overflow drain and padding rules are common to both paths. */
static int
u_text_packed(struct u_text_reader *r, int fd, kword_t *buf,
    unsigned int words)
{
        kword_t header, word;
        int len, payload, left, rc;
        kword_t *dst;

        if (fd < 0 || !buf || !words)
                return U_TEXT_ERROR;
        rc = r ? u_text_next_word(r, &header) :
            dsys_read_words(fd, &header, 1U);
        if (rc == 0)
                return U_TEXT_EOF;
        if (rc != 1 || (header >> U_S6REC_TYPE_SHIFT) != U_S6REC_TEXT)
                return U_TEXT_ERROR;
        len = (int)(header & U_S6REC_LEN_MASK);
        payload = (len + 5) / 6;
        left = payload;
        if ((unsigned int)payload > words) {
                /* Oversized records are consumed, without touching buf. */
                while (left-- > 0) {
                        rc = r ? u_text_next_word(r, &word) :
                            dsys_read_words(fd, &word, 1U);
                        if (rc != 1)
                                return U_TEXT_ERROR;
                }
                return U_TEXT_ERROR;
        }
        words -= (unsigned int)payload;
        dst = buf;
        while (left > 0) {
                rc = r ? u_text_next_word(r, dst) :
                    dsys_read_words(fd, dst, (unsigned int)left);
                if (rc <= 0 || rc > left)
                        return U_TEXT_ERROR;
                dst += rc;
                left -= rc;
        }
        while (words-- != 0U)
                *dst++ = 0;
        return len;
}

/** @brief Read one packed TEXT record through the buffered reader, without the record header. */
int
u_text_getpacked(struct u_text_reader *r, kword_t *buf, unsigned int words)
{
        return r ? u_text_packed(r, r->fd, buf, words) : U_TEXT_ERROR;
}

/** @brief Read one packed TEXT record directly from a descriptor without reading ahead. */
int
u_text_getpacked_fd(int fd, kword_t *buf, unsigned int words)
{
        return u_text_packed(0, fd, buf, words);
}

/** @brief Return the next text payload as a counted SIXBIT string. */
int
u_text_gets6(struct u_text_reader *r, kword_t *buf, unsigned int words)
{
        int n;

        if (buf == 0 || words < 2U)
                return U_TEXT_ERROR;
        n = u_text_getpacked(r, buf + 1U, words - 1U);
        if (n >= 0)
                buf[0] = (kword_t)n;
        return n;
}
#endif

/** @brief Close the owned descriptor and reset the reader state. */
void
u_text_close(struct u_text_reader *r)
{
        if (r != 0 && r->fd >= 0) {
                (void)dsys_close(r->fd);
                r->fd = -1;
                r->pos = 0U;
                r->used = 0U;
        }
}

#ifndef U_LIBC_PACKED_ONLY
/** @brief Recognize spaces and tabs used as configuration field whitespace. */
static int
u_text_space(char ch)
{
        return ch == ' ' || ch == '\t';
}

/** @brief Skip leading and remove trailing field whitespace in place. */
static char *
u_text_trim(char *s)
{
        char *end;

        while (u_text_space(*s))
                ++s;
        end = s;
        while (*end != 0)
                ++end;
        while (end != s && u_text_space(end[-1]))
                --end;
        *end = 0;
        return s;
}

/** @brief Split colon-delimited fields in place, trimming whitespace and ignoring blank or comment lines. */
int
u_text_fields(char *line, char **field, unsigned int max_fields)
{
        char *p;
        char *start;
        unsigned int n;

        if (line == 0 || field == 0 || max_fields == 0U)
                return -1;
        p = u_text_trim(line);
        if (*p == 0 || *p == '#')
                return 0;

        n = 0U;
        start = p;
        for (;;) {
                if (*p == ':' || *p == 0) {
                        if (n >= max_fields)
                                return -1;
                        if (*p == ':') {
                                *p = 0;
                                field[n++] = u_text_trim(start);
                                start = ++p;
                                continue;
                        }
                        field[n++] = u_text_trim(start);
                        return (int)n;
                }
                ++p;
        }
}

#ifndef U_LIBC_FIELDS_ONLY
/** @brief Split a key assignment into its key and whitespace-separated values within the supplied capacity. */
int
u_text_key(char *line, char **key, char **value, unsigned int max_values)
{
        char *p;
        char *rhs;
        unsigned int n;

        if (line == 0 || key == 0 ||
            (max_values != 0U && value == 0))
                return -1;
        p = u_text_trim(line);
        if (*p == 0 || *p == '#')
                return 0;

        rhs = p;
        while (*rhs != 0 && *rhs != '=')
                ++rhs;
        if (*rhs != '=')
                return -1;
        *rhs++ = 0;
        *key = u_text_trim(p);
        if (**key == 0)
                return -1;
        rhs = u_text_trim(rhs);

        n = 0U;
        while (*rhs != 0) {
                if (n >= max_values)
                        return -1;
                value[n++] = rhs;
                while (*rhs != 0 && !u_text_space(*rhs))
                        ++rhs;
                if (*rhs == 0)
                        break;
                *rhs++ = 0;
                while (u_text_space(*rhs))
                        ++rhs;
        }
        return (int)n;
}
#endif

#endif
