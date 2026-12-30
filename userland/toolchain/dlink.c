/*
 * Native multipass streaming linker for DOBJ1/DOBJ3 and DARC1, producing
 * DXR images, optional symbol maps and fixed-base symbol objects.
 */

#include "dobj.h"

/* Logical limits; storage is allocated on demand. */
#define NL_MAX_DEFS         512U
#define NL_MAX_ARCHIVES      16U

#define NL_MAX_IMAGE_WORDS 0300000UL
#define NL_MAX_RELMAP_WORDS ((NL_MAX_IMAGE_WORDS + 35UL) / 36UL)

#define NL_DEF_WEAK 010U /* Store binding in spare section bits. */
#define NL_DEF_SEC 07U
#define NL_HALF_MASK        0777777UL
#define NL_DXR_BSS_MASK     0077777UL
#define NL_DXR_F_PURE       0200000UL
#define NL_DXR_F_RT_REQUIRED 0400000UL

struct nl_object {
        kword_t path[U_PATH_WORDS];
        struct nd_obj obj;
        kword_t text_base;
        kword_t data_base;
        kword_t bss_base;
};

struct nl_archive {
        kword_t path[U_PATH_WORDS];
};

struct nl_def {
        unsigned int name_off;
        unsigned int object;
        unsigned int sec;
        kword_t value;
};

struct nl_veneer {
        const char *name;
        unsigned int opcode;
        unsigned int index;
};

static struct nl_object *nl_objects;
static struct nl_archive *nl_archives;
static struct nl_def *nl_defs;
static char *nl_def_names;
static unsigned int nl_object_cap, nl_archive_cap;
static unsigned int nl_def_cap, nl_def_name_cap;
/* Local symbols are transient. Pack the kind in three low bits of the
 * name offset, and grow the reusable workspace only for larger objects.
 * Native libc allocation sizes are in C character units. */
extern void *realloc(void *, unsigned int);
static kword_t *nl_local;
static char *nl_local_names;
static kword_t *nl_refs;
static unsigned int nl_local_cap;
static unsigned int nl_local_name_cap;
static unsigned int nl_ref_cap;
static unsigned int nl_ref_words;
static kword_t nl_relmap[NL_MAX_RELMAP_WORDS];
static unsigned int nl_object_count;
static unsigned int nl_archive_count;
static unsigned int nl_def_count;
static unsigned int nl_def_name_used;
static unsigned int nl_local_count;
static unsigned int nl_local_name_used;
static kword_t nl_image_base;
static kword_t nl_text_words;
static kword_t nl_data_words;
static kword_t nl_bss_words;
static int nl_relax;

static const struct nl_veneer nl_veneers[] = {
        { "dsys_exit",        0040U, 1U },
        { "dsys_open",        0041U, 1U },
        { "dsys_close",       0042U, 1U },
        { "dsys_chdir",       0045U, 1U },
        { "dsys_getcwd",      0046U, 1U },
        { "dsys_stat",        0047U, 1U },
        { "dsys_dirread",     0050U, 1U },
        { "dsys_unlink",      0052U, 1U },
        { "dsys_rename",      0053U, 1U },
        { "dsys_truncate",    0054U, 1U },
        { "dsys_read_words",  0055U, 1U },
        { "dsys_write_words", 0056U, 1U },
        { "dsys_procinfo",    0057U, 1U },
        { "dsys_meminfo",     0060U, 1U },
        { "dsys_readchar",    0061U, 1U },
        { "dsys_writechar",   0062U, 1U },
        { "dsys_halt",        0063U, 0U },
        { "dsys_chmod",       0064U, 1U },
        { "dsys_dtfs_mount",  0066U, 1U },
        { "dsys_unmount",     0067U, 1U },
        { "dsys_flock",       0070U, 1U },
        { "dsys_dup",         0071U, 1U },
        { "dsys_symlink",     0072U, 1U },
        { "dsys_nice",        0073U, 1U },
        { "dsys_run",         0074U, 1U },
        { "dsys_wait",        0075U, 1U },
        { "dsys_getpid",      0076U, 0U },
        { "dsys_procctl",     0077U, 1U }
};

/*
 * Copy a counted SIXBIT path into bounded native path storage, clearing
 * unused words.
 */
static int
s6_copy(kword_t *dst, const kword_t *src)
{
        unsigned int chars;
        unsigned int words;
        unsigned int i;
        chars = (unsigned int)(src[0] & 0777777UL);
        words = 1U + (chars + 5U) / 6U;
        if (words > U_PATH_WORDS)
                return -1;
        for (i = 0U; i < U_PATH_WORDS; ++i)
                dst[i] = i < words ? src[i] : 0UL;
        return 0;
}

/* Compare counted SIXBIT paths by count and packed words. */
static int
s6_same(const kword_t *a, const kword_t *b)
{
        unsigned int chars;
        unsigned int words;
        unsigned int i;
        if (a[0] != b[0])
                return 0;
        chars = (unsigned int)(a[0] & 0777777UL);
        words = 1U + (chars + 5U) / 6U;
        for (i = 0U; i < words; ++i)
                if (a[i] != b[i])
                        return 0;
        return 1;
}

/*
 * Parse a one-to-six-character counted numeric argument in the supplied
 * radix, bounded to 18 bits.
 */
static int
parse_number(const kword_t *arg, kword_t *vp, unsigned int radix)
{
        unsigned int n;
        unsigned int i;
        unsigned int wi;
        unsigned int sh;
        unsigned int ch;
        kword_t v;
        n = (unsigned int)(arg[0] & 0777777UL);
        if (n == 0U || n > 6U)
                return -1;
        v = 0UL;
        for (i = 0U; i < n; ++i) {
                wi = 1U + i / 6U;
                sh = 30U - (i % 6U) * 6U;
                ch = (unsigned int)(((arg[wi] >> sh) & 077UL) + 040U);
                if (ch < '0' || ch >= '0' + radix)
                        return -1;
                v = v * radix + (kword_t)(ch - '0');
        }
        if (v > NL_HALF_MASK)
                return -1;
        *vp = v;
        return 0;
}

/*
 * Print a DLINK diagnostic to descriptor 2 with an optional counted path
 * and CRLF.
 */
static int
diag_path(const char *msg, const kword_t *path)
{
        return u_puts(2, "DLINK: ") != 0 || u_puts(2, msg) != 0 ||
            (path != 0 && (u_puts(2, ": ") != 0 || u_put_s6(2, path) != 0)) ||
            u_crlf(2) != 0 ? -1 : 0;
}

/* Return a global definition name from the shared name arena. */
static const char *
def_name(unsigned int i)
{
        return &nl_def_names[nl_defs[i].name_off];
}

/*
 * Return the current object's symbol name from its packed local name-offset
 * entry.
 */
static const char *
local_name(unsigned int i)
{
        return &nl_local_names[nl_local[i] >> 3];
}

/*
 * Look up an exact case-sensitive global symbol definition and return its
 * index or -1.
 */
static int
find_def(const char *name)
{
        unsigned int i;
        for (i = 0U; i < nl_def_count; ++i)
                if (nd_streq(def_name(i), name))
                        return (int)i;
        return -1;
}

/* Find an eligible named monitor-UUO veneer in the static relaxation table. */
static const struct nl_veneer *
find_veneer(const char *name)
{
        unsigned int i;
        for (i = 0U; i < sizeof(nl_veneers) / sizeof(nl_veneers[0]); ++i)
                if (nd_streq(nl_veneers[i].name, name))
                        return &nl_veneers[i];
        return 0;
}

/* Grow persistent arrays by 50 percent, retaining indexes across moves.
 * Check character-count arithmetic before calling the native allocator. */
static void *
reserve_array(void *old, unsigned int *cap, unsigned int need,
    unsigned int size)
{
        unsigned int next;
        unsigned int limit;
        void *p;
        if (need <= *cap)
                return old;
        limit = (~0U) / size;
        if (need > limit)
                return 0;
        next = *cap + *cap / 2U + 1U;
        if (next < *cap || next > limit || next < need)
                next = need;
        p = realloc(old, next * size);
        if (p != 0)
                *cap = next;
        return p;
}

/*
 * Append a NUL-terminated name to a bounded arena and return its starting
 * offset.
 */
static int
store_name(char *arena, unsigned int cap, unsigned int *used,
    const char *name, unsigned int *offp)
{
        unsigned int len;
        unsigned int i;
        len = nd_strlen(name) + 1U;
        if (*used > cap || len > cap - *used)
                return -1;
        *offp = *used;
        for (i = 0U; i < len; ++i)
                arena[*used + i] = name[i];
        *used += len;
        return 0;
}

struct add_def_ctx { unsigned int object; };

/*
 * Collect a defined global symbol, rejecting duplicates and
 * capacity/overflow errors.
 */
static int
add_def_symbol(unsigned int index, const struct nd_symbol *sym, void *arg)
{
        struct add_def_ctx *ctx;
        struct nl_def *d;
        void *p;
        unsigned int len;
        (void)index;
        int di;
        if (!ND_SYMBOL_DEFINED(sym->kind))
                return 0;
        ctx = (struct add_def_ctx *)arg;
        di = find_def(sym->name);
        if (di >= 0) {
                d = &nl_defs[di];
                if (sym->kind == ND_SYM_WEAK_DEF)
                        return 0;
                if (!(d->sec & NL_DEF_WEAK))
                        return -1;
                d->object = ctx->object;
                d->sec = sym->sec;
                d->value = sym->value;
                return 0;
        }
        len = nd_strlen(sym->name) + 1U;
        if (nl_def_count >= NL_MAX_DEFS || len > (~0U) - nl_def_name_used)
                return -1;
        p = reserve_array(nl_defs, &nl_def_cap, nl_def_count + 1U,
            sizeof(*nl_defs));
        if (p == 0) return -1;
        nl_defs = p;
        p = reserve_array(nl_def_names, &nl_def_name_cap,
            nl_def_name_used + len, sizeof(*nl_def_names));
        if (p == 0) return -1;
        nl_def_names = p;
        ctx = (struct add_def_ctx *)arg;
        d = &nl_defs[nl_def_count];
        if (store_name(nl_def_names, nl_def_name_cap, &nl_def_name_used,
            sym->name, &d->name_off) != 0)
                return -1;
        d->object = ctx->object;
        d->sec = sym->sec | (sym->kind == ND_SYM_WEAK_DEF ? NL_DEF_WEAK : 0U);
        d->value = sym->value;
        nl_def_count++;
        return 0;
}

/*
 * Stream one object's definitions into the global symbol table and close
 * its input descriptor.
 */
static int
add_defs(unsigned int oi)
{
        struct add_def_ctx ctx;
        int fd;
        int rc;
        fd = dsys_open(nl_objects[oi].path, SYS_O_RDONLY);
        if (fd < 0)
                return -1;
        ctx.object = oi;
        rc = nd_obj_each_symbol(fd, &nl_objects[oi].obj, add_def_symbol, &ctx);
        if (dsys_close(fd) != 0)
                rc = -1;
        return rc;
}

/*
 * Check whether an object at the given path and archive offset has already
 * been registered.
 */
static int
object_loaded(const kword_t *path, kword_t base)
{
        unsigned int i;
        for (i = 0U; i < nl_object_count; ++i)
                if (nl_objects[i].obj.base == base &&
                    s6_same(nl_objects[i].path, path))
                        return 1;
        return 0;
}

/*
 * Register and parse an object or archive member, validate member length
 * when applicable, and collect its definitions.
 */
static int
add_object(const kword_t *path, kword_t base)
{
        int fd;
        unsigned int oi;
        void *p;
        if (object_loaded(path, base))
                return 0;
        if (nl_object_count == ~0U) return -1;
        p = reserve_array(nl_objects, &nl_object_cap, nl_object_count + 1U,
            sizeof(*nl_objects));
        if (p == 0) return -1;
        nl_objects = p;
        oi = nl_object_count;
        if (s6_copy(nl_objects[oi].path, path) != 0)
                return -1;
        fd = dsys_open(nl_objects[oi].path, SYS_O_RDONLY);
        if (fd < 0 || nd_obj_parse(fd, base, &nl_objects[oi].obj) != 0) {
                if (fd >= 0) (void)dsys_close(fd);
                return -1;
        }
        if (base != 0UL) {
                kword_t length;
                if (nd_read_at(fd, base - 1UL, &length, 1U) != 0 ||
                    length != nl_objects[oi].obj.object_words) {
                        (void)dsys_close(fd);
                        return -1;
                }
        }
        if (dsys_close(fd) != 0)
                return -1;
        nl_object_count++;
        if (add_defs(oi) != 0)
                return -1;
        return 1;
}

/* Register a bounded archive input after validating its DARC1 framing. */
static int
add_archive(const kword_t *path)
{
        int fd;
        void *p;
        if (nl_archive_count >= NL_MAX_ARCHIVES) return -1;
        p = reserve_array(nl_archives, &nl_archive_cap, nl_archive_count + 1U,
            sizeof(*nl_archives));
        if (p == 0) return -1;
        nl_archives = p;
        if (s6_copy(nl_archives[nl_archive_count].path, path) != 0)
                return -1;
        fd = dsys_open(nl_archives[nl_archive_count].path, SYS_O_RDONLY);
        if (fd < 0 || nd_arc_validate(fd) != 0) {
                if (fd >= 0) (void)dsys_close(fd);
                return -1;
        }
        if (dsys_close(fd) != 0)
                return -1;
        nl_archive_count++;
        return 0;
}

/* Keep the old allocation on failure. Counts come from validated DOBJ
 * headers; the name bound includes one terminator per symbol and all
 * four character slots of each on-disk name word. */
static int
load_local_symbol(unsigned int i, const struct nd_symbol *sym, void *arg)
{
        unsigned int off;
        (void)arg;
        if (store_name(nl_local_names, nl_local_name_cap,
            &nl_local_name_used, sym->name, &off) != 0)
                return -1;
        nl_local[i] = ((kword_t)off << 3) | (sym->kind & 07U);
        nl_local_count++;
        return 0;
}

/*
 * Size and populate reusable local-symbol, name and reference-bitmap
 * storage for one object.
 */
static int
load_local(unsigned int oi)
{
        const struct nd_obj *o;
        unsigned int count;
        unsigned int names;
        void *p;
        int fd;
        int rc;

        o = &nl_objects[oi].obj;
        count = (unsigned int)o->symbol_count;
        names = (unsigned int)((o->reloc_off - o->symbol_off -
            2UL * count) * 4UL + count);
        nl_local_count = 0U;
        nl_local_name_used = 0U;
        nl_ref_words = (count + 35U) / 36U;
        if (count > nl_local_cap) {
                p = realloc(nl_local, count * sizeof(*nl_local));
                if (p == 0) return -1;
                nl_local = p;
                nl_local_cap = count;
        }
        if (names > nl_local_name_cap) {
                p = realloc(nl_local_names, names);
                if (p == 0) return -1;
                nl_local_names = p;
                nl_local_name_cap = names;
        }
        if (nl_ref_words > nl_ref_cap) {
                p = realloc(nl_refs, 2U * nl_ref_words * sizeof(*nl_refs));
                if (p == 0) return -1;
                nl_refs = p;
                nl_ref_cap = nl_ref_words;
        }
        fd = dsys_open(nl_objects[oi].path, SYS_O_RDONLY);
        if (fd < 0)
                return -1;
        rc = nd_obj_each_symbol(fd, o, load_local_symbol, 0);
        if (dsys_close(fd) != 0)
                rc = -1;
        return rc;
}

/*
 * Search archives for an unresolved name and load a matching member,
 * checking that it newly defines that name.
 */
static int
try_extract(const char *name)
{
        unsigned int ai;
        int fd;
        int found;
        kword_t off;
        for (ai = 0U; ai < nl_archive_count; ++ai) {
                fd = dsys_open(nl_archives[ai].path, SYS_O_RDONLY);
                if (fd < 0)
                        return -1;
                found = nd_arc_find(fd, name, &off);
                if (dsys_close(fd) != 0)
                        return -1;
                if (found < 0)
                        return -1;
                if (found > 0) {
                        if (object_loaded(nl_archives[ai].path, off + 1UL))
                                return -1;
                        /* The requested name was unresolved before
                         * extraction. It must now be defined by this
                         * member. add_object does not alter local names. */
                        if (add_object(nl_archives[ai].path, off + 1UL) != 1 ||
                            find_def(name) < 0)
                                return -1;
                        return 1;
                }
        }
    return 0;
}

/* Match the host's direct-call predicate for both archive resolution
 * and relocation. DATA words and defined symbols are not call sites. */
static int
direct_veneer_call(unsigned int sec, unsigned int type, unsigned int si,
    kword_t addend, kword_t word)
{
        kword_t lh;
        if (sec != ND_SEC_TEXT || type != ND_RELOC_SYMBOL_RH18 ||
            (nl_local[si] & 07UL) != ND_SYM_UNDEF || addend != 0UL)
                return 0;
        lh = nd_lh(word);
        return ((lh >> 9) & 0777UL) == 0260UL &&
            ((lh >> 5) & 017UL) == 017UL &&
            ((lh >> 4) & 1UL) == 0UL && (lh & 017UL) == 0UL &&
            nd_rh(word) == 0UL;
}

/* A whole-instruction rewrite owns both halves. Check adjacent TEXT
 * records in ordered sections, scanning all records only for unordered
 * DOBJ1 input. No image-sized ownership table is needed. The caller
 * restores a sequential file position if required. */
static int
other_text_reloc(int fd, const struct nd_obj *o, unsigned int ri,
    kword_t offset)
{
        enum { BACKWARD, FORWARD, FULL };
        int scan, i;
        kword_t row;

        /* DOBJ relocation counts are 18-bit. A signed index also
         * represents the position before the first record. */
        scan = (o->unordered & (1U << ND_SEC_TEXT)) ? FULL : BACKWARD;
        i = scan == FULL ? 0 : (int)ri - 1;
        for (;;) {
                while (i >= 0 && i < (int)o->reloc_count) {
                        if (i != (int)ri) {
                                if (nd_read_at(fd, o->reloc_off +
                                    (kword_t)i * 3UL, &row, 1U) != 0)
                                        return -1;
                                if ((row >> 33) == ND_SEC_TEXT) {
                                        if ((row & NL_HALF_MASK) == offset)
                                                return 1;
                                        if (scan != FULL)
                                                break;
                                }
                        }
                        i += scan == BACKWARD ? -1 : 1;
                }
                if (scan != BACKWARD)
                        return 0;
                scan = FORWARD;
                i = (int)ri + 1;
        }
}

/* Reconstruct a bounded 36-bit use bitmap from the object's on-disk DOBJ1
 * relocations.  An undefined symbol that has no relocation must not force
 * archive extraction or a link failure.  Scan each relocation only once;
 * the reusable bitmaps scale with the current symbol count, and the
 * file-backed native linker needs no per-symbol disk scans.
 */
static int
load_references(unsigned int oi)
{
        const struct nd_obj *o;
        kword_t row[3];
        unsigned int ri;
        unsigned int i;
        unsigned int type;
        unsigned int si;
        int fd;
        int rc;

        for (i = 0U; i < 2U * nl_ref_words; ++i)
                nl_refs[i] = 0UL;
        o = &nl_objects[oi].obj;
        if (o->reloc_count == 0UL)
                return 0;
        fd = dsys_open(nl_objects[oi].path, SYS_O_RDONLY);
        if (fd < 0)
                return -1;
        rc = nd_seek(fd, o->reloc_off);
        for (ri = 0U; rc == 0 && ri < (unsigned int)o->reloc_count; ++ri) {
                if (nd_read_exact(fd, row, 3U) != 0) {
                        rc = -1;
                        break;
                }
                type = (unsigned int)((nd_lh(row[0]) >> 12) & 07UL);
                if (type != ND_RELOC_SYMBOL_RH18 &&
                    type != ND_RELOC_SYMBOL_LH18 &&
                    !(type == ND_RELOC_WORD36 &&
                      ((nd_lh(row[0]) >> 9) & 07UL) == ND_SEC_ABS))
                        continue;
                if (nd_rh(row[1]) == 0UL ||
                    nd_rh(row[1]) > (kword_t)nl_local_count) {
                        rc = -1;
                        break;
                }
                si = (unsigned int)nd_rh(row[1]) - 1U;
                nl_refs[si / 36U] |= 1UL << (si % 36U);
                /* The second bitmap marks any use requiring a real
                 * definition. Inspect TEXT only for possible veneers;
                 * resume the sequential relocation scan afterwards. */
                if (nl_relax && find_veneer(local_name(si)) != 0) {
                        kword_t word;
                        unsigned int sec;
                        sec = (unsigned int)((nd_lh(row[0]) >> 15) & 07UL);
                        if (sec == ND_SEC_TEXT &&
                            type == ND_RELOC_SYMBOL_RH18 && row[2] == 0UL &&
                            (nl_local[si] & 07UL) == ND_SYM_UNDEF) {
                                int conflict;
                                if (nd_read_at(fd, o->text_off + nd_rh(row[0]),
                                    &word, 1U) != 0) {
                                        rc = -1;
                                        break;
                                }
                                conflict = direct_veneer_call(sec, type, si,
                                    row[2], word) ?
                                    other_text_reloc(fd, o, ri, nd_rh(row[0])) : 1;
                                if (conflict < 0 || nd_seek(fd, o->reloc_off +
                                    (kword_t)(ri + 1U) * 3UL) != 0) {
                                        rc = -1;
                                        break;
                                }
                                if (!conflict) continue;
                        }
                        nl_refs[nl_ref_words + si / 36U] |= 1UL << (si % 36U);
                }
        }
        if (dsys_close(fd) != 0)
                rc = -1;
        return rc;
}

/*
 * Iteratively extract needed archive members and reject unresolved
 * referenced symbols not eligible for relaxation.
 */
static int
resolve_archives(void)
{
        int changed;
        unsigned int oi;
        unsigned int si;
        int rc;
        do {
                changed = 0;
                for (oi = 0U; oi < nl_object_count && !changed; ++oi) {
                        if (load_local(oi) != 0 ||
                            load_references(oi) != 0)
                                return -1;
                        for (si = 0U; si < nl_local_count; ++si) {
                                const char *name;
                                if ((nl_local[si] & 07UL) != ND_SYM_UNDEF)
                                        continue;
                                if ((nl_refs[si / 36U] &
                                    (1UL << (si % 36U))) == 0UL)
                                        continue;
                                name = local_name(si);
                                if (find_def(name) >= 0 ||
                                    (nl_relax && find_veneer(name) != 0 &&
                                     (nl_refs[nl_ref_words + si / 36U] & (1UL << (si % 36U))) == 0UL))
                                        continue;
                                rc = try_extract(name);
                                if (rc < 0)
                                        return -1;
                                if (rc > 0) {
                                        changed = 1;
                                        break;
                                }
                        }
                }
        } while (changed);
        for (oi = 0U; oi < nl_object_count; ++oi) {
                if (load_local(oi) != 0 ||
                    load_references(oi) != 0)
                        return -1;
                for (si = 0U; si < nl_local_count; ++si)
                        if ((nl_local[si] & 07UL) == ND_SYM_UNDEF &&
                            (nl_refs[si / 36U] &
                             (1UL << (si % 36U))) != 0UL &&
                            find_def(local_name(si)) < 0 &&
                            !(nl_relax && find_veneer(local_name(si)) != 0 &&
                              (nl_refs[nl_ref_words + si / 36U] & (1UL << (si % 36U))) == 0UL)) {
                                (void)u_puts(2, "DLINK: UNDEFINED SYMBOL: ");
                                (void)nd_put_name(2, local_name(si));
                                (void)u_crlf(2);
                                return -1;
                        }
        }
        return 0;
}

/*
 * Assign contiguous TEXT, DATA and BSS offsets across inputs and enforce
 * native image and address-space limits.
 */
static int
layout(void)
{
        unsigned int i;
        kword_t t;
        kword_t d;
        kword_t b;
        t = d = b = 0UL;
        for (i = 0U; i < nl_object_count; ++i) {
                nl_objects[i].text_base = t;
                t += nl_objects[i].obj.text_words;
        }
        for (i = 0U; i < nl_object_count; ++i) {
                nl_objects[i].data_base = t + d;
                d += nl_objects[i].obj.data_words;
        }
        for (i = 0U; i < nl_object_count; ++i) {
                nl_objects[i].bss_base = t + d + b;
                b += nl_objects[i].obj.bss_words;
        }
        if (t + d == 0UL || t + d > NL_MAX_IMAGE_WORDS ||
            b > NL_DXR_BSS_MASK ||
            nl_image_base + t + d + b > NL_HALF_MASK + 1UL)
                return -1;
        nl_text_words = t;
        nl_data_words = d;
        nl_bss_words = b;
        return 0;
}

/* Return the linked base address of an object's specified section. */
static kword_t
section_base(unsigned int oi, unsigned int sec)
{
        kword_t off;
        if (sec == ND_SEC_TEXT) off = nl_objects[oi].text_base;
        else if (sec == ND_SEC_DATA) off = nl_objects[oi].data_base;
        else if (sec == ND_SEC_BSS) off = nl_objects[oi].bss_base;
        else off = 0UL;
        return nl_image_base + off;
}

/*
 * Resolve an 18-bit absolute or section-relative definition and indicate
 * whether it is image-relative.
 */
static int
def_address(unsigned int di, kword_t *addr, int *relative)
{
        struct nl_def *d;
        kword_t off;
        d = &nl_defs[di];
        if (nd_lh(d->value) != 0UL)
                return -1;
        off = nd_rh(d->value);
        if ((d->sec & NL_DEF_SEC) == ND_SEC_ABS) {
                *addr = off;
                *relative = 0;
                return 0;
        }
        if ((d->sec & NL_DEF_SEC) < ND_SEC_TEXT || (d->sec & NL_DEF_SEC) > ND_SEC_BSS)
                return -1;
        *addr = section_base(d->object, d->sec & NL_DEF_SEC) + off;
        *relative = 1;
        return *addr <= NL_HALF_MASK ? 0 : -1;
}

/*
 * Set the DXR load-time RH relocation bit for an image word, using
 * high-bit-first bitmap order.
 */
static void
set_relbit(kword_t off)
{
        unsigned int wi;
        unsigned int bit;
        wi = (unsigned int)(off / 36UL);
        bit = (unsigned int)(off % 36UL);
        nl_relmap[wi] |= 1UL << (35U - bit);
}

/*
 * Identify selected opcodes that can write their effective-address operand
 * for direct TEXT-write screening.
 */
static int
opcode_writes_ea(unsigned int op)
{
        if (op == 0136U || op == 0202U || op == 0203U ||
            op == 0206U || op == 0207U || op == 0212U ||
            op == 0213U || op == 0216U || op == 0217U ||
            op == 0222U || op == 0223U || op == 0226U ||
            op == 0227U || op == 0232U || op == 0233U ||
            op == 0236U || op == 0237U || op == 0250U ||
            op == 0262U || op == 0264U || op == 0266U ||
            op == 0272U || op == 0273U || op == 0276U || op == 0277U)
                return 1;
        if (op >= 0350U && op <= 0357U) return 1;
        if (op >= 0370U && op <= 0377U) return 1;
        if (op >= 0400U && op <= 0477U && (op & 3U) >= 2U) return 1;
        if (op >= 0500U && op <= 0577U && (op & 3U) >= 2U) return 1;
        return 0;
}

/*
 * Detect a direct nonindexed, nonindirect write into linked TEXT, including
 * marked relative addresses; not a proof of purity.
 */
static int
definite_text_write(kword_t w, kword_t off)
{
        kword_t lh;
        kword_t ea;
        unsigned int op;
        lh = nd_lh(w);
        op = (unsigned int)((lh >> 9) & 0777UL);
        if (((lh >> 4) & 1UL) != 0UL || (lh & 017UL) != 0UL ||
            !opcode_writes_ea(op))
                return 0;
        ea = nd_rh(w);
        /* A marked RH is image-relative even below 020. Reuse the
         * existing output bitmap rather than retaining another table. */
        if (nl_image_base == 0UL &&
            (nl_relmap[(unsigned int)(off / 36UL)] &
             (1UL << (35U - (unsigned int)(off % 36UL)))) != 0UL)
                return ea < nl_text_words;
        /* v1614: AC0..AC17 are registers, never writable user TEXT.
         * Keep the same absolute TEXT-base test as the host DLINK;
         * subtraction also avoids wrapping an 18-bit base+size sum. */
        return ea >= 020UL && ea >= nl_image_base &&
            ea - nl_image_base < nl_text_words;
}

/*
 * Apply local/symbol RH18, LH18 or WORD36 relocation with range checks, DXR
 * representability checks and optional UUO-call relaxation.
 */
static int
apply_reloc(unsigned int oi, const struct nd_reloc *r, kword_t global_off,
    kword_t *word, int fd, unsigned int ri)
{
        int add;
        kword_t target;
        int relative;
        const char *name;
        const struct nl_veneer *v;
        int di;

        if (r->type == ND_RELOC_WORD36) {
                if (r->target_sec == ND_SEC_ABS) {
                        if (r->symbol == 0UL || r->symbol > nl_local_count)
                                return -1;
                        di = find_def(local_name((unsigned int)r->symbol - 1U));
                        if (di < 0) {
                                if ((nl_local[(unsigned int)r->symbol - 1U] & 07UL) != ND_SYM_WEAK_UNDEF)
                                        return -1;
                                target = 0UL;
                                relative = 0;
                        }
                        /* WORD36 may consume an entire absolute word.
                         * Leave address validation to the address paths. */
                        else if ((nl_defs[di].sec & NL_DEF_SEC) == ND_SEC_ABS) {
                                target = nl_defs[di].value;
                                relative = 0;
                        } else if (def_address((unsigned int)di,
                            &target, &relative) != 0)
                                return -1;
                } else {
                        target = section_base(oi, r->target_sec) + r->symbol;
                        relative = 1;
                        if (target > NL_HALF_MASK)
                                return -1;
                }
                /* Native unsigned word addition is modulo 2^36. */
                if (relative && nl_image_base == 0UL)
                        return -1;
                *word = r->addend + target;
                return 0;
        }
        if (nd_addend18(r->addend, &add) != 0)
                return -1;
        if (r->type == ND_RELOC_LOCAL_RH18 ||
            r->type == ND_RELOC_LOCAL_LH18) {
                if (r->target_sec < ND_SEC_TEXT || r->target_sec > ND_SEC_BSS)
                        return -1;
                target = section_base(oi, r->target_sec);
                relative = nl_image_base == 0UL;
        } else if (r->type == ND_RELOC_SYMBOL_RH18 ||
            r->type == ND_RELOC_SYMBOL_LH18) {
                if (r->symbol == 0UL || r->symbol > nl_local_count)
                        return -1;
                name = local_name((unsigned int)r->symbol - 1U);
                v = nl_relax ? find_veneer(name) : 0;
                if (v != 0 && direct_veneer_call(r->loc_sec, r->type,
                    (unsigned int)r->symbol - 1U, r->addend, *word)) {
                        int conflict;
                        conflict = other_text_reloc(fd, &nl_objects[oi].obj,
                            ri, r->offset);
                        if (conflict < 0) return -1;
                        if (!conflict) {
                                *word = nd_halves(((kword_t)v->opcode << 9) |
                                    (kword_t)v->index, 0UL);
                                return 0;
                        }
                }
                di = find_def(name);
                if (di < 0) {
                        if ((nl_local[(unsigned int)r->symbol - 1U] & 07UL) != ND_SYM_WEAK_UNDEF)
                                return -1;
                        if (r->target_sec == ND_SEC_WEAK_PTR) {
                                *word = 0UL;
                                return 0;
                        }
                        target = 0UL;
                        relative = 0;
                } else if (def_address((unsigned int)di, &target, &relative) != 0)
                        return -1;
                if (nl_image_base != 0UL && relative)
                        relative = 0;
        } else {
                return -1;
        }
        /* Match host DLINK: only representable negative RH18 effective
         * address displacements may wrap. nd_halves masks the result. */
        if (((int)target + add < 0 &&
            !((r->type == ND_RELOC_LOCAL_RH18 ||
               r->type == ND_RELOC_SYMBOL_RH18) && add < 0 &&
              (int)target + add >= -(int)NL_HALF_MASK)) ||
            (int)target + add > (int)NL_HALF_MASK)
                return -1;
        if (r->type == ND_RELOC_LOCAL_LH18 ||
            r->type == ND_RELOC_SYMBOL_LH18) {
                /* DXR has no load-time left-half relocation bit. */
                if (relative)
                        return -1;
                *word = nd_halves((kword_t)((int)target + add), nd_rh(*word));
        } else {
                *word = nd_halves(nd_lh(*word), (kword_t)((int)target + add));
                if (relative)
                        set_relbit(global_off);
        }
        return 0;
}

/* DOBJ1 preserves input order, including interleaved TEXT/DATA records.
 * Return the next record for this section, skipping other sections. */
static int
next_section_reloc(int fd, const struct nd_obj *o, unsigned int sec,
    unsigned int *ri, struct nd_reloc *rel)
{
        while (*ri < (unsigned int)o->reloc_count) {
                if (nd_obj_reloc(fd, o, (*ri)++, rel) != 0)
                        return -1;
                if (rel->loc_sec == sec)
                        return 1;
        }
        return 0;
}

/*
 * Read one input section in bounded windows, apply relevant relocations,
 * screen TEXT writes and stream linked words to output.
 */
static int
stream_section(unsigned int oi, unsigned int sec, int outfd,
    int *text_write)
{
        struct nd_obj *o;
        struct nd_reloc rel;
        kword_t buf[ND_IO_WORDS];
        kword_t words;
        kword_t section_off;
        kword_t global_base;
        kword_t pos;
        unsigned int ri;
        unsigned int n;
        unsigned int j;
        int have;
        int unordered;
        int fd;
        int rfd;

        o = &nl_objects[oi].obj;
        words = sec == ND_SEC_TEXT ? o->text_words : o->data_words;
        section_off = sec == ND_SEC_TEXT ? o->text_off : o->data_off;
        global_base = sec == ND_SEC_TEXT ? nl_objects[oi].text_base :
            nl_objects[oi].data_base;
        if (words == 0UL)
                return 0;
        if (load_local(oi) != 0)
                return -1;
        fd = dsys_open(nl_objects[oi].path, SYS_O_RDONLY);
        rfd = dsys_open(nl_objects[oi].path, SYS_O_RDONLY);
        if (fd < 0 || rfd < 0) {
                if (fd >= 0) (void)dsys_close(fd);
                if (rfd >= 0) (void)dsys_close(rfd);
                return -1;
        }
        if (nd_seek(fd, section_off) != 0)
                goto bad;
        unordered = (o->unordered & (1U << sec)) != 0U;
        ri = 0U;
        have = 0;
        if (!unordered) {
                have = next_section_reloc(rfd, o, sec, &ri, &rel);
                if (have < 0) goto bad;
        }
        pos = 0UL;
        while (pos < words) {
                n = words - pos > ND_IO_WORDS ? ND_IO_WORDS :
                    (unsigned int)(words - pos);
                if (nd_read_exact(fd, buf, n) != 0)
                        goto bad;
                if (unordered) {
                        /* Arbitrarily ordered DOBJ1 records: apply this
                         * window in original order without a RAM-sized
                         * relocation table. Normal objects need one scan. */
                        ri = 0U;
                        while ((have = next_section_reloc(rfd, o, sec,
                            &ri, &rel)) > 0) {
                                if (rel.offset >= pos && rel.offset - pos < n &&
                                    apply_reloc(oi, &rel, global_base + rel.offset,
                                    &buf[(unsigned int)(rel.offset - pos)], rfd, ri - 1U) != 0)
                                        goto bad;
                        }
                        if (have < 0) goto bad;
                } else {
                        while (have && rel.offset - pos < n && rel.offset >= pos) {
                                if (apply_reloc(oi, &rel, global_base + rel.offset,
                                    &buf[(unsigned int)(rel.offset - pos)], rfd, ri - 1U) != 0)
                                        goto bad;
                                have = next_section_reloc(rfd, o, sec, &ri, &rel);
                                if (have < 0) goto bad;
                        }
                        if (have && rel.offset < pos)
                                goto bad;
                }
                if (sec == ND_SEC_TEXT)
                        for (j = 0U; j < n; ++j)
                                if (definite_text_write(buf[j], global_base + pos + j))
                                        *text_write = 1;
                if (nd_write_exact(outfd, buf, n) != 0)
                        goto bad;
                pos += (kword_t)n;
        }
        if (have)
                goto bad;
        if (dsys_close(fd) != 0 || dsys_close(rfd) != 0)
                return -1;
        return 0;
bad:
        (void)dsys_close(fd);
        (void)dsys_close(rfd);
        return -1;
}

/*
 * Resolve the first declared entry symbol to an in-image offset; default to
 * zero when none is declared.
 */
static int
entry_offset(kword_t *entryp)
{
        unsigned int oi;
        struct nd_symbol sym;
        int fd;
        int di;
        int relative;
        kword_t addr;
        for (oi = 0U; oi < nl_object_count; ++oi) {
                if (nl_objects[oi].obj.entry_symbol == 0UL)
                        continue;
                fd = dsys_open(nl_objects[oi].path, SYS_O_RDONLY);
                if (fd < 0)
                        return -1;
                if (nd_obj_symbol(fd, &nl_objects[oi].obj,
                    (unsigned int)nl_objects[oi].obj.entry_symbol - 1U,
                    &sym) != 0 || dsys_close(fd) != 0)
                        return -1;
                di = find_def(sym.name);
                if (di < 0 || def_address((unsigned int)di, &addr,
                    &relative) != 0)
                        return -1;
                if (addr < nl_image_base ||
                    addr - nl_image_base >= nl_text_words + nl_data_words)
                        return -1;
                *entryp = addr - nl_image_base;
                return 0;
        }
        *entryp = 0UL;
        return 0;
}

/*
 * Write DXR header, linked TEXT/DATA and RH relocation bitmap; handle PURE
 * screening and failed-output cleanup.
 */
static int
write_dxr(const kword_t *path, int pure_request, int rt_required,
    unsigned int stack_words)
{
        kword_t h[3];
        kword_t entry;
        kword_t iw;
        kword_t rw;
        kword_t flags;
        unsigned int i;
        int fd;
        int text_write;

        iw = nl_text_words + nl_data_words;
        rw = (iw + 35UL) / 36UL;
        if (rw > NL_MAX_RELMAP_WORDS || entry_offset(&entry) != 0)
                return -1;
        for (i = 0U; i < NL_MAX_RELMAP_WORDS; ++i)
                nl_relmap[i] = 0UL;
        fd = dsys_open((kword_t *)path,
            SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC);
        if (fd < 0)
                return -1;
        flags = rt_required ? NL_DXR_F_RT_REQUIRED : 0UL;
        h[0] = nd_magic("DXR   ");
        h[0] = nd_halves(nd_lh(h[0]), entry);
        h[1] = nd_halves(iw, (nl_bss_words & NL_DXR_BSS_MASK) | flags);
        h[2] = nd_halves(nl_text_words,
            stack_words);
        if (nd_write_exact(fd, h, 3U) != 0)
                goto bad;
        text_write = 0;
        for (i = 0U; i < nl_object_count; ++i)
                if (stream_section(i, ND_SEC_TEXT, fd, &text_write) != 0)
                        goto bad;
        for (i = 0U; i < nl_object_count; ++i)
                if (stream_section(i, ND_SEC_DATA, fd, &text_write) != 0)
                        goto bad;
        if (nd_write_exact(fd, nl_relmap, (unsigned int)rw) != 0)
                goto bad;
        if (pure_request) {
                if (text_write) {
                        (void)diag_path("--PURE CONTRADICTED BY TEXT WRITE", 0);
                        goto bad;
                }
                flags |= NL_DXR_F_PURE;
                h[1] = nd_halves(iw,
                    (nl_bss_words & NL_DXR_BSS_MASK) | flags);
                if (nd_write_at(fd, 1UL, &h[1], 1U) != 0)
                        goto bad;
        }
        if (dsys_close(fd) != 0)
                return -1;
        return 0;
bad:
        (void)dsys_close(fd);
        (void)dsys_unlink((kword_t *)path);
        return -1;
}

/*
 * Emit defined-symbol addresses as native S6REC text with six- or
 * twelve-digit octal values.
 */
static int
write_map(const kword_t *path)
{
        unsigned int i;
        kword_t addr;
        int relative;
        int fd;
        int rc;
        fd = dsys_open((kword_t *)path,
            SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC);
        if (fd < 0 || u_text_sink_attach(fd) != 0) {
                if (fd >= 0) (void)dsys_close(fd);
                return -1;
        }
        rc = 0;
        for (i = 0U; i < nl_def_count; ++i) {
                if ((nl_defs[i].sec & NL_DEF_SEC) == ND_SEC_ABS)
                        addr = nl_defs[i].value;
                else if (def_address(i, &addr, &relative) != 0) {
                        rc = -1;
                        break;
                }
                if (nd_put_name(fd, def_name(i)) != 0 || u_putc(fd, ' ') != 0 ||
                    nd_put_octal(fd, addr, nd_lh(addr) ? 12U : 6U) != 0 ||
                    u_crlf(fd) != 0) {
                        rc = -1;
                        break;
                }
        }
        if (u_text_sink_detach() != 0 || dsys_close(fd) != 0)
                rc = -1;
        if (rc != 0)
                (void)dsys_unlink((kword_t *)path);
        return rc;
}

/* An absolute symbol object is an ordinary zero-section DOBJ1.
 * Unlike a SIXBIT text map, it preserves the full case-sensitive names.
 * Linking it as an input object needs no new import format or parser.
 * Only a fixed-base link may publish absolute section addresses. */
static int
write_symbol_object(const kword_t *path)
{
        kword_t h[5];
        kword_t addr;
        unsigned int i;
        int relative;
        int fd;
        int rc;

        fd = dsys_open((kword_t *)path,
            SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC);
        if (fd < 0)
                return -1;
        h[0] = nd_magic("DOBJ1 ");
        h[1] = 0UL;
        h[2] = nd_halves(0UL, nl_def_count);
        h[3] = 0UL;
        h[4] = 0UL;
        rc = nd_write_exact(fd, h, 5U);
        for (i = 0U; rc == 0 && i < nl_def_count; ++i) {
                if ((nl_defs[i].sec & NL_DEF_SEC) == ND_SEC_ABS)
                        addr = nl_defs[i].value;
                else if (def_address(i, &addr, &relative) != 0) {
                        rc = -1;
                        break;
                }
                rc = nd_write_symbol(fd, ND_SYM_DEF, ND_SEC_ABS,
                    addr, def_name(i));
        }
        if (dsys_close(fd) != 0)
                rc = -1;
        if (rc != 0)
                (void)dsys_unlink((kword_t *)path);
        return rc;
}

/* Print native DLINK command-line usage and return failure status. */
static int
usage(void)
{
        (void)u_puts(2, "USAGE: DLINK -O OUT.DXR [-M MAP] [-E SYMBOLS.DOBJ] [-B OCTAL] [-S WORDS] [--PURE] [--RT-REQUIRED] [--DAIMOS-UUO-RELAX] INPUT.DOBJ|LIBRARY.DARC ...");
        (void)u_crlf(2);
        return 1;
}

/*
 * Parse native linker options, register inputs, resolve archives, lay out
 * sections, write outputs and check the DXR header.
 */
int
main(int argc, kword_t **argv)
{
        kword_t *out;
        kword_t *map;
        kword_t *symbols;
        kword_t magic;
        kword_t h;
        unsigned int first;
        unsigned int i;
        int pure_request;
        int rt_required;
        unsigned int stack_words = 1024U;
        int fd;
        int rc;

        out = 0;
        map = 0;
        symbols = 0;
        nl_image_base = 0UL;
        nl_relax = 0;
        pure_request = 0;
        rt_required = 0;
        first = 1U;
        while (first < (unsigned int)argc) {
                if (u_s6_eq(argv[first], "-O") && first + 1U < (unsigned int)argc) {
                        out = argv[first + 1U]; first += 2U;
                } else if (u_s6_eq(argv[first], "-M") && first + 1U < (unsigned int)argc) {
                        map = argv[first + 1U]; first += 2U;
                } else if (u_s6_eq(argv[first], "-E") && first + 1U < (unsigned int)argc) {
                        symbols = argv[first + 1U]; first += 2U;
                } else if (u_s6_eq(argv[first], "-B") && first + 1U < (unsigned int)argc) {
                        if (parse_number(argv[first + 1U], &nl_image_base, 8U) != 0)
                                return usage();
                        first += 2U;
                } else if (u_s6_eq(argv[first], "-S") && first + 1U < (unsigned int)argc) {
                        kword_t n;
                        if (parse_number(argv[first + 1U], &n, 10U) ||
                            n == 0UL || n > 1024UL) return usage();
                        stack_words = (unsigned int)n;
                        first += 2U;
                } else if (u_s6_eq(argv[first], "--PURE")) {
                        pure_request = 1; first++;
                } else if (u_s6_eq(argv[first], "--RT-REQUIRED")) {
                        rt_required = 1; first++;
                } else if (u_s6_eq(argv[first], "--DAIMOS-UUO-RELAX")) {
                        nl_relax = 1; first++;
                } else {
                        break;
                }
        }
        if (out == 0 || first >= (unsigned int)argc)
                return usage();
        if (symbols != 0) {
                if (nl_image_base == 0UL || s6_same(out, symbols) ||
                    (map != 0 && s6_same(map, symbols)))
                        return usage();
                for (i = first; i < (unsigned int)argc; ++i)
                        if (s6_same(argv[i], symbols))
                                return usage();
        }
        for (i = first; i < (unsigned int)argc; ++i) {
                fd = dsys_open(argv[i], SYS_O_RDONLY);
                if (fd < 0 || nd_read_at(fd, 0UL, &magic, 1U) != 0) {
                        if (fd >= 0) (void)dsys_close(fd);
                        (void)diag_path("CANNOT READ INPUT", argv[i]);
                        return 1;
                }
                if (dsys_close(fd) != 0)
                        return 1;
                if (magic == nd_magic("DOBJ1 ") ||
                    magic == nd_magic("DOBJ3 ") ||
                    magic == nd_magic("DOBJ1W") || magic == nd_magic("DOBJ3W")) {
                        rc = add_object(argv[i], 0UL);
                } else if (magic == nd_magic("DARC1 ")) {
                        rc = add_archive(argv[i]);
                } else {
                        rc = -1;
                }
                if (rc < 0) {
                        (void)diag_path("INVALID OR EXCESS INPUT", argv[i]);
                        return 1;
                }
        }
        if (resolve_archives() != 0) {
                (void)diag_path("ARCHIVE RESOLUTION FAILED", 0);
                return 1;
        }
        if (layout() != 0) {
                (void)diag_path("LAYOUT FAILED", 0);
                return 1;
        }
        if (write_dxr(out, pure_request, rt_required, stack_words) != 0) {
                (void)diag_path("DXR WRITE FAILED", out);
                return 1;
        }
        if (map != 0 && write_map(map) != 0) {
                (void)dsys_unlink(out);
                (void)diag_path("MAP WRITE FAILED", map);
                return 1;
        }
        if (symbols != 0 && write_symbol_object(symbols) != 0) {
                (void)dsys_unlink(out);
                if (map != 0)
                        (void)dsys_unlink(map);
                (void)diag_path("SYMBOL OBJECT WRITE FAILED", symbols);
                return 1;
        }
        /* Read back the header once so truncation/write failures cannot be
         * mistaken for a successful native link. */
        fd = dsys_open(out, SYS_O_RDONLY);
        if (fd < 0 || nd_read_at(fd, 0UL, &h, 1U) != 0 ||
            nd_lh(h) != nd_lh(nd_magic("DXR   "))) {
                if (fd >= 0) (void)dsys_close(fd);
                return 1;
        }
        return dsys_close(fd) == 0 ? 0 : 1;
}
