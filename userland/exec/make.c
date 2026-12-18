/** @file make.c
 * @brief Native serial MAKE implementation with compact index-based dependency graphs, bounded expansion and DSH recipe execution.
 */
#include <string.h>
#include "u.h"
#include "text.h"
/* Native libc exports character-counted realloc; KCC's host-only stdlib.h
 * is deliberately not part of the native DAIMOS userland include path. */
extern void *realloc(void *, unsigned int);
extern void free(void *);

/*
 * Native MAKE deliberately implements the compact, traditional part of BSD
 * make.  DAIMOS is a 36-bit machine with bounded resident processes, so the
 * dependency graph and all text live in fixed arenas rather than a heap.
 * Recipes are interpreted by DSH -C; duplicating shell syntax here would cost
 * memory and create a second, subtly different command language.
 */

#define MAKE_LINE_MAX       256U
#define MAKE_NAME_MAX       103U
/* Expanded direct recipes may exceed a physical/logical source line. */
#define MAKE_RECIPE_MAX     320U
#define MAKE_MAX_LHS          8U
#define MAKE_MAX_GOALS       16U
#define MAKE_ARENA_INITIAL   8192U
#define MAKE_RUN_WORDS       400U
#define MAKE_MAX_DEPTH        32U
#define MAKE_MAX_INCLUDE_DEPTH 8U
#define MAKE_NONE        0777777U

#define MAKE_RULE_PHONY       0001U
#define MAKE_RULE_SUFFIX      0002U
#define MAKE_RULE_CHANGED     0004U
#define MAKE_RULE_SILENT      0010U
#define MAKE_RULE_IGNORE      0020U
#define MAKE_RULE_PRECIOUS    0040U

#define MAKE_STATE_IDLE       0U
#define MAKE_STATE_ACTIVE     1U
#define MAKE_STATE_DONE       2U
#define MAKE_STATE_FAILED     3U

#define MAKE_VAR_COMMAND      0001U
#define MAKE_VAR_ENV          0002U

struct make_rule {
        unsigned int name;
        unsigned int dep_head;
        unsigned int dep_tail;
        unsigned int recipe_head;
        unsigned int recipe_tail;
        /* Low six bits: flags. Bits 6-7: traversal state. */
        unsigned int flags_state;
};

#define MAKE_STATE_SHIFT 6U
#define MAKE_STATE_MASK (3U << MAKE_STATE_SHIFT)
#define MAKE_GET_STATE(r) (((r)->flags_state & MAKE_STATE_MASK) >> MAKE_STATE_SHIFT)
#define MAKE_SET_STATE(r, s) ((r)->flags_state = ((r)->flags_state & ~MAKE_STATE_MASK) | ((s) << MAKE_STATE_SHIFT))

/* Both arena offsets and link indices fit in 18 bits.  Pack the
 * successor in the high half of the same 36-bit PDP-6 word. */
struct make_link {
        unsigned int pair;
};

#define MAKE_LINK_TEXT(link) ((link).pair & MAKE_NONE)
#define MAKE_LINK_NEXT(link) ((link).pair >> 18)
#define MAKE_LINK_INIT(link, txt) ((link).pair = ((MAKE_NONE << 18) | (txt)))
#define MAKE_LINK_SET_NEXT(link, next_id) \
        ((link).pair = ((link).pair & MAKE_NONE) | ((next_id) << 18))

struct make_var {
        unsigned int name;
        unsigned int value;
        unsigned int flags;
};

struct make_auto {
        const char *target;
        const char *first;
        const char *newer;
        const char *all;
        const char *stem;
};

struct make_result {
        kword_t mtime;
        unsigned int exists;
        unsigned int valid;
        unsigned int changed;
};

struct make_implicit {
        int rule;
        char source[MAKE_NAME_MAX + 1U];
        char stem[MAKE_NAME_MAX + 1U];
};

/* Allocate graph tables on demand instead of reserving thousands of words
 * in every MAKE process.  All links are indices, so realloc cannot invalidate
 * dependency references.  Growth happens during parsing, before traversal. */
static struct make_rule *make_rules;
/* One word per rule: sorted index, independent of stable rule IDs. */
static unsigned int *make_rule_order;
static unsigned int make_rule_order_capacity;
/* Compact list of applicable suffix rules; built after parsing, in source
 * order so traditional first-match resolution remains unchanged. */
static unsigned int *make_suffix_order;
static unsigned int make_suffix_count;
static int make_suffix_configured;
static struct make_link *make_deps;
/* Open-addressed dependency name index.  Slot values are arena offsets
 * plus one, so zero denotes an empty slot.  Rehashing moves only indices. */
static unsigned int *make_dep_names;
static unsigned int make_dep_names_slots;
static unsigned int make_dep_names_count;

static struct make_link *make_recipes;
static struct make_var *make_vars;
static unsigned int make_rule_capacity;
static unsigned int make_dep_capacity;
static unsigned int make_recipe_capacity;
static unsigned int make_var_capacity;
/* One 36-bit word records newer status for 36 dependency links.  The
 * indices are stable after parsing and do not extend each link record. */
static kword_t *make_dep_newer;
/* Optional order-only flags: one bit per edge, allocated only when used.
 * Both halfwords of make_link are already occupied by 18-bit indices. */
static kword_t *make_dep_order;
static unsigned int make_dep_order_capacity;

/** @brief Test the optional order-only bitmap for the specified dependency edge. */
static int
make_order_only(unsigned int di)
{
        unsigned int wi = di / 36U;
        return wi < make_dep_order_capacity &&
            (make_dep_order[wi] & ((kword_t)1UL << (di % 36U))) != 0UL;
}



/* Smaller arena increments reduce peak RAM; the parser owns offsets,
 * not raw pointers, and DAIMOS realloc grows in place when possible. */
static int
make_grow(void **array, unsigned int *capacity, unsigned int need,
    unsigned int item_size, unsigned int initial)
{
        unsigned int count;
        void *p;

        if (need <= *capacity) return 0;
        count = *capacity ? *capacity : initial;
        while (count < need) {
                unsigned int extra = count / 4U;
                if (extra == 0U || count > MAKE_NONE - extra)
                        return -1;
                count += extra;
        }
        if (count > MAKE_NONE / item_size) return -1;
        p = realloc(*array, count * item_size);
        if (p == 0) return -1;
        *array = p;
        *capacity = count;
        return 0;
}
/* Graph records use three-halves growth to limit unused table space.
 * The string arena uses five-quarters growth to limit peak allocation. */
static int
make_grow_graph(void **array, unsigned int *capacity, unsigned int need,
    unsigned int item_size, unsigned int initial)
{
        unsigned int count;
        void *p;

        if (need <= *capacity) return 0;
        count = *capacity ? *capacity : initial;
        while (count < need) {
                unsigned int extra = count / 2U;
                if (extra == 0U || count > MAKE_NONE - extra)
                        return -1;
                count += extra;
        }
        if (count > MAKE_NONE / item_size) return -1;
        p = realloc(*array, count * item_size);
        if (p == 0) return -1;
        *array = p;
        *capacity = count;
        return 0;
}
/* Parser strings are kept in a compact growable arena.  Implicit-rule
 * scratch is allocated only for recursion depths actually visited.  A
 * fixed 33-slot array of scratch records would reserve about 1700
 * process words, even for a shallow or empty dependency graph.
 * The per-depth records remain stable while deeper calls run. */
static char *make_arena;
static struct make_implicit *make_implicit_frames[MAKE_MAX_DEPTH + 1U];
static unsigned int make_arena_capacity;
static unsigned int make_rule_count;
static unsigned int make_dep_count;
static unsigned int make_recipe_count;
static unsigned int make_var_count;
static unsigned int make_arena_used;
static unsigned int make_default_rule = MAKE_NONE;
static unsigned int make_current[MAKE_MAX_LHS];
static unsigned int make_current_count;
static kword_t **make_envp;
/* One SIXBIT record, reused by either RUN V2 recipe path. */
static kword_t make_flags_record[U_ARG_WORDS];
static int make_flags_ready;

static int make_dry_run;
static int make_silent;
static int make_keep_going;
static int make_always;
static int make_question;
static int make_ignore;
static int make_no_implicit;
static int make_touch;
static int make_any_var_newer;
static int make_any_var_all;

static char make_line[MAKE_LINE_MAX + 1U];
static char make_work[MAKE_LINE_MAX + 1U];
static char make_expand_buf[MAKE_RECIPE_MAX + 1U];
/* Only materialize $^ when requested by a recipe or variable. */
static char make_all_buf[MAKE_LINE_MAX + 1U];
static char make_newer_small[MAKE_LINE_MAX + 1U];
static char *make_newer_buf = make_newer_small;
static unsigned int make_newer_capacity = sizeof(make_newer_small);
static kword_t make_path[U_PATH_WORDS];
static kword_t make_run[MAKE_RUN_WORDS];

static int make_expand(const char *src, char *dst, unsigned int cap,
    const struct make_auto *automatic, unsigned int depth);

/** @brief Return a native character-string length, treating a null pointer as empty. */
static unsigned int
make_strlen(const char *s)
{
        return s != 0 ? (unsigned int)strlen(s) : 0U;
}

/** @brief Test nonnull character strings for exact equality. */
static int
make_streq(const char *a, const char *b)
{
        return a != 0 && b != 0 && strcmp(a, b) == 0;
}

/** @brief Append a NUL-terminated string at the current used offset without exceeding destination capacity. */
static int
make_append(char *dst, unsigned int cap, unsigned int *used, const char *src)
{
        unsigned int i;

        if (dst == 0 || used == 0 || src == 0 || *used >= cap)
                return -1;
        for (i = 0U; src[i] != 0; ++i) {
                if (*used + 1U >= cap)
                        return -1;
                dst[(*used)++] = src[i];
        }
        dst[*used] = 0;
        return 0;
}

/** @brief Grow the relocatable text arena as needed and return a stable offset, or MAKE_NONE on exhaustion. */
static unsigned int
make_store(const char *s)
{
        unsigned int n;
        unsigned int off;
        unsigned int i;

        n = make_strlen(s) + 1U;
        if (make_arena_used >= MAKE_NONE || n > MAKE_NONE - make_arena_used ||
            make_grow((void **)&make_arena, &make_arena_capacity,
                make_arena_used + n, sizeof(*make_arena),
                MAKE_ARENA_INITIAL) != 0)
                return MAKE_NONE;
        off = make_arena_used;
        for (i = 0U; i < n; ++i)
                make_arena[make_arena_used++] = s[i];
        return off;
}

/** @brief Resolve a valid arena offset to its current address, rejecting the sentinel and out-of-range values. */
static char *
make_text(unsigned int off)
{
        return off == MAKE_NONE || off >= make_arena_used ? 0 :
            &make_arena[off];
}

/** @brief Hash a dependency name into the 18-bit index range. */
static unsigned int
make_dep_hash(const char *s)
{
        unsigned int hash = 0U;
        while (*s != 0)
                hash = (hash * 33U + (unsigned char)*s++) & MAKE_NONE;
        return hash;
}

/** @brief Deduplicate prerequisite names with an open-addressed index and store new names in the arena. */
static unsigned int
make_dep_intern(const char *name)
{
        unsigned int slot, off, i, size;
        unsigned int *table;
        const char *old;

        /* Probe before considering growth: repeated dependency names must
         * not trigger rehashing when the table is already half full. */
        if (make_dep_names_slots != 0U) {
                slot = make_dep_hash(name) & (make_dep_names_slots - 1U);
                while (make_dep_names[slot] != 0U) {
                        off = make_dep_names[slot] - 1U;
                        if (make_streq(make_text(off), name))
                                return off;
                        slot = (slot + 1U) & (make_dep_names_slots - 1U);
                }
        }
        if (make_dep_names_slots == 0U ||
            (make_dep_names_count + 1U) * 2U > make_dep_names_slots) {
                size = make_dep_names_slots ? make_dep_names_slots * 2U : 64U;
                if (size > MAKE_NONE / sizeof(*table))
                        return MAKE_NONE;
                table = realloc(0, size * sizeof(*table));
                if (table == 0)
                        return MAKE_NONE;
                for (i = 0U; i < size; ++i) table[i] = 0U;
                for (i = 0U; i < make_dep_names_slots; ++i) {
                        if (make_dep_names[i] == 0U) continue;
                        off = make_dep_names[i] - 1U;
                        old = make_text(off);
                        slot = make_dep_hash(old) & (size - 1U);
                        while (table[slot] != 0U)
                                slot = (slot + 1U) & (size - 1U);
                        table[slot] = off + 1U;
                }
                free(make_dep_names);
                make_dep_names = table;
                make_dep_names_slots = size;
        }
        slot = make_dep_hash(name) & (make_dep_names_slots - 1U);
        /* The first probe established that the name is absent.  After
         * growth, find its empty slot in the rehashed table. */
        while (make_dep_names[slot] != 0U)
                slot = (slot + 1U) & (make_dep_names_slots - 1U);
        off = make_store(name);
        if (off == MAKE_NONE) return MAKE_NONE;
        make_dep_names[slot] = off + 1U;
        ++make_dep_names_count;
        return off;
}

/** @brief Remove leading and trailing spaces from a mutable string. */
static char *
make_trim(char *s)
{
        char *e;

        while (*s == ' ')
                ++s;
        e = s + make_strlen(s);
        while (e != s && e[-1] == ' ')
                --e;
        *e = 0;
        return s;
}

/** @brief Split and consume the next space-delimited token in place. */
static char *
make_word(char **pp)
{
        char *p;
        char *s;

        p = *pp;
        while (*p == ' ')
                ++p;
        if (*p == 0) {
                *pp = p;
                return 0;
        }
        s = p;
        while (*p != 0 && *p != ' ')
                ++p;
        if (*p != 0)
                *p++ = 0;
        *pp = p;
        return s;
}

/** @brief Print a MAKE diagnostic with an optional associated name. */
static void
make_diag(const char *msg, const char *name)
{
        (void)u_puts(2, "MAKE: ");
        (void)u_puts(2, msg);
        if (name != 0) {
                (void)u_puts(2, ": ");
                (void)u_puts(2, name);
        }
        (void)u_crlf(2);
}

/** @brief Decode a counted SIXBIT argument to a bounded NUL-terminated buffer. */
static int
make_counted_text(const kword_t *s, char *dst, unsigned int cap)
{
        unsigned int n;
        unsigned int i;
        unsigned int wi;
        unsigned int sh;

        if (s == 0 || dst == 0 || cap == 0U)
                return -1;
        n = (unsigned int)(s[0] & 0777777UL);
        if (n + 1U > cap)
                return -1;
        for (i = 0U; i < n; ++i) {
                wi = 1U + i / 6U;
                sh = 30U - (i % 6U) * 6U;
                dst[i] = (char)(((s[wi] >> sh) & 077UL) + 040UL);
        }
        dst[n] = 0;
        return 0;
}

/** @brief Binary-search the sorted variables, encoding a missing name's insertion point as a negative result. */
static int
make_find_var(const char *name)
{
        unsigned int lo, hi, mid, i;
        const char *stored;
        int cmp;

        /* Keep variables ordered by name. Binary search needs no hash
         * table, spare slots, or additional per-variable memory. Negative
         * results encode the exact insertion point as -(index+1). */
        lo = 0U;
        hi = make_var_count;
        while (lo < hi) {
                mid = lo + (hi - lo) / 2U;
                stored = make_text(make_vars[mid].name);
                i = 0U;
                while (stored[i] != 0 && stored[i] == name[i]) ++i;
                cmp = (int)(unsigned char)stored[i] -
                    (int)(unsigned char)name[i];
                if (cmp < 0) lo = mid + 1U;
                else hi = mid;
        }
        if (lo < make_var_count &&
            make_streq(make_text(make_vars[lo].name), name))
                return (int)lo;
        return -((int)lo + 1);
}

/** @brief Detect the automatic newer-prerequisites marker in raw recipe or variable text. */
static int
make_has_newer(const char *p)
{
        unsigned int j;

        for (j = 0U; p[j] != 0; ++j)
                if (p[j] == '$' && p[j + 1U] == '?')
                        return 1;
        return 0;
}

/** @brief Detect the automatic all-prerequisites marker in raw recipe or variable text. */
static int
make_has_all(const char *p)
{
        unsigned int j;

        for (j = 0U; p[j] != 0; ++j)
                if (p[j] == '$' && p[j + 1U] == '^')
                        return 1;
        return 0;
}

/** @brief Insert or update a variable with command-line precedence and conditional, append or immediate assignment semantics. */
static int
make_set_var(const char *name, const char *value, int op, unsigned int flags)
{
        char joined[MAKE_LINE_MAX + 1U];
        unsigned int noff;
        unsigned int voff;
        unsigned int used;
        unsigned int place;
        int vi;

        vi = make_find_var(name);
        if (vi >= 0 && (make_vars[vi].flags & MAKE_VAR_COMMAND) != 0U &&
            (flags & MAKE_VAR_COMMAND) == 0U)
                return 0;
        if (op == '?' && vi >= 0)
                return 0;
        if (op == '+') {
                used = 0U;
                joined[0] = 0;
                if (vi >= 0 && make_text(make_vars[vi].value)[0] != 0 &&
                    (make_append(joined, sizeof(joined), &used,
                    make_text(make_vars[vi].value)) != 0 ||
                    make_append(joined, sizeof(joined), &used, " ") != 0))
                        return -1;
                if (make_append(joined, sizeof(joined), &used, value) != 0)
                        return -1;
                value = joined;
        } else if (op == ':') {
                if (make_expand(value, joined, sizeof(joined), 0, 0U) != 0)
                        return -1;
                value = joined;
        }
        if (make_has_newer(value))
                make_any_var_newer = 1;
        if (make_has_all(value))
                make_any_var_all = 1;
        voff = make_store(value);
        if (voff == MAKE_NONE)
                return -1;
        if (vi >= 0) {
                make_vars[vi].value = voff;
                make_vars[vi].flags = flags;
                return 0;
        }
        if (make_grow_graph((void **)&make_vars, &make_var_capacity,
            make_var_count + 1U, sizeof(*make_vars), 16U) != 0)
                return -1;
        noff = make_store(name);
        if (noff == MAKE_NONE)
                return -1;
        place = (unsigned int)(-vi - 1);
        for (used = make_var_count; used > place; --used)
                make_vars[used] = make_vars[used - 1U];
        make_vars[place].name = noff;
        make_vars[place].value = voff;
        make_vars[place].flags = flags;
        ++make_var_count;
        return 0;
}

/** @brief Expand a named variable into the output buffer, applying optional suffix substitutions in place. */
static int
make_expand_value(const char *name, char *dst, unsigned int cap,
    unsigned int *used, const struct make_auto *automatic, unsigned int depth)
{
        char base[64];
        const char *old_suffix;
        const char *new_suffix;
        unsigned int old_len, new_len, k, end, start, len, tail;
        int vi;
        unsigned int before;

        /* BSD/GNU suffix substitution: $(OBJECTS:.c=.dobj).  Parse the
         * modifier without allocating a second expanded string. */
        old_suffix = 0;
        new_suffix = 0;
        for (k = 0U; name[k] != 0; ++k)
                if (name[k] == ':') {
                        unsigned int j;
                        if (k >= sizeof(base)) return -1;
                        for (j = 0U; j < k; ++j) base[j] = name[j];
                        base[k] = 0;
                        old_suffix = name + k + 1U;
                        for (j = 0U; old_suffix[j] != 0; ++j)
                                if (old_suffix[j] == '=') {
                                        new_suffix = old_suffix + j + 1U;
                                        old_len = j;
                                        break;
                                }
                        if (new_suffix == 0 || old_len == 0U) return -1;
                        break;
                }
        vi = make_find_var(old_suffix != 0 ? base : name);
        if (vi < 0)
                return 0;
        before = *used;
        if (make_expand(make_text(make_vars[vi].value), &dst[*used],
            cap - *used, automatic, depth + 1U) != 0)
                return -1;
        *used += make_strlen(&dst[before]);
        if (old_suffix == 0) return 0;
        new_len = make_strlen(new_suffix);
        start = before;
        while (start < *used) {
                while (start < *used && dst[start] == ' ') ++start;
                end = start;
                while (end < *used && dst[end] != ' ') ++end;
                len = end - start;
                if (len >= old_len) {
                        for (k = 0U; k < old_len; ++k)
                                if (dst[end - old_len + k] != old_suffix[k])
                                        break;
                        if (k == old_len) {
                                if (new_len > old_len) {
                                        unsigned int delta = new_len - old_len;
                                        if (*used + delta >= cap) return -1;
                                        for (tail = *used + 1U; tail > end;
                                            --tail)
                                                dst[tail + delta - 1U] =
                                                    dst[tail - 1U];
                                        *used += delta;
                                } else if (new_len < old_len) {
                                        unsigned int delta = old_len - new_len;
                                        for (tail = end; tail <= *used;
                                            ++tail)
                                                dst[tail - delta] = dst[tail];
                                        *used -= delta;
                                }
                                for (k = 0U; k < new_len; ++k)
                                        dst[end - old_len + k] = new_suffix[k];
                                end = end - old_len + new_len;
                        }
                }
                start = end;
        }
        return 0;
}

/** @brief Expand literal text, variable references and available automatic variables within capacity and recursion limits. */
static int
make_expand(const char *src, char *dst, unsigned int cap,
    const struct make_auto *automatic, unsigned int depth)
{
        char name[64];
        const char *auto_text;
        unsigned int used;
        unsigned int i;
        unsigned int n;
        char close;

        if (src == 0 || dst == 0 || cap == 0U || depth > 8U)
                return -1;
        used = 0U;
        dst[0] = 0;
        for (i = 0U; src[i] != 0; ++i) {
                if (src[i] != '$') {
                        if (used + 1U >= cap)
                                return -1;
                        dst[used++] = src[i];
                        dst[used] = 0;
                        continue;
                }
                ++i;
                if (src[i] == 0)
                        break;
                if (src[i] == '$') {
                        if (used + 1U >= cap)
                                return -1;
                        dst[used++] = '$';
                        dst[used] = 0;
                        continue;
                }
                auto_text = 0;
                if (automatic != 0) {
                        if (src[i] == '@') auto_text = automatic->target;
                        else if (src[i] == '<') auto_text = automatic->first;
                        else if (src[i] == '?') auto_text = automatic->newer;
                        else if (src[i] == '^') auto_text = automatic->all;
                        else if (src[i] == '*') auto_text = automatic->stem;
                }
                if (auto_text != 0) {
                        if (make_append(dst, cap, &used, auto_text) != 0)
                                return -1;
                        continue;
                }
                if (src[i] == '(' || src[i] == '{') {
                        close = src[i] == '(' ? ')' : '}';
                        n = 0U;
                        ++i;
                        while (src[i] != 0 && src[i] != close) {
                                if (n + 1U >= sizeof(name))
                                        return -1;
                                name[n++] = src[i++];
                        }
                        if (src[i] != close)
                                return -1;
                        name[n] = 0;
                } else {
                        name[0] = src[i];
                        name[1] = 0;
                }
                if (make_expand_value(name, dst, cap, &used, automatic,
                    depth) != 0)
                        return -1;
        }
        return 0;
}

/** @brief Decode inherited name-value records into the variable table, skipping invalid entries. */
static int
make_import_environment(kword_t **envp)
{
        char entry[MAKE_LINE_MAX + 1U];
        char *eq;
        unsigned int i;

        if (envp == 0)
                return 0;
        for (i = 0U; envp[i] != 0 && i < SYS_RUN_ENV_MAX; ++i) {
                if (make_counted_text(envp[i], entry, sizeof(entry)) != 0)
                        continue;
                eq = entry;
                while (*eq != 0 && *eq != '=')
                        ++eq;
                if (*eq != '=')
                        continue;
                *eq++ = 0;
                if (entry[0] != 0 &&
                    make_set_var(entry, eq, '=', MAKE_VAR_ENV) != 0)
                        return -1;
        }
        return 0;
}

/* MAKEFLAGS contains the serial, uppercase SIXBIT switch set. */
static int
make_flag_apply(char flag)
{
        switch (flag) {
        case 'N': make_dry_run = 1; break;
        case 'S': make_silent = 1; break;
        case 'K': make_keep_going = 1; break;
        case 'Q': make_question = 1; make_dry_run = 1; break;
        case 'B': make_always = 1; break;
        case 'I': make_ignore = 1; break;
        case 'R': make_no_implicit = 1; break;
        case 'T': make_touch = 1; break;
        default: return -1;
        }
        return 0;
}

/** @brief Apply the supported serial MAKEFLAGS switches from the inherited variable. */
static int
make_flags_inherit(void)
{
        int vi;
        const char *p;

        vi = make_find_var("MAKEFLAGS");
        if (vi < 0)
                return 0;
        p = make_text(make_vars[vi].value);
        if (*p == '-')
                ++p;
        while (*p != 0) {
                if (*p == ' ') { ++p; continue; }
                if (make_flag_apply(*p++) != 0)
                        return -1;
        }
        return 0;
}

/** @brief Serialize active switches to a counted environment record and the command-precedence MAKEFLAGS variable. */
static int
make_flags_export(void)
{
        char flags[32];
        unsigned int n = 0U;

        flags[n++] = 'M'; flags[n++] = 'A'; flags[n++] = 'K';
        flags[n++] = 'E'; flags[n++] = 'F'; flags[n++] = 'L';
        flags[n++] = 'A'; flags[n++] = 'G'; flags[n++] = 'S';
        flags[n++] = '='; flags[n++] = '-';
        if (make_dry_run && !make_question) flags[n++] = 'N';
        if (make_silent) flags[n++] = 'S';
        if (make_keep_going) flags[n++] = 'K';
        if (make_question) flags[n++] = 'Q';
        if (make_always) flags[n++] = 'B';
        if (make_ignore) flags[n++] = 'I';
        if (make_no_implicit) flags[n++] = 'R';
        if (make_touch) flags[n++] = 'T';
        flags[n] = 0;
        if (u_s6_pack(make_flags_record, U_ARG_WORDS, flags) != 0 ||
            make_set_var("MAKEFLAGS", flags + 10U, '=', MAKE_VAR_COMMAND) != 0)
                return -1;
        make_flags_ready = 1;
        return 0;
}

/** @brief Compare rule names lexicographically as unsigned characters. */
static int
make_rule_compare(const char *a, const char *b)
{
        unsigned int i;
        for (i = 0U; a[i] != 0 && b[i] != 0; ++i)
                if (a[i] != b[i])
                        return (unsigned char)a[i] < (unsigned char)b[i] ? -1 : 1;
        if (a[i] == b[i]) return 0;
        return a[i] == 0 ? -1 : 1;
}

/** @brief Locate the sorted rule-index insertion point without changing stable rule IDs. */
static unsigned int
make_rule_lower_bound(const char *name)
{
        unsigned int lo = 0U, hi = make_rule_count, mid;
        while (lo < hi) {
                mid = lo + (hi - lo) / 2U;
                if (make_rule_compare(make_text(make_rules[
                    make_rule_order[mid]].name), name) < 0)
                        lo = mid + 1U;
                else
                        hi = mid;
        }
        return lo;
}

/** @brief Return the stable ID of an existing named rule or -1. */
static int
make_find_rule(const char *name)
{
        unsigned int pos = make_rule_lower_bound(name);
        if (pos < make_rule_count &&
            make_streq(make_text(make_rules[make_rule_order[pos]].name), name))
                return (int)make_rule_order[pos];
        return -1;
}

/** @brief Find or create a rule, initializing empty links while maintaining the sorted name index. */
static int
make_get_rule(const char *name)
{
        unsigned int off, pos, i;
        int ri;

        /* The insertion position is already determined by the lookup.
         * Reuse it instead of doing a second binary search for new rules. */
        pos = make_rule_lower_bound(name);
        if (pos < make_rule_count &&
            make_streq(make_text(make_rules[make_rule_order[pos]].name), name))
                return (int)make_rule_order[pos];
        if (make_grow_graph((void **)&make_rules, &make_rule_capacity,
            make_rule_count + 1U, sizeof(*make_rules), 32U) != 0)
                return -1;
        if (make_grow_graph((void **)&make_rule_order, &make_rule_order_capacity,
            make_rule_count + 1U, sizeof(*make_rule_order), 32U) != 0)
                return -1;
        off = make_store(name);
        if (off == MAKE_NONE)
                return -1;
        ri = (int)make_rule_count++;
        for (i = make_rule_count - 1U; i > pos; --i)
                make_rule_order[i] = make_rule_order[i - 1U];
        make_rule_order[pos] = (unsigned int)ri;
        make_rules[ri].name = off;
        make_rules[ri].dep_head = MAKE_NONE;
        make_rules[ri].dep_tail = MAKE_NONE;
        make_rules[ri].recipe_head = MAKE_NONE;
        make_rules[ri].recipe_tail = MAKE_NONE;
        make_rules[ri].flags_state = 0U;
        return ri;
}

/** @brief Intern and append a prerequisite, giving a normal dependency precedence over an order-only edge. */
static int
make_add_dep(unsigned int ri, const char *name, int order_only)
{
        unsigned int di;
        unsigned int off;

        if (ri >= make_rule_count)
                return -1;
        off = make_dep_intern(name);
        if (off == MAKE_NONE)
                return -1;
        /* A normal edge takes precedence over an order-only edge, even
         * when the same prerequisite appears in separate declarations. */
        if (order_only || make_dep_order != 0) {
                for (di = make_rules[ri].dep_head; di != MAKE_NONE;
                    di = MAKE_LINK_NEXT(make_deps[di])) {
                        if (MAKE_LINK_TEXT(make_deps[di]) != off)
                                continue;
                        if (order_only)
                                return 0;
                        if (make_order_only(di)) {
                                make_dep_order[di / 36U] &=
                                    ~((kword_t)1UL << (di % 36U));
                                return 0;
                        }
                }
        }
        if (make_grow_graph((void **)&make_deps, &make_dep_capacity,
            make_dep_count + 1U, sizeof(*make_deps), 64U) != 0)
                return -1;
        di = make_dep_count;
        if (order_only) {
                unsigned int old = make_dep_order_capacity;
                unsigned int i;
                if (make_grow_graph((void **)&make_dep_order,
                    &make_dep_order_capacity, di / 36U + 1U,
                    sizeof(*make_dep_order), 2U) != 0)
                        return -1;
                for (i = old; i < make_dep_order_capacity; ++i)
                        make_dep_order[i] = 0UL;
                make_dep_order[di / 36U] |= (kword_t)1UL << (di % 36U);
        }
        ++make_dep_count;
        MAKE_LINK_INIT(make_deps[di], off);
        
        if (make_rules[ri].dep_tail == MAKE_NONE)
                make_rules[ri].dep_head = di;
        else
                MAKE_LINK_SET_NEXT(make_deps[make_rules[ri].dep_tail], di);
        make_rules[ri].dep_tail = di;
        return 0;
}

/** @brief Append an arena-backed recipe to the selected rule's ordered recipe chain. */
static int
make_add_recipe(unsigned int ri, unsigned int text)
{
        unsigned int ci;

        if (ri >= make_rule_count ||
            make_grow_graph((void **)&make_recipes, &make_recipe_capacity,
                make_recipe_count + 1U, sizeof(*make_recipes), 32U) != 0)
                return -1;
        ci = make_recipe_count++;
        MAKE_LINK_INIT(make_recipes[ci], text);
        
        if (make_rules[ri].recipe_tail == MAKE_NONE)
                make_rules[ri].recipe_head = ci;
        else
                MAKE_LINK_SET_NEXT(make_recipes[make_rules[ri].recipe_tail], ci);
        make_rules[ri].recipe_tail = ci;
        return 0;
}

/** @brief Recognize and parse a variable assignment in place, distinguishing it from a rule declaration. */
static int
make_assignment(char *line, unsigned int flags)
{
        char *eq;
        char *colon;
        char *name;
        char *value;
        char op;

        eq = line;
        colon = 0;
        while (*eq != 0 && *eq != '=') {
                if (*eq == ':' && colon == 0)
                        colon = eq;
                ++eq;
        }
        if (*eq != '=')
                return 0;
        op = '=';
        if (eq != line && (eq[-1] == '?' || eq[-1] == '+' || eq[-1] == ':')) {
                op = eq[-1];
                --eq;
        } else if (colon != 0)
                return 0;
        *eq = 0;
        value = eq + 1;
        if (op != '=')
                ++value;
        name = make_trim(line);
        value = make_trim(value);
        if (*name == 0 || make_set_var(name, value, op, flags) != 0)
                return -1;
        return 1;
}

/** @brief Recognize suffix rule names while excluding the supported special targets. */
static int
make_suffix_rule_name(const char *name)
{
        if (name == 0 || name[0] != '.' || name[1] == 0)
                return 0;
        if (make_streq(name, ".PHONY") || make_streq(name, ".SUFFIXES") ||
            make_streq(name, ".PRECIOUS") || make_streq(name, ".SILENT") ||
            make_streq(name, ".IGNORE"))
                return 0;
        return 1;
}

/** @brief Parse expanded target and prerequisite declarations, including special targets and native order-only syntax. */
static int
make_parse_rule(char *line)
{
        char *colon;
        char *lhs;
        char *rhs;
        char *word;
        char *p;
        unsigned int lhs_count;
        unsigned int i;
        int ri;
        int order_only = 0;

        /* Most dependency lines contain no variable references.  Parsing
         * them directly avoids a second scan and copy into the expansion
         * buffer.  make_word() modifies the input in place, which is safe
         * for the already assembled parser line. */
        for (i = 0U; line[i] != 0 && line[i] != '$'; ++i)
                ;
        if (line[i] == '$') {
                if (make_expand(line, make_expand_buf,
                    MAKE_LINE_MAX + 1U, 0, 0U) != 0)
                        return -1;
                colon = make_expand_buf;
        } else
                colon = line;
        while (*colon != 0 && *colon != ':')
                ++colon;
        if (*colon != ':')
                return -1;
        if (colon[1] == ':')
                return -1;
        *colon++ = 0;
        lhs = make_trim(line[i] == '$' ? make_expand_buf : line);
        rhs = make_trim(colon);
        lhs_count = 0U;
        p = lhs;
        while ((word = make_word(&p)) != 0) {
                if (lhs_count >= MAKE_MAX_LHS)
                        return -1;
                ri = make_get_rule(word);
                if (ri < 0)
                        return -1;
                make_current[lhs_count++] = (unsigned int)ri;
                if (make_suffix_rule_name(word))
                        make_rules[ri].flags_state |= MAKE_RULE_SUFFIX;
                if (make_default_rule == MAKE_NONE && word[0] != '.')
                        make_default_rule = (unsigned int)ri;
        }
        if (lhs_count == 0U)
                return -1;
        make_current_count = lhs_count;
        p = rhs;
        while ((word = make_word(&p)) != 0) {
                /* SIXBIT cannot encode the portable make separator '|'.
                 * Native S6REC uses a standalone '!' in dependency lists.
                 * Recipe and variable syntax are unchanged. */
                if (make_streq(word, "!")) {
                        if (order_only || make_streq(lhs, ".PHONY") ||
                            make_streq(lhs, ".SUFFIXES") ||
                            make_streq(lhs, ".PRECIOUS") ||
                            make_streq(lhs, ".SILENT") ||
                            make_streq(lhs, ".IGNORE"))
                                return -1;
                        order_only = 1;
                        continue;
                }
                if (make_streq(lhs, ".PHONY")) {
                        ri = make_get_rule(word);
                        if (ri < 0)
                                return -1;
                        make_rules[ri].flags_state |= MAKE_RULE_PHONY;
                        continue;
                }
                if (make_streq(lhs, ".SUFFIXES")) {
                        ri = make_get_rule(".SUFFIXES");
                        if (ri < 0 || make_add_dep((unsigned int)ri, word, 0) != 0)
                                return -1;
                        continue;
                }
                if (make_streq(lhs, ".PRECIOUS") ||
                    make_streq(lhs, ".SILENT") ||
                    make_streq(lhs, ".IGNORE")) {
                        ri = make_get_rule(word);
                        if (ri < 0)
                                return -1;
                        make_rules[ri].flags_state |=
                            make_streq(lhs, ".PRECIOUS") ? MAKE_RULE_PRECIOUS :
                            (make_streq(lhs, ".SILENT") ? MAKE_RULE_SILENT :
                            MAKE_RULE_IGNORE);
                        continue;
                }
                for (i = 0U; i < lhs_count; ++i)
                        if (make_add_dep(make_current[i], word, order_only) != 0)
                                return -1;
        }
        if (*rhs == 0 && make_streq(lhs, ".SILENT"))
                make_silent = 1;
        if (*rhs == 0 && make_streq(lhs, ".IGNORE"))
                make_ignore = 1;
        if (make_streq(lhs, ".SUFFIXES")) {
                /* An empty declaration resets the active suffix list. */
                if (*rhs == 0) {
                        ri = make_find_rule(".SUFFIXES");
                        if (ri >= 0) {
                                make_rules[ri].dep_head = MAKE_NONE;
                                make_rules[ri].dep_tail = MAKE_NONE;
                        }
                }
                make_suffix_configured = 1;
        }
        if (make_streq(lhs, ".PHONY") || make_streq(lhs, ".SUFFIXES") ||
            make_streq(lhs, ".PRECIOUS") ||
            make_streq(lhs, ".SILENT") || make_streq(lhs, ".IGNORE"))
                make_current_count = 0U;
        return 0;
}

static int make_stat(const char *name, struct make_result *result);

/* No suffix table is allocated unless a makefile explicitly configures it. */
static int
make_suffix_enabled(const char *suffix, unsigned int len)
{
        int ri;
        unsigned int di;
        const char *entry;

        if (!make_suffix_configured)
                return 1;
        ri = make_find_rule(".SUFFIXES");
        if (ri < 0)
                return 0;
        for (di = make_rules[ri].dep_head; di != MAKE_NONE;
            di = MAKE_LINK_NEXT(make_deps[di])) {
                entry = make_text(MAKE_LINK_TEXT(make_deps[di]));
                if (make_strlen(entry) == len) {
                        unsigned int i;
                        for (i = 0U; i < len && entry[i] == suffix[i]; ++i)
                                ;
                        if (i == len)
                                return 1;
                }
        }
        return 0;
}

/** @brief Read bounded logical makefile lines, parse recipes and assignments, and recursively process includes. */
static int
make_parse_file_depth(const char *path, unsigned int include_depth)
{
        struct u_text_reader reader;
        char part[MAKE_LINE_MAX + 1U];
        char *line;
        char *hash;
        char *keyword;
        char *rest;
        unsigned int used;
        unsigned int n;
        unsigned int i;
        unsigned int recipe_text;
        int rc;
        int ar;

        if (include_depth >= MAKE_MAX_INCLUDE_DEPTH ||
            u_text_open(&reader, path) != 0)
                return -1;
        for (;;) {
                rc = u_text_getline(&reader, part, sizeof(part));
                if (rc == U_TEXT_EOF)
                        break;
                if (rc < 0) {
                        u_text_close(&reader);
                        return -1;
                }
                used = 0U;
                make_line[0] = 0;
                for (;;) {
                        n = make_strlen(part);
                        if (n != 0U && part[n - 1U] == '\\') {
                                part[n - 1U] = 0;
                                if (make_append(make_line, sizeof(make_line),
                                    &used, part) != 0 ||
                                    make_append(make_line, sizeof(make_line),
                                    &used, " ") != 0) {
                                        u_text_close(&reader);
                                        return -1;
                                }
                                rc = u_text_getline(&reader, part,
                                    sizeof(part));
                                if (rc < 0) {
                                        u_text_close(&reader);
                                        return -1;
                                }
                                continue;
                        }
                        if (make_append(make_line, sizeof(make_line), &used,
                            part) != 0) {
                                u_text_close(&reader);
                                return -1;
                        }
                        break;
                }
                line = make_trim(make_line);
                if (*line == 0 || *line == '#')
                        continue;
                if (*line == '>') {
                        if (make_current_count == 0U) {
                                u_text_close(&reader);
                                return -1;
                        }
                        ++line;
                        while (*line == ' ')
                                ++line;
                        recipe_text = make_store(line);
                        if (recipe_text == MAKE_NONE) {
                                u_text_close(&reader);
                                return -1;
                        }
                        for (i = 0U; i < make_current_count; ++i)
                                if (make_add_recipe(make_current[i],
                                    recipe_text) != 0) {
                                        u_text_close(&reader);
                                        return -1;
                                }
                        continue;
                }
                make_current_count = 0U;
                hash = line;
                while (*hash != 0 && *hash != '#')
                        ++hash;
                *hash = 0;
                line = make_trim(line);
                if (*line == 0)
                        continue;
                /* Include a separate dependency fragment at this point.
                 * The recursion bound protects the small native stack from
                 * accidentally cyclic inclusions.  The operand is expanded
                 * using variables already defined by the enclosing file. */
                for (i = 0U; line[i] != 0; ++i)
                        make_work[i] = line[i];
                make_work[i] = 0;
                rest = make_work;
                keyword = make_word(&rest);
                if (keyword != 0 &&
                    (make_streq(keyword, "INCLUDE") ||
                     make_streq(keyword, "-INCLUDE"))) {
                        char *inc = make_trim(rest);
                        struct make_result optional_file;
                        if (make_expand(inc, make_expand_buf,
                            MAKE_LINE_MAX + 1U, 0, 0U) != 0 ||
                            make_expand_buf[0] == 0) {
                                u_text_close(&reader);
                                return -1;
                        }
                        /* A missing optional include is allowed, but an
                         * existing malformed include remains a hard error. */
                        if (make_streq(keyword, "-INCLUDE") &&
                            make_stat(make_expand_buf, &optional_file) == 0 &&
                            !optional_file.exists)
                                continue;
                        if (
                            make_parse_file_depth(make_expand_buf,
                                include_depth + 1U) != 0) {
                                make_diag("CANNOT INCLUDE", inc);
                                u_text_close(&reader);
                                return -1;
                        }
                        continue;
                }
                for (i = 0U; line[i] != 0; ++i)
                        make_work[i] = line[i];
                make_work[i] = 0;
                ar = make_assignment(make_work, 0U);
                if (ar < 0 || (ar == 0 && make_parse_rule(line) != 0)) {
                        u_text_close(&reader);
                        return -1;
                }
        }
        u_text_close(&reader);
        return 0;
}

/** @brief Start makefile parsing at the outermost include depth. */
static int
make_parse_file(const char *path)
{
        return make_parse_file_depth(path, 0U);
}

/** @brief Return the length of a valid Gregorian month with leap-year adjustment. */
static unsigned int
make_days(unsigned int month, unsigned int year)
{
        static const unsigned int days[12] = {
                31U, 28U, 31U, 30U, 31U, 30U,
                31U, 31U, 30U, 31U, 30U, 31U
        };

        if (month == 2U && ((year % 4U) == 0U) &&
            (((year % 100U) != 0U) || ((year % 400U) == 0U)))
                return 29U;
        return days[month - 1U];
}

/** @brief Validate packed TIME36 date and time fields before using them to order prerequisites. */
static int
make_time_valid(kword_t t)
{
        unsigned int century;
        unsigned int bcd;
        unsigned int yy;
        unsigned int year;
        unsigned int month;
        unsigned int day;
        unsigned int hour;
        unsigned int minute;
        unsigned int second;

        if (t == 0UL || (t & (1UL << 35U)) != 0UL)
                return 0;
        century = (unsigned int)((t >> 34U) & 1UL);
        bcd = (unsigned int)((t >> 26U) & 0377UL);
        if (((bcd >> 4U) & 017U) > 9U || (bcd & 017U) > 9U)
                return 0;
        yy = ((bcd >> 4U) & 017U) * 10U + (bcd & 017U);
        if ((!century && yy < 26U) || (century && yy > 25U))
                return 0;
        year = century ? 2100U + yy : 2000U + yy;
        month = (unsigned int)((t >> 22U) & 017UL);
        day = (unsigned int)((t >> 17U) & 037UL);
        hour = (unsigned int)((t >> 12U) & 037UL);
        minute = (unsigned int)((t >> 6U) & 077UL);
        second = (unsigned int)(t & 077UL);
        if (month < 1U || month > 12U || day < 1U ||
            day > make_days(month, year) || hour > 23U || minute > 59U ||
            second > 59U)
                return 0;
        return 1;
}

/** @brief Initialize a file result and query VFS metadata, marking valid timestamps separately from existence. */
static int
make_stat(const char *name, struct make_result *result)
{
        struct vfs_stat st;

        result->mtime = 0UL;
        result->exists = 0U;
        result->valid = 0U;
        result->changed = 0U;
        if (u_s6_pack(make_path, U_PATH_WORDS, name) != 0)
                return -1;
        if (dsys_stat(make_path, &st) != 0)
                return 0;
        result->exists = 1U;
        result->mtime = st.mtime;
        result->valid = make_time_valid(st.mtime) ? 1U : 0U;
        return 0;
}

/** @brief Find the first enabled suffix rule whose derived source exists or is buildable. */
static int
make_source_rule(const char *target, struct make_implicit *imp)
{
        const char *dot;
        const char *rn;
        const char *second;
        const char *source_end;
        unsigned int stem_len;
        unsigned int src_len;
        unsigned int target_len;
        unsigned int i;
        unsigned int ri;
        struct make_result sr;

        dot = 0;
        for (i = 0U; target[i] != 0; ++i) {
                if (target[i] == '/')
                        dot = 0;
                else if (target[i] == '.')
                        dot = &target[i];
        }
        for (i = 0U; i < make_suffix_count; ++i) {
                ri = make_suffix_order[i];
                rn = make_text(make_rules[ri].name);
                second = rn + 1;
                while (*second != 0 && *second != '.')
                        ++second;
                if (*second == '.') {
                        if (!make_suffix_enabled(rn, (unsigned int)(second-rn)) ||
                            !make_suffix_enabled(second, make_strlen(second)))
                                continue;
                        if (dot == 0 || !make_streq(second, dot))
                                continue;
                        stem_len = (unsigned int)(dot - target);
                        source_end = second;
                } else {
                        if (!make_suffix_enabled(rn, make_strlen(rn)))
                                continue;
                        /* Classic single-suffix rule: .S: builds FOO from
                         * FOO.S.  It applies only to a target with no suffix
                         * in its final path component. */
                        if (dot != 0)
                                continue;
                        target_len = make_strlen(target);
                        stem_len = target_len;
                        source_end = second;
                }
                src_len = (unsigned int)(source_end - rn);
                if (stem_len + src_len > MAKE_NAME_MAX)
                        continue;
                for (src_len = 0U; src_len < stem_len; ++src_len) {
                        imp->source[src_len] = target[src_len];
                        imp->stem[src_len] = target[src_len];
                }
                imp->stem[stem_len] = 0;
                for (src_len = 0U; rn[src_len] != 0 &&
                    &rn[src_len] < source_end; ++src_len)
                        imp->source[stem_len + src_len] = rn[src_len];
                imp->source[stem_len + src_len] = 0;
                if (make_find_rule(imp->source) >= 0 ||
                    (make_stat(imp->source, &sr) == 0 && sr.exists)) {
                        imp->rule = (int)ri;
                        return 0;
                }
        }
        return -1;
}

/*
 * A zero mtime is the native representation used by immutable image-seeded
 * files and by filesystems which cannot supply a creation time.  Such a
 * prerequisite cannot be ordered against a real timestamp, but repeatedly
 * rebuilding forever is worse and makes source trees shipped on D6FS/TSFS
 * unusable with INSTALL.  Once a target has a valid timestamp, treat a zero
 * prerequisite as older.  Malformed nonzero timestamps remain conservative
 * and force a rebuild.
 */
static int
make_dep_requires_update(const struct make_result *dep,
    const struct make_result *target)
{
        if (!target->exists || !target->valid)
                return 1;
        if (dep->valid)
                return dep->mtime > target->mtime;
        return dep->mtime != 0UL;
}

/** @brief Calculate the occupied native words of a counted SIXBIT record. */
static unsigned int
make_record_words(const kword_t *record)
{
        unsigned int chars;

        chars = (unsigned int)(record[0] & 0777777UL);
        return 1U + (chars + 5U) / 6U;
}

/** @brief Append a counted path or argument record to the bounded process launch buffer. */
static int
make_run_append(unsigned int *used, const kword_t *record)
{
        unsigned int words;
        unsigned int i;

        words = make_record_words(record);
        if (*used + words > MAKE_RUN_WORDS)
                return -1;
        for (i = 0U; i < words; ++i)
                make_run[(*used)++] = record[i];
        return 0;
}

/* Match MAKEFLAGS= directly in SIXBIT without allocating an ASCII scratch
 * line. Each SIXBIT word contains six character slots. */
static int
make_is_flags_record(const kword_t *record)
{
        static const char name[] = "MAKEFLAGS=";
        unsigned int i;

        if ((record[0] & 0777777UL) < 10UL)
                return 0;
        for (i = 0U; i < 10U; ++i)
                if (((record[1U + i / 6U] >>
                    (30U - (i % 6U) * 6U)) & 077UL) !=
                    (kword_t)(name[i] - 040))
                        return 0;
        return 1;
}

/* Forward the inherited environment, replacing (not duplicating) MAKEFLAGS.
 * Pack directly into the already allocated RUN V2 buffer. */
static int
make_run_environment(unsigned int *used, unsigned int *envc)
{
        unsigned int i;

        *envc = 0U;
        if (make_envp != 0) {
                for (i = 0U; make_envp[i] != 0 && i < SYS_RUN_ENV_MAX; ++i) {
                        if (make_is_flags_record(make_envp[i]))
                                continue;
                        if (make_run_append(used, make_envp[i]) != 0)
                                return -1;
                        ++*envc;
                }
        }
        if (make_flags_ready) {
                if (*envc >= SYS_RUN_ENV_MAX ||
                    make_run_append(used, make_flags_record) != 0)
                        return -1;
                ++*envc;
        }
        return 0;
}

/** @brief Launch the shell with a recipe command and inherited environment, then return its completion status. */
static int
make_run_recipe(const char *command)
{
        kword_t path[U_PATH_WORDS];
        kword_t arg0[U_ARG_WORDS];
        kword_t arg1[U_ARG_WORDS];
        kword_t arg2[U_ARG_WORDS];
        struct sys_run *run;
        kword_t status;
        unsigned int used;
        unsigned int envc;
        int pid;

        if (u_s6_pack(path, U_PATH_WORDS, "/SYSTEM/EXEC/DSH") != 0 ||
            u_s6_pack(arg0, U_ARG_WORDS, "DSH") != 0 ||
            u_s6_pack(arg1, U_ARG_WORDS, "-C") != 0 ||
            u_s6_pack(arg2, U_ARG_WORDS, command) != 0)
                return 126;
        used = SYS_RUN_FIXED_WORDS;
        if (make_run_append(&used, path) != 0 ||
            make_run_append(&used, arg0) != 0 ||
            make_run_append(&used, arg1) != 0 ||
            make_run_append(&used, arg2) != 0)
                return 126;
        if (make_run_environment(&used, &envc) != 0)
                return 126;
        if (used + 3U > MAKE_RUN_WORDS)
                return 126;
        make_run[used++] = SYS_RUN_FD_MAP(0U, 0U);
        make_run[used++] = SYS_RUN_FD_MAP(1U, 1U);
        make_run[used++] = SYS_RUN_FD_MAP(2U, 2U);
        run = (struct sys_run *)make_run;
        run->version_words = SYS_RUN_HEADER(SYS_RUN_VERSION, used);
        run->flags = SYS_RUN_PGRP_INHERIT;
        run->pgrp = 0UL;
        run->fdmap_count = 3UL;
        run->argc = 3UL;
        run->envc = envc;
        pid = dsys_run(run);
        if (pid < 0)
                return 126;
        if (dsys_wait((unsigned int)pid, &status, 0U) != pid ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED)
                return 126;
        return (int)SYS_WAIT_STATUS_VALUE(status);
}

/* Resolve the first word of a direct recipe through PATH when it has no
 * directory component. Keep the resolved path in the existing local buffer. */
static int
make_direct_path(kword_t *path, const char *command)
{
        char candidate[U_PATH_WORDS * 6U];
        const char *search;
        struct vfs_stat st;
        unsigned int i, j, k, n;
        int vi;

        for (i = 0U; command[i] != 0; ++i)
                if (command[i] == '/')
                        return u_s6_pack(path, U_PATH_WORDS, command);
        vi = make_find_var("PATH");
        if (vi < 0)
                return -1;
        search = make_text(make_vars[vi].value);
        if (search == 0)
                return -1;
        n = make_strlen(command);
        for (i = 0U; search[i] != 0;) {
                j = 0U;
                while (search[i] != 0 && search[i] != ':') {
                        if (j + n + 2U >= sizeof(candidate))
                                return -1;
                        candidate[j++] = search[i++];
                }
                if (search[i] == ':')
                        ++i;
                if (j == 0U)
                        continue;
                if (candidate[j - 1U] != '/')
                        candidate[j++] = '/';
                for (k = 0U; k < n; ++k)
                        candidate[j++] = command[k];
                candidate[j] = 0;
                if (u_s6_pack(path, U_PATH_WORDS, candidate) == 0 &&
                    dsys_stat(path, &st) == 0 && st.type == VFS_TYPE_REG)
                        return 0;
        }
        return -1;
}

/* A recipe prefixed by '!' is an unquoted argv vector, executed directly
 * through RUN V2 rather than limited to one DSH -C argument (102 chars).
 * This is particularly useful for assembler/linker object lists.  It has
 * no shell expansion, pipelines, redirections, or quoting: use an ordinary
 * recipe for shell syntax. Bare executable names are resolved via PATH. */
static int
make_run_direct(char *command)
{
        kword_t path[U_PATH_WORDS];
        kword_t item[U_ARG_WORDS];
        struct sys_run *run;
        kword_t status;
        char *p;
        char *token;
        unsigned int used;
        unsigned int argc;
        unsigned int envc;
        int pid;

        p = command;
        argc = 0U;
        used = SYS_RUN_FIXED_WORDS;
        while (*p != 0) {
                while (*p == ' ')
                        ++p;
                if (*p == 0)
                        break;
                token = p;
                while (*p != 0 && *p != ' ') {
                        if (*p == '|' || *p == '&' || *p == ';' ||
                            *p == '<' || *p == '>' || *p == '\'' ||
                            *p == '"' || *p == '\\')
                                return 126;
                        ++p;
                }
                if (*p != 0)
                        *p++ = 0;
                if (argc == 0U) {
                        if (make_direct_path(path, token) != 0 ||
                            make_run_append(&used, path) != 0)
                                return 126;
                }
                if (argc >= SYS_RUN_ARG_MAX ||
                    u_s6_pack(item, U_ARG_WORDS, token) != 0 ||
                    make_run_append(&used, item) != 0)
                        return 126;
                ++argc;
        }
        if (argc == 0U)
                return 126;
        if (make_run_environment(&used, &envc) != 0)
                return 126;
        if (used + 3U > MAKE_RUN_WORDS)
                return 126;
        make_run[used++] = SYS_RUN_FD_MAP(0U, 0U);
        make_run[used++] = SYS_RUN_FD_MAP(1U, 1U);
        make_run[used++] = SYS_RUN_FD_MAP(2U, 2U);
        run = (struct sys_run *)make_run;
        run->version_words = SYS_RUN_HEADER(SYS_RUN_VERSION, used);
        run->flags = SYS_RUN_PGRP_INHERIT;
        run->pgrp = 0UL;
        run->fdmap_count = 3UL;
        run->argc = argc;
        run->envc = envc;
        pid = dsys_run(run);
        if (pid < 0)
                return 126;
        if (dsys_wait((unsigned int)pid, &status, 0U) != pid ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED)
                return 126;
        return (int)SYS_WAIT_STATUS_VALUE(status);
}

/** @brief Expand and run recipe chains with quiet, ignore, dry-run and recursive-make semantics. */
static int
make_run_commands(unsigned int head, const struct make_auto *automatic,
    unsigned int rule_flags)
{
        char *p;
        unsigned int ci;
        int ignore;
        int quiet;
        int rc;

        for (ci = head; ci != MAKE_NONE; ci = MAKE_LINK_NEXT(make_recipes[ci])) {
                if (make_expand(make_text(MAKE_LINK_TEXT(make_recipes[ci])),
                    make_expand_buf, sizeof(make_expand_buf), automatic,
                    0U) != 0 || make_strlen(make_expand_buf) > MAKE_RECIPE_MAX)
                        return 1;
                p = make_trim(make_expand_buf);
                ignore = 0;
                quiet = 0;
                while (*p == '@' || *p == '-') {
                        if (*p == '@') quiet = 1;
                        else ignore = 1;
                        ++p;
                }
                p = make_trim(p);
                if (!make_silent && !(rule_flags & MAKE_RULE_SILENT) &&
                    !quiet && !make_question) {
                        (void)u_puts(1, p);
                        (void)u_crlf(1);
                }
                /* Dry-run must still descend into a literal recursive MAKE,
                 * which receives -N through the inherited MAKEFLAGS record.
                 * Never execute arbitrary shell commands in this mode. */
                if (*p == 0 || (make_dry_run &&
                    (make_question ||
                    !((p[0] == 'M' && p[1] == 'A' && p[2] == 'K' &&
                    p[3] == 'E' && (p[4] == ' ' || p[4] == 0)) ||
                    (p[0] == '!' && p[1] == 'M' && p[2] == 'A' &&
                    p[3] == 'K' && p[4] == 'E' &&
                    (p[5] == ' ' || p[5] == 0))))))
                        continue;
                if (*p == '!')
                        rc = make_run_direct(make_trim(p + 1));
                else if (make_strlen(p) <= SYS_RUN_ARG_MAX_CHARS)
                        rc = make_run_recipe(p);
                else
                        rc = 126;
                if (rc != 0 && !ignore && !make_ignore &&
                    !(rule_flags & MAKE_RULE_IGNORE))
                        return rc;
        }
        return 0;
}

static int make_build(const char *name, struct make_result *out,
    unsigned int depth);

/** @brief Append one prerequisite name to the automatic-list buffer, growing it within arena limits. */
static int
make_newer_add(const char *name)
{
        unsigned int used;
        unsigned int need;
        unsigned int next;
        unsigned int i;
        char *p;

        used = make_strlen(make_newer_buf);
        need = used + make_strlen(name) + (used != 0U ? 1U : 0U) + 1U;
        if (need < used) return -1;
        if (need > make_newer_capacity) {
                next = make_newer_capacity;
                while (next < need) {
                        if (next > MAKE_NONE / 2U) return -1;
                        next *= 2U;
                }
                if (make_newer_buf == make_newer_small) {
                        p = realloc(0, next);
                        if (p == 0) return -1;
                        for (i = 0U; i <= used; ++i) p[i] = make_newer_buf[i];
                } else {
                        p = realloc(make_newer_buf, next);
                        if (p == 0) return -1;
                }
                make_newer_buf = p;
                make_newer_capacity = next;
        }
        if (used != 0U && make_append(make_newer_buf, make_newer_capacity,
            &used, " ") != 0)
                return -1;
        return make_append(make_newer_buf, make_newer_capacity, &used,
            name);
}

/* Most invocations never use the automatic newer-prerequisite list.
 * Avoid a second metadata traversal in that common case.  Variables are
 * also inspected because recursive expansion can introduce $? indirectly. */
static int
make_uses_newer(unsigned int recipe)
{
        unsigned int ci;

        if (make_any_var_newer)
                return 1;
        for (ci = recipe; ci != MAKE_NONE; ci = MAKE_LINK_NEXT(make_recipes[ci]))
                if (make_has_newer(make_text(MAKE_LINK_TEXT(make_recipes[ci]))))
                        return 1;
        return 0;
}

/** @brief Determine whether the recipe or a variable may require the all-prerequisites list. */
static int
make_uses_all(unsigned int recipe)
{
        unsigned int ci;

        if (make_any_var_all)
                return 1;
        for (ci = recipe; ci != MAKE_NONE; ci = MAKE_LINK_NEXT(make_recipes[ci]))
                if (make_has_all(make_text(MAKE_LINK_TEXT(make_recipes[ci]))))
                        return 1;
        return 0;
}

/** @brief Set or clear the newer-prerequisite bit for one dependency edge. */
static void
make_mark_newer(unsigned int di, int newer)
{
        kword_t mask = (kword_t)1UL << (di % 36U);
        if (newer)
                make_dep_newer[di / 36U] |= mask;
        else
                make_dep_newer[di / 36U] &= ~mask;
}

/** @brief Read the recorded newer-prerequisite bit for the given edge. */
static int
make_is_newer(unsigned int di)
{
        return (make_dep_newer[di / 36U] &
            ((kword_t)1UL << (di % 36U))) != 0;
}

/** @brief Traverse a target's dependencies, detect cycles, resolve implicit rules and rebuild as required by state and timestamps. */
static int
make_build(const char *name, struct make_result *out, unsigned int depth)
{
        struct make_result target;
        struct make_result dep;
        struct make_implicit *imp;
        struct make_auto automatic;
        struct make_rule *rule;
        const char *depname;
        const char *first;
        unsigned int di;
        unsigned int recipe;
        unsigned int need;
        int implicit_newer;
        int ri;
        int ir;
        int failed;
        int rc;

        if (depth > MAKE_MAX_DEPTH)
                return 1;
        imp = make_implicit_frames[depth];
        if (imp == 0) {
                /* One allocation per depth reached, reused for every
                 * subsequent goal at that depth.  No recursive pointer
                 * is invalidated by growing another depth's buffer. */
                imp = realloc(0, sizeof(*imp));
                if (imp == 0) {
                        make_diag("IMPLICIT SCRATCH EXHAUSTED", name);
                        return 1;
                }
                make_implicit_frames[depth] = imp;
        }
        ri = make_find_rule(name);
        if (ri >= 0) {
                rule = &make_rules[ri];
                if (MAKE_GET_STATE(rule) == MAKE_STATE_ACTIVE) {
                        make_diag("DEPENDENCY CYCLE", name);
                        return 1;
                }
                if (MAKE_GET_STATE(rule) == MAKE_STATE_DONE) {
                        rc = make_stat(name, out);
                        if (rc == 0 && (rule->flags_state & (MAKE_RULE_CHANGED |
                            MAKE_RULE_PHONY)) != 0U)
                                out->changed = 1U;
                        return rc;
                }
                if (MAKE_GET_STATE(rule) == MAKE_STATE_FAILED)
                        return 1;
                MAKE_SET_STATE(rule, MAKE_STATE_ACTIVE);
        } else
                rule = 0;
        /* A PHONY target is always out of date, even if a file with the
         * same name exists.  Its timestamp is irrelevant, so avoid an
         * expensive filesystem query for every PHONY prerequisite. */
        if (rule != 0 && (rule->flags_state & MAKE_RULE_PHONY) != 0U) {
                target.mtime = 0UL;
                target.exists = 0U;
                target.valid = 0U;
                target.changed = 0U;
        } else if (make_stat(name, &target) != 0)
                goto fail;
        imp->rule = -1;
        imp->source[0] = 0;
        imp->stem[0] = 0;
        /* PHONY rules cannot be satisfied by implicit suffix recipes.
         * Skipping that search also prevents quadratic scans when a large
         * graph lists many explicitly PHONY prerequisites. */
        if ((rule == 0 || (rule->recipe_head == MAKE_NONE &&
            (rule->flags_state & MAKE_RULE_PHONY) == 0U)) &&
            !make_no_implicit && make_source_rule(name, imp) == 0)
                ir = imp->rule;
        else
                ir = -1;
        if (rule == 0 && !target.exists && ir < 0) {
                make_diag("DON'T KNOW HOW TO MAKE", name);
                return 1;
        }
        if (rule == 0 && target.exists && ir < 0) {
                *out = target;
                return 0;
        }
        need = make_always || !target.exists || !target.valid;
        if (rule != 0 && (rule->flags_state & MAKE_RULE_PHONY) != 0U)
                need = 1U;
        failed = 0;
        implicit_newer = 0;
        first = 0;
        if (rule != 0) {
                for (di = rule->dep_head; di != MAKE_NONE;
                    di = MAKE_LINK_NEXT(make_deps[di])) {
                        depname = make_text(MAKE_LINK_TEXT(make_deps[di]));
                        if (first == 0 && !make_order_only(di))
                                first = depname;
                        rc = make_build(depname, &dep, depth + 1U);
                        if (rc != 0) {
                                failed = 1;
                                if (!make_keep_going)
                                        goto fail;
                                continue;
                        }
                        make_mark_newer(di, !make_order_only(di) &&
                            (dep.changed ||
                            make_dep_requires_update(&dep, &target)));
                        if (make_is_newer(di))
                                need = 1U;
                }
        }
        if (ir >= 0) {
                if (first == 0)
                        first = imp->source;
                rc = make_build(imp->source, &dep, depth + 1U);
                if (rc != 0)
                        goto fail;
                implicit_newer = dep.changed ||
                    make_dep_requires_update(&dep, &target);
                if (implicit_newer)
                        need = 1U;
        }
        if (failed)
                goto fail;
        recipe = rule != 0 && rule->recipe_head != MAKE_NONE ?
            rule->recipe_head : (ir >= 0 ? make_rules[ir].recipe_head :
            MAKE_NONE);
        /* Build recursion above uses the same small scratch buffer.  Form $?
         * only after all children are complete, when no deeper call can
         * overwrite it. */
        make_newer_buf[0] = 0;
        if (need && recipe != MAKE_NONE && make_uses_newer(recipe)) {
                if (rule != 0) {
                        for (di = rule->dep_head; di != MAKE_NONE;
                            di = MAKE_LINK_NEXT(make_deps[di]))
                                if (make_is_newer(di) &&
                                    make_newer_add(make_text(
                                    MAKE_LINK_TEXT(make_deps[di]))) != 0)
                                        goto fail;
                }
                if (ir >= 0 && implicit_newer &&
                    make_newer_add(imp->source) != 0)
                        goto fail;
        }
        make_all_buf[0] = 0;
        if (need && recipe != MAKE_NONE && make_uses_all(recipe)) {
                unsigned int used = 0U;

                /* Preserve prerequisite order, as required by archives.
                 * The list is bounded by the existing recipe buffer. */
                if (rule != 0) {
                        for (di = rule->dep_head; di != MAKE_NONE;
                            di = MAKE_LINK_NEXT(make_deps[di])) {
                                if (make_order_only(di))
                                        continue;
                                if (used != 0U && make_append(make_all_buf,
                                    sizeof(make_all_buf), &used, " ") != 0)
                                        goto fail;
                                if (make_append(make_all_buf,
                                    sizeof(make_all_buf), &used,
                                    make_text(MAKE_LINK_TEXT(make_deps[di]))) != 0)
                                        goto fail;
                        }
                }
                if (ir >= 0) {
                        if (used != 0U && make_append(make_all_buf,
                            sizeof(make_all_buf), &used, " ") != 0)
                                goto fail;
                        if (make_append(make_all_buf, sizeof(make_all_buf),
                            &used, imp->source) != 0)
                                goto fail;
                }
        }
        if (need && recipe != MAKE_NONE) {
                /* Announce each target before launching a potentially slow
                 * compiler, assembler or linker child.  A silent target
                 * transition otherwise looks like a stalled MAKE on CTY. */
                if (!make_silent && !make_question &&
                    !(rule != 0 && (rule->flags_state & MAKE_RULE_SILENT))) {
                        (void)u_puts(1, "MAKE: BUILD ");
                        (void)u_puts(1, name);
                        (void)u_crlf(1);
                }
                automatic.target = name;
                automatic.first = first == 0 ? "" : first;
                automatic.newer = make_newer_buf;
                automatic.all = make_all_buf;
                automatic.stem = ir >= 0 ? imp->stem : "";
                if (make_touch && !make_dry_run &&
                    !(rule != 0 && (rule->flags_state & MAKE_RULE_PHONY))) {
                        kword_t path[U_PATH_WORDS];
                        kword_t now = dsys_gettime();
                        int fd;
                        if (now == 0UL ||
                            u_s6_pack(path, U_PATH_WORDS, name) != 0)
                                goto fail;
                        fd = dsys_open(path, SYS_O_WRONLY | SYS_O_CREAT |
                            SYS_O_APPEND);
                        if (fd < 0)
                                goto fail;
                        if (dsys_close(fd) != 0 || dsys_utime(path, now) != 0)
                                goto fail;
                        rc = 0;
                } else if (make_touch && !make_dry_run)
                        rc = 0;
                else
                        rc = make_run_commands(recipe, &automatic,
                            rule != 0 ? rule->flags_state : 0U);
                if (rc != 0) {
                        make_diag("RECIPE FAILED", name);
                        goto fail;
                }
                target.changed = 1U;
                if (rule != 0)
                        rule->flags_state |= MAKE_RULE_CHANGED;
                if (!make_dry_run && (rule == 0 ||
                    (rule->flags_state & MAKE_RULE_PHONY) == 0U)) {
                        struct make_result after;
                        if (make_stat(name, &after) == 0 && after.exists) {
                                after.changed = 1U;
                                target = after;
                        }
                }
        } else if (need) {
                target.changed = 1U;
                if (rule != 0)
                        rule->flags_state |= MAKE_RULE_CHANGED;
                if (!target.exists && rule != 0 &&
                    rule->dep_head == MAKE_NONE &&
                    (rule->flags_state & MAKE_RULE_PHONY) == 0U) {
                        make_diag("NO RECIPE FOR", name);
                        goto fail;
                }
        }
        if (rule != 0)
                MAKE_SET_STATE(rule, MAKE_STATE_DONE);
        *out = target;
        return 0;

fail:
        if (rule != 0)
                MAKE_SET_STATE(rule, MAKE_STATE_FAILED);
        return 1;
}

/** @brief Recognize a command-line variable assignment with a nonempty name. */
static int
make_command_assignment(const char *arg)
{
        unsigned int i;

        for (i = 0U; arg[i] != 0; ++i)
                if (arg[i] == '=')
                        return i != 0U;
        return 0;
}

/** @brief Import environment and options, parse the makefile, prepare the compact graph and evaluate the selected goals. */
int
main(int argc, kword_t **argv, kword_t **envp)
{
        char arg[MAKE_LINE_MAX + 1U];
        char makefile[MAKE_NAME_MAX + 1U];
        /* Store goal names in the existing relocatable string arena.
         * A fixed 16 x 104-byte local array used over 400 stack words,
         * nearly half the native 02000-word user-stack reservation.
         * Stable arena offsets survive growth and the final shrink. */
        unsigned int goals[MAKE_MAX_GOALS];
        char *eq;
        struct make_result result;
        unsigned int goal_count;
        unsigned int i;
        unsigned int j;
        int rc;
        int failed;

        make_envp = envp;
        if (make_import_environment(envp) != 0 ||
            make_set_var("MAKE", "MAKE", '=', 0U) != 0) {
                make_diag("VARIABLE STORAGE EXHAUSTED", 0);
                return 2;
        }
        if (make_flags_inherit() != 0) {
                make_diag("INVALID MAKEFLAGS", 0);
                return 2;
        }
        makefile[0] = 'M'; makefile[1] = 'A'; makefile[2] = 'K';
        makefile[3] = 'E'; makefile[4] = 'F'; makefile[5] = 'I';
        makefile[6] = 'L'; makefile[7] = 'E'; makefile[8] = 0;
        goal_count = 0U;
        for (i = 1U; i < (unsigned int)argc; ++i) {
                if (make_counted_text(argv[i], arg, sizeof(arg)) != 0) {
                        make_diag("INVALID ARGUMENT", 0);
                        return 2;
                }
                if ((make_streq(arg, "-F") || make_streq(arg, "-C")) &&
                    i + 1U < (unsigned int)argc) {
                        int chdir_opt;
                        chdir_opt = make_streq(arg, "-C");
                        if (make_counted_text(argv[++i], arg,
                            sizeof(arg)) != 0)
                                return 2;
                        if (chdir_opt) {
                                if (u_s6_pack(make_path, U_PATH_WORDS, arg) !=
                                    0 || dsys_chdir(make_path) != 0) {
                                        make_diag("CANNOT CHDIR", arg);
                                        return 2;
                                }
                        } else {
                                if (make_strlen(arg) > MAKE_NAME_MAX)
                                        return 2;
                                for (j = 0U; arg[j] != 0; ++j)
                                        makefile[j] = arg[j];
                                makefile[j] = 0;
                        }
                        continue;
                }
                if (arg[0] == '-' && arg[1] != 0) {
                        for (j = 1U; arg[j] != 0; ++j) {
                                if (make_flag_apply(arg[j]) != 0) {
                                        make_diag("UNKNOWN OPTION", arg);
                                        return 2;
                                }
                        }
                        continue;
                }
                if (make_command_assignment(arg)) {
                        eq = arg;
                        while (*eq != '=')
                                ++eq;
                        *eq++ = 0;
                        if (make_set_var(arg, eq, '=', MAKE_VAR_COMMAND) != 0) {
                                make_diag("VARIABLE STORAGE EXHAUSTED", arg);
                                return 2;
                        }
                        continue;
                }
                if (goal_count >= MAKE_MAX_GOALS ||
                    make_strlen(arg) > MAKE_NAME_MAX)
                        return 2;
                goals[goal_count] = make_store(arg);
                if (goals[goal_count] == MAKE_NONE) {
                        make_diag("GOAL STORAGE EXHAUSTED", arg);
                        return 2;
                }
                ++goal_count;
        }
        if (make_flags_export() != 0) {
                make_diag("MAKEFLAGS STORAGE EXHAUSTED", 0);
                return 2;
        }
        if (make_parse_file(makefile) != 0) {
                make_diag("CANNOT PARSE", makefile);
                return 1;
        }
        /* Parsing has finished.  Return excess string capacity while
         * preserving word alignment and all stored arena offsets. */
        {
                unsigned int needed = make_arena_used;
                /* Retain native-word alignment after shrinking. */
                needed = (needed + sizeof(kword_t) - 1U) /
                    sizeof(kword_t) * sizeof(kword_t);
                if (needed < make_arena_capacity) {
                        char *smaller = realloc(make_arena, needed);
                        if (smaller != 0) {
                                make_arena = smaller;
                                make_arena_capacity = needed;
                        }
                }
        }
        /* A separate suffix index avoids scanning every ordinary rule for
         * every implicit target.  Never allocate if none are present. */
        for (i = 0U; i < make_rule_count; ++i)
                if ((make_rules[i].flags_state & MAKE_RULE_SUFFIX) != 0U &&
                    make_rules[i].recipe_head != MAKE_NONE)
                        ++make_suffix_count;
        if (make_suffix_count != 0U) {
                unsigned int si = 0U;
                make_suffix_order = realloc(0,
                    make_suffix_count * sizeof(*make_suffix_order));
                if (make_suffix_order == 0) {
                        make_diag("SUFFIX INDEX EXHAUSTED", 0);
                        return 2;
                }
                for (i = 0U; i < make_rule_count; ++i)
                        if ((make_rules[i].flags_state & MAKE_RULE_SUFFIX) != 0U &&
                            make_rules[i].recipe_head != MAKE_NONE)
                                make_suffix_order[si++] = i;
        }
        /* Allocate only one packed bit per dependency, once after parsing. */
        if (make_dep_count != 0U) {
                unsigned int words = (make_dep_count + 35U) / 36U;
                make_dep_newer = realloc(0, words * sizeof(*make_dep_newer));
                if (make_dep_newer == 0) {
                        make_diag("DEPENDENCY STORAGE EXHAUSTED", 0);
                        return 2;
                }
                for (i = 0U; i < words; ++i)
                        make_dep_newer[i] = 0UL;
        }
        if (goal_count == 0U) {
                if (make_default_rule == MAKE_NONE) {
                        make_diag("NO TARGET", 0);
                        return 1;
                }
                if (make_strlen(make_text(make_rules[make_default_rule].name)) >
                    MAKE_NAME_MAX)
                        return 1;
                goals[0] = make_rules[make_default_rule].name;
                goal_count = 1U;
        }
        failed = 0;
        for (i = 0U; i < goal_count; ++i) {
                rc = make_build(make_text(goals[i]), &result, 0U);
                if (rc != 0) {
                        failed = 1;
                        if (!make_keep_going)
                                break;
                } else if (make_question && result.changed)
                        failed = 1;
        }
        return failed ? 1 : 0;
}
