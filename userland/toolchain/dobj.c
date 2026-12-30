/*
 * Native streaming DOBJ1/DOBJ3 object and DARC1 archive readers, writers,
 * validation and word I/O helpers.
 */

#include "dobj.h"

#define ND_HALF_MASK 0777777UL

/* Extract the left 18-bit half of a native word. */
kword_t
nd_lh(kword_t w)
{
        return (w >> 18) & ND_HALF_MASK;
}

/* Extract the right 18-bit half of a native word. */
kword_t
nd_rh(kword_t w)
{
        return w & ND_HALF_MASK;
}

/* Combine two masked 18-bit halves into one 36-bit word. */
kword_t
nd_halves(kword_t lh, kword_t rh)
{
        return ((lh & ND_HALF_MASK) << 18) | (rh & ND_HALF_MASK);
}

/*
 * Pack six characters into a SIXBIT magic word, substituting spaces for
 * out-of-range characters.
 */
kword_t
nd_magic(const char *s)
{
        kword_t w;
        unsigned int i;
        unsigned int ch;

        w = 0UL;
        for (i = 0U; i < 6U; ++i) {
                ch = (unsigned int)(unsigned char)s[i];
                if (ch < 040U || ch > 0137U)
                        ch = 040U;
                w = (w << 6) | (kword_t)((ch - 040U) & 077U);
        }
        return w;
}

/*
 * Return the number of four-character object-name words needed for the
 * given length.
 */
unsigned int
nd_name_words(unsigned int len)
{
        return (len + 3U) / 4U;
}

/* Count C characters up to the terminating NUL. */
unsigned int
nd_strlen(const char *s)
{
        unsigned int n;
        n = 0U;
        while (s[n] != 0)
                ++n;
        return n;
}

/* Compare two NUL-terminated strings for exact case-sensitive equality. */
int
nd_streq(const char *a, const char *b)
{
        unsigned int i;
        for (i = 0U; a[i] != 0 || b[i] != 0; ++i)
                if (a[i] != b[i])
                        return 0;
        return 1;
}

/*
 * Copy a C string including its terminating NUL into caller-provided
 * storage.
 */
void
nd_strcpy(char *dst, const char *src)
{
        unsigned int i;
        for (i = 0U;; ++i) {
                dst[i] = src[i];
                if (src[i] == 0)
                        break;
        }
}

/* Seek to an absolute native word offset and verify the returned position. */
int
nd_seek(int fd, kword_t word)
{
        return dsys_seek(fd, word, SYS_SEEK_SET) == word ? 0 : -1;
}

/*
 * Read the requested word count, continuing after positive short reads and
 * failing on nonpositive reads.
 */
int
nd_read_exact(int fd, kword_t *dst, unsigned int words)
{
        unsigned int done;
        int n;

        done = 0U;
        while (done < words) {
                n = dsys_read_words(fd, &dst[done], words - done);
                if (n <= 0)
                        return -1;
                done += (unsigned int)n;
        }
        return 0;
}

/* Write the complete native word buffer using u_write_words_all. */
int
nd_write_exact(int fd, const kword_t *src, unsigned int words)
{
        return u_write_words_all(fd, src, words);
}

/* Seek to an absolute word offset and read the requested words. */
int
nd_read_at(int fd, kword_t word, kword_t *dst, unsigned int words)
{
        return nd_seek(fd, word) != 0 ? -1 : nd_read_exact(fd, dst, words);
}

/* Seek to an absolute word offset and write the requested words. */
int
nd_write_at(int fd, kword_t word, const kword_t *src, unsigned int words)
{
        return nd_seek(fd, word) != 0 ? -1 : nd_write_exact(fd, src, words);
}

/*
 * Unpack an explicitly counted object name from four 9-bit slots per word,
 * retaining seven character bits and adding a NUL.
 */
int
nd_read_name(int fd, unsigned int len, char *name)
{
        unsigned int pos;
        unsigned int i;
        unsigned int j;
        kword_t w;
        unsigned int v[4];

        if (len > ND_NAME_MAX)
                return -1;
        pos = 0U;
        for (i = 0U; i < nd_name_words(len); ++i) {
                if (nd_read_exact(fd, &w, 1U) != 0)
                        return -1;
                v[0] = (unsigned int)((w >> 27) & 0777UL);
                v[1] = (unsigned int)((w >> 18) & 0777UL);
                v[2] = (unsigned int)((w >> 9) & 0777UL);
                v[3] = (unsigned int)(w & 0777UL);
                for (j = 0U; j < 4U && pos < len; ++j)
                        name[pos++] = (char)(v[j] & 0177U);
        }
        name[len] = 0;
        return 0;
}

/*
 * Encode a bounded C name in four 9-bit character slots per native word,
 * retaining seven character bits.
 */
int
nd_write_name(int fd, const char *name)
{
        unsigned int len;
        unsigned int pos;
        unsigned int i;
        unsigned int j;
        kword_t w;

        len = nd_strlen(name);
        if (len > ND_NAME_MAX)
                return -1;
        pos = 0U;
        for (i = 0U; i < nd_name_words(len); ++i) {
                w = 0UL;
                for (j = 0U; j < 4U; ++j) {
                        w <<= 9;
                        if (pos < len)
                                w |= (kword_t)((unsigned char)name[pos++] &
                                    0177U);
                }
                if (nd_write_exact(fd, &w, 1U) != 0)
                        return -1;
        }
        return 0;
}

/*
 * Write a validated definition or undefined-symbol header, value and packed
 * name.
 */
int
nd_write_symbol(int fd, unsigned int kind, unsigned int sec,
    kword_t value, const char *name)
{
        kword_t h[2];
        unsigned int len;

        len = nd_strlen(name);
        if (len == 0U || len > ND_NAME_MAX || sec > ND_SEC_BSS ||
            (kind != ND_SYM_DEF && kind != ND_SYM_UNDEF))
                return -1;
        h[0] = nd_halves(((kword_t)kind << 15) |
            ((kword_t)sec << 12) | len, 0UL);
        h[1] = value;
        if (nd_write_exact(fd, h, 2U) != 0)
                return -1;
        return nd_write_name(fd, name);
}

/* Validate a DOBJ3 record without retaining any per-object version or
 * relocation array. Site ordering and overlap are checked by the parser. */
static int
nd_word36_valid(const struct nd_obj *obj, const kword_t *r)
{
        unsigned int sec;
        unsigned int target;
        kword_t index;
        kword_t limit;
        sec = (unsigned int)((nd_lh(r[0]) >> 15) & 07UL);
        if ((sec != ND_SEC_TEXT && sec != ND_SEC_DATA) ||
            nd_rh(r[0]) >= (sec == ND_SEC_TEXT ?
                           obj->text_words : obj->data_words) ||
            (nd_lh(r[0]) & 0777UL) != 0UL || nd_lh(r[1]) != 0UL)
                return 0;
        if (((nd_lh(r[0]) >> 12) & 07UL) != ND_RELOC_WORD36)
                return 1;
        target = (unsigned int)((nd_lh(r[0]) >> 9) & 07UL);
        index = nd_rh(r[1]);
        if (target == ND_SEC_ABS)
                return index != 0UL && index <= obj->symbol_count;
        if (target == ND_SEC_TEXT) limit = obj->text_words;
        else if (target == ND_SEC_DATA) limit = obj->data_words;
        else if (target == ND_SEC_BSS) limit = obj->bss_words;
        else return 0;
        return index <= limit;
}

/* Basic formats precede extended formats. The low bit enables weak symbols. */
#define ND_FMT_EXTENDED 2
#define ND_FMT_WEAK 1

/*
 * Read DOBJ1/DOBJ3 header and symbol framing, compute section offsets and
 * validate relocation kinds and sites; DOBJ3 also checks ordering and
 * overlap.
 */
int
nd_obj_parse(int fd, kword_t base, struct nd_obj *obj)
{
        kword_t h[5];
        /* Names are consumed during framing, then weak references
         * are resolved during relocation validation. */
        union {
                kword_t packed[(ND_NAME_MAX + 3U) / 4U];
                struct nd_symbol sym;
        } scratch;
        kword_t off;
        kword_t info;
        int i;
        unsigned int len;
        int format;
        /* Counts and offsets are 18 bits. Even the combined section
         * and offset sort key fits in a signed word. */
        long prev;
        unsigned int sec;
        unsigned int used;

        if (nd_read_at(fd, base, h, 5U) != 0)
                return -1;
        if (h[0] == nd_magic("DOBJ1 "))
                format = 0;
        else if (h[0] == nd_magic("DOBJ3 "))
                format = ND_FMT_EXTENDED;
        else if (h[0] == nd_magic("DOBJ1W"))
                format = ND_FMT_WEAK;
        else if (h[0] == nd_magic("DOBJ3W"))
                format = ND_FMT_EXTENDED | ND_FMT_WEAK;
        else
                return -1;
        obj->base = base;
        obj->unordered = 0U;
        obj->text_words = nd_lh(h[1]);
        obj->data_words = nd_rh(h[1]);
        obj->bss_words = nd_lh(h[2]);
        obj->symbol_count = nd_rh(h[2]);
        obj->reloc_count = nd_lh(h[3]);
        obj->entry_symbol = nd_rh(h[4]);
        if (obj->entry_symbol > obj->symbol_count)
                return -1;
        obj->text_off = base + 5UL;
        obj->data_off = obj->text_off + obj->text_words;
        obj->symbol_off = obj->data_off + obj->data_words;
        off = obj->symbol_off;
        if (nd_seek(fd, off) != 0)
                return -1;
        for (i = 0; i < (int)obj->symbol_count; ++i) {
                if (nd_read_exact(fd, h, 2U) != 0)
                        return -1;
                info = h[0] >> 18;
                sec = (unsigned int)((info >> 12) & 07UL);
                used = (unsigned int)((info >> 15) & 07UL);
                if (used < ND_SYM_DEF ||
                    used > ((format & ND_FMT_WEAK) ? ND_SYM_WEAK_UNDEF : ND_SYM_UNDEF) ||
                    sec > ND_SEC_BSS || (!ND_SYMBOL_DEFINED(used) &&
                    (sec != ND_SEC_ABS || h[1] != 0UL))) return -1;
                len = (unsigned int)(info & 077UL);
                if (len > ND_NAME_MAX)
                        return -1;
                /* Consume the entire payload to detect truncation. */
                len = nd_name_words(len);
                if (len && nd_read_exact(fd, scratch.packed, len) != 0)
                        return -1;
                off += 2UL + (kword_t)len;
        }
        obj->reloc_off = off;
        obj->object_words = obj->reloc_off - obj->base + obj->reloc_count * 3UL;
        /* Validate even records the caller will never inspect (DARC
         * copies entire members). Reuse the existing header buffer. */
        if (obj->reloc_count != 0UL) {
                prev = 0;
                /* A relocation uses h[0..2]. Keep the last text and
                 * data offsets in the two remaining header words. */
                h[3] = h[4] = 0UL;
                used = 0U;
                for (i = 0; i < (int)obj->reloc_count; ++i) {
                        long site;
                        unsigned int mask;

                        if (nd_read_exact(fd, h, 3U) != 0)
                                return -1;
                        if (format >= ND_FMT_EXTENDED && !nd_word36_valid(obj, h))
                                return -1;
                        info = h[0] >> 18;
                        len = (unsigned int)((info >> 12) & 07UL);
                        if (len < ND_RELOC_LOCAL_RH18 ||
                            (len > ND_RELOC_SYMBOL_LH18 &&
                             !(format >= ND_FMT_EXTENDED && len == ND_RELOC_WORD36)))
                                return -1;
                        sec = (unsigned int)((info >> 15) & 07UL);
                        site = (long)(h[0] & ND_HALF_MASK);
                        if (format < ND_FMT_EXTENDED) {
                                if (sec == ND_SEC_TEXT) {
                                        if (site >= (long)obj->text_words)
                                                return -1;
                                        if (site < (long)h[3])
                                                obj->unordered |= 1U << ND_SEC_TEXT;
                                        h[3] = site;
                                } else if (sec == ND_SEC_DATA) {
                                        if (site >= (long)obj->data_words)
                                                return -1;
                                        if (site < (long)h[4])
                                                obj->unordered |= 1U << ND_SEC_DATA;
                                        h[4] = site;
                                } else {
                                        return -1;
                                }
                        } else {
                                /* DOBJ3 requires global ordering, so no
                                 * per-section disorder flag is needed. */
                                site |= (long)sec << 18;
                                if (site < prev)
                                        return -1;
                                if (site != prev)
                                        used = 0U;
                                mask = len == ND_RELOC_WORD36 ||
                                    ((info >> 9) & 07UL) == ND_SEC_WEAK_PTR ? 3U :
                                    len <= ND_RELOC_SYMBOL_RH18 ? 1U : 2U;
                                if (used & mask)
                                        return -1;
                                used |= mask;
                                prev = site;
                        }
                        if (((info >> 9) & 07UL) == ND_SEC_WEAK_PTR) {
                                kword_t index = h[1] & ND_HALF_MASK;
                                if (!(format & ND_FMT_WEAK) || len != ND_RELOC_SYMBOL_RH18 ||
                                    index == 0UL || index > obj->symbol_count ||
                                    nd_obj_symbol(fd, obj, (unsigned int)index - 1U, &scratch.sym) != 0 ||
                                    (scratch.sym.kind != ND_SYM_WEAK_DEF && scratch.sym.kind != ND_SYM_WEAK_UNDEF) ||
                                    nd_seek(fd, obj->reloc_off + (kword_t)(i + 1U) * 3UL) != 0)
                                        return -1;
                        }
                }
        }
        return 0;
}

/*
 * Retrieve a zero-based symbol record by scanning variable-length symbol
 * entries from the symbol table.
 */
int
nd_obj_symbol(int fd, const struct nd_obj *obj, unsigned int index,
    struct nd_symbol *sym)
{
        kword_t off;
        kword_t h[2];
        kword_t info;
        unsigned int len;

        if (index >= (unsigned int)obj->symbol_count)
                return -1;
        off = obj->symbol_off;
        for (;;) {
                if (nd_read_at(fd, off, h, 2U) != 0)
                        return -1;
                info = nd_lh(h[0]);
                len = (unsigned int)(info & 077UL);
                if (len > ND_NAME_MAX)
                        return -1;
                if (index == 0U)
                        break;
                --index;
                off += 2UL + (kword_t)nd_name_words(len);
        }
        sym->kind = (unsigned int)((info >> 15) & 07UL);
        sym->sec = (unsigned int)((info >> 12) & 07UL);
        sym->value = h[1];
        /* nd_read_at leaves the descriptor at the first name word. */
        return nd_read_name(fd, len, sym->name);
}

/*
 * Stream symbol records sequentially to a callback; stop on read or
 * callback failure.
 */
int
nd_obj_each_symbol(int fd, const struct nd_obj *obj,
    int (*fn)(unsigned int, const struct nd_symbol *, void *), void *arg)
{
        kword_t h[2];
        struct nd_symbol sym;
        unsigned int i;
        unsigned int len;

        /*
         * This is the streaming iterator used by the native archive/link
         * tools.  Keep the file positioned at the next symbol instead of
         * seeking twice for every entry; target filesystems make repeated
         * absolute seeks substantially more expensive than sequential I/O.
         */
        if (nd_seek(fd, obj->symbol_off) != 0)
                return -1;
        for (i = 0U; i < (unsigned int)obj->symbol_count; ++i) {
                if (nd_read_exact(fd, h, 2U) != 0)
                        return -1;
                len = (unsigned int)(nd_lh(h[0]) & 077UL);
                if (len > ND_NAME_MAX)
                        return -1;
                sym.kind = (unsigned int)((nd_lh(h[0]) >> 15) & 07UL);
                sym.sec = (unsigned int)((nd_lh(h[0]) >> 12) & 07UL);
                sym.value = h[1];
                if (nd_read_name(fd, len, sym.name) != 0)
                        return -1;
                if (fn(i, &sym, arg) != 0)
                        return -1;
        }
        return 0;
}

/*
 * Decode a zero-based three-word relocation record, with additional WORD36
 * format and DOBJ3 checks.
 */
int
nd_obj_reloc(int fd, const struct nd_obj *obj, unsigned int index,
    struct nd_reloc *rel)
{
        kword_t r[3];
        if (index >= (unsigned int)obj->reloc_count ||
            nd_read_at(fd, obj->reloc_off + (kword_t)index * 3UL,
            r, 3U) != 0)
                return -1;
        rel->loc_sec = (unsigned int)((nd_lh(r[0]) >> 15) & 07UL);
        rel->type = (unsigned int)((nd_lh(r[0]) >> 12) & 07UL);
        if (rel->type == ND_RELOC_WORD36) {
                kword_t magic;
                if (!nd_word36_valid(obj, r) ||
                    nd_read_at(fd, obj->base, &magic, 1U) != 0 ||
                    (magic != nd_magic("DOBJ3 ") && magic != nd_magic("DOBJ3W")))
                        return -1;
        } else if (rel->type < ND_RELOC_LOCAL_RH18 ||
                   rel->type > ND_RELOC_SYMBOL_LH18)
                return -1;
        rel->target_sec = (unsigned int)((nd_lh(r[0]) >> 9) & 07UL);
        rel->offset = nd_rh(r[0]);
        rel->symbol = nd_rh(r[1]);
        rel->addend = r[2];
        return 0;
}

/*
 * Decode a zero-extended 18-bit value or sign-extended negative 18-bit
 * addend; reject other encodings.
 */
int
nd_addend18(kword_t w, int *value)
{
        kword_t lh;
        kword_t rh;
        lh = nd_lh(w);
        rh = nd_rh(w);
        if (lh == 0UL) {
                *value = (int)rh;
                return 0;
        }
        if (lh == ND_HALF_MASK && (rh & 0400000UL) != 0UL) {
                *value = (int)rh - 01000000;
                return 0;
        }
        return -1;
}

/*
 * Read and check the DARC1 magic and extract member and symbol-index
 * counts.
 */
int
nd_arc_header(int fd, kword_t *members, kword_t *index_count)
{
        kword_t h[2];
        if (nd_read_at(fd, 0UL, h, 2U) != 0 || h[0] != nd_magic("DARC1 "))
                return -1;
        *members = nd_lh(h[1]);
        *index_count = nd_rh(h[1]);
        return 0;
}

/* Stream member framing without retaining an archive-sized table.
 * A selected index offset must be a real member header. Reading the
 * last word of each payload also detects truncated unselected members. */
static int
nd_arc_scan(int fd, kword_t selected)
{
        kword_t members, count, off, h, word;
        unsigned int i, len;
        int found;

        if (nd_arc_header(fd, &members, &count) != 0 || nd_seek(fd, 2UL) != 0)
                return -1;
        off = 2UL;
        for (i = 0U; i < (unsigned int)count; ++i) {
                if (nd_read_at(fd, off, &h, 1U) != 0)
                        return -1;
                len = (unsigned int)nd_rh(h);
                if (len == 0U || len > ND_NAME_MAX)
                        return -1;
                /* Names are not needed for framing; do not retain
                 * a second name buffer under nd_arc_find. */
                off += 1UL + nd_name_words(len);
        }
        if (members == 0UL && count != 0UL)
                return -1;
        found = selected == 0UL;
        for (i = 0U; i < (unsigned int)members; ++i) {
                if (nd_read_at(fd, off, &h, 1U) != 0 ||
                    nd_lh(h) != 0UL || h < 5UL)
                        return -1;
                if (off == selected) found = 1;
                off += 1UL + h;
                if (nd_read_at(fd, off - 1UL, &word, 1U) != 0)
                        return -1;
        }
        if (!found || nd_seek(fd, off) != 0 ||
            dsys_read_words(fd, &word, 1U) != 0)
                return -1;
        return 0;
}

/* Validate DARC1 archive framing with no selected member required. */
int
nd_arc_validate(int fd)
{
        return nd_arc_scan(fd, 0UL);
}

/*
 * Search the archive symbol index for an exact name and validate its member
 * offset; return 1 for found, 0 for absent or -1 on error.
 */
int
nd_arc_find(int fd, const char *name, kword_t *member_off)
{
        kword_t members;
        kword_t count;
        kword_t h;
        char current[ND_NAME_MAX + 1U];
        unsigned int i;
        unsigned int len;

        if (nd_arc_header(fd, &members, &count) != 0 || nd_seek(fd, 2UL) != 0)
                return -1;
        (void)members;
        for (i = 0U; i < (unsigned int)count; ++i) {
                if (nd_read_exact(fd, &h, 1U) != 0)
                        return -1;
                len = (unsigned int)nd_rh(h);
                if (len > ND_NAME_MAX || nd_read_name(fd, len, current) != 0)
                        return -1;
                if (nd_streq(current, name)) {
                        *member_off = nd_lh(h);
                        if (*member_off == 0UL || nd_arc_scan(fd, *member_off) != 0)
                                return -1;
                        return 1;
                }
        }
        return 0;
}

/* Copy a native word range using bounded chunks and exact word I/O. */
int
nd_copy_words(int infd, kword_t inoff, int outfd, kword_t words)
{
        kword_t buf[ND_IO_WORDS];
        unsigned int n;

        if (nd_seek(infd, inoff) != 0)
                return -1;
        while (words != 0UL) {
                n = words > ND_IO_WORDS ? ND_IO_WORDS : (unsigned int)words;
                if (nd_read_exact(infd, buf, n) != 0 ||
                    nd_write_exact(outfd, buf, n) != 0)
                        return -1;
                words -= (kword_t)n;
        }
        return 0;
}

/* Write a C name through u_putc, returning failure on output error. */
int
nd_put_name(int fd, const char *name)
{
        unsigned int i;
        for (i = 0U; name[i] != 0; ++i)
                if (u_putc(fd, name[i]) != 0)
                        return -1;
        return 0;
}

/* Delegate unsigned decimal output to u_put_uint. */
int
nd_put_uint(int fd, kword_t value)
{
        return u_put_uint(fd, value);
}

/* Delegate fixed-width octal output to u_put_octal. */
int
nd_put_octal(int fd, kword_t value, unsigned int digits)
{
        return u_put_octal(fd, value, digits);
}
