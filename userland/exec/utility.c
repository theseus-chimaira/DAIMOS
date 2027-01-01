/** @file utility.c
 * @brief Implement build-selected text, arithmetic, file, documentation and system utilities.
 */
#include <string.h>
#include "utility.h"
#include "text.h"
#include "../libhelp/sixmd.h"

#define UTIL_LINE_CHARS 256U
#define UTIL_SORT_LINES 32U
#define UTIL_SORT_CHARS 96U
#define UTIL_WORD_BUF   32U
#define UTIL_RUN_WORDS 192U

#ifndef UTIL_GROUP
#define UTIL_GROUP 1
#endif

#ifndef DAIMOS_UTILITY_PROGRAM
#define DAIMOS_UTILITY_PROGRAM 0
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DD
#include "s6-number.h"
#include "word-stream.h"
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_GREP
#include "../libregsix/regsix.h"
#endif

#define UTIL_NEEDS_S6_TEXT \
    (DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WHICH || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HEAD || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_GREP || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WC || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TAIL || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CUT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_SORT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_STRINGS || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_MAN || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HELP || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_APROPOS || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TREE || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_FIND || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DU)

#define UTIL_NEEDS_S6 \
    (UTIL_NEEDS_S6_TEXT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BASENAME || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DIRNAME || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_EXPR || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BC || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEST || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BRACKET || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CAL)

#if UTIL_NEEDS_S6
static unsigned int
util_s6_len(const kword_t *s)
{
        return s == 0 ? 0U : (unsigned int)(s[0] & 0777777UL);
}

/** @brief Decode a counted SIXBIT character at a bounded position, returning zero outside the record. */
static int
util_s6_ch(const kword_t *s, unsigned int pos)
{
        unsigned int sh;

        if (s == 0 || pos >= util_s6_len(s))
                return 0;
        sh = 30U - (pos % 6U) * 6U;
        return (int)(((s[1U + pos / 6U] >> sh) & 077UL) + 040UL);
}
#endif

#if UTIL_NEEDS_S6_TEXT || DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_EXPR || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BC
/** @brief Convert a counted SIXBIT string to a bounded NUL-terminated character buffer. */
static int
util_s6_text(const kword_t *s, char *dst, unsigned int size)
{
        unsigned int n;
        unsigned int i;

        n = util_s6_len(s);
        if (size == 0U || n >= size)
                return -1;
        for (i = 0U; i < n; ++i)
                dst[i] = (char)util_s6_ch(s, i);
        dst[n] = 0;
        return 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HEAD || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_GREP || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WC || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEE || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TAIL || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CUT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_SORT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DD || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_STRINGS
static int
util_error(struct u_io *io, const char *name, const kword_t *arg)
{
        if (u_puts(io->err_fd, name) != 0 || u_puts(io->err_fd, ": ") != 0)
                return 1;
        if (arg != 0)
                (void)u_put_s6(io->err_fd, arg);
        (void)u_crlf(io->err_fd);
        return 1;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HEAD || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_GREP || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WC || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TAIL || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CUT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_SORT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_STRINGS
static int
util_open_text_arg(struct u_text_reader *r, const kword_t *arg)
{
        char path[U_PATH_WORDS * 6U];

        if (util_s6_text(arg, path, sizeof(path)) != 0)
                return -1;
        return u_text_open(r, path);
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DIRNAME || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HEAD || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEE || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TAIL || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_SORT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_APROPOS || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CAL
static int
util_put_line(int fd, const char *line)
{
        return u_puts(fd, line) != 0 || u_crlf(fd) != 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEE
/** @brief Encode one bounded text line to a complete canonical SIXBIT text record and write all its words. */
static int
util_write_s6rec_line(int fd, const char *line)
{
        kword_t record[44];
        unsigned int chars;
        unsigned int i;
        unsigned int words;

        for (i = 0U; i < 44U; ++i)
                record[i] = 0UL;
        chars = 0U;
        while (line[chars] != 0) {
                unsigned int sh;
                int ch;

                if (chars >= 258U)
                        return -1;
                ch = (unsigned char)line[chars];
                if (ch < 040 || ch > 0137)
                        return -1;
                sh = 30U - (chars % 6U) * 6U;
                record[1U + chars / 6U] |=
                    ((kword_t)((unsigned int)ch - 040U) & 077UL) << sh;
                ++chars;
        }
        record[0] = (1UL << 30) | (kword_t)chars;
        words = 1U + (chars + 5U) / 6U;
        return u_write_words_all(fd, record, words);
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEST || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BRACKET || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HEAD || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TAIL || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CUT || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DD || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CAL
static int

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DD
dd_parse_uint(const kword_t *arg, unsigned int *out, unsigned int first)
#else
util_parse_uint(const kword_t *arg, unsigned int *out)
#endif
{
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DD
        kword_t value;

        if (u_s6_number(arg, 10U, 0777777777777UL, &value, first) ||
            value != (unsigned int)value)
                return -1;
        *out = (unsigned int)value;
        return 0;
#else
        unsigned int n;
        unsigned int i;
        unsigned int v;
        int ch;

        n = util_s6_len(arg);
        if (n == 0U)
                return -1;
        v = 0U;
        for (i = 0U; i < n; ++i) {
                ch = util_s6_ch(arg, i);
                if (ch < '0' || ch > '9')
                        return -1;
                v = v * 10U + (unsigned int)(ch - '0');
        }
        *out = v;
        return 0;
#endif
}
#endif

#if UTIL_GROUP == 1
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CHECK
static int
util_cmd_check(int argc, kword_t **argv, struct u_io *io)
{
        struct vfs_stat st;

        (void)io;
        if (argc != 2)
                return 2;
        return dsys_stat(argv[1], &st) == 0 ? 0 : 1;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BASENAME
static int
util_cmd_basename(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int n;
        unsigned int start;
        unsigned int i;

        if (argc != 2)
                return 2;
        n = util_s6_len(argv[1]);
        start = 0U;
        for (i = 0U; i < n; ++i)
                if (util_s6_ch(argv[1], i) == '/')
                        start = i + 1U;
        for (i = start; i < n; ++i)
                if (u_putc(io->out_fd, util_s6_ch(argv[1], i)) != 0)
                        return 1;
        return u_crlf(io->out_fd) != 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DIRNAME
static int
util_cmd_dirname(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int n;
        unsigned int slash;
        unsigned int i;

        if (argc != 2)
                return 2;
        n = util_s6_len(argv[1]);
        slash = 0U;
        for (i = 0U; i < n; ++i)
                if (util_s6_ch(argv[1], i) == '/')
                        slash = i;
        if (slash == 0U)
                return util_put_line(io->out_fd,
                    n != 0U && util_s6_ch(argv[1], 0U) == '/' ? "/" : ".");
        for (i = 0U; i < slash; ++i)
                if (u_putc(io->out_fd, util_s6_ch(argv[1], i)) != 0)
                        return 1;
        return u_crlf(io->out_fd) != 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_ENV
static int
util_cmd_env(int argc, kword_t **argv, kword_t **envp, struct u_io *io)
{
        unsigned int i;

        (void)argv;
        if (argc != 1)
                return 2;
        if (envp == 0)
                return 0;
        for (i = 0U; envp[i] != 0; ++i)
                if (u_put_s6(io->out_fd, envp[i]) != 0 ||
                    u_crlf(io->out_fd) != 0)
                        return 1;
        return 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WHICH
/** @brief Construct a candidate command path, check its existence and print a successful match. */
static int
util_which_path(const char *prefix, const kword_t *name, int outfd)
{
        char command[U_PATH_WORDS * 6U];
        char path[U_PATH_WORDS * 6U];
        kword_t packed[U_PATH_WORDS];
        struct vfs_stat st;
        unsigned int i;
        unsigned int j;

        if (util_s6_text(name, command, sizeof(command)) != 0)
                return -1;
        i = 0U;
        while (prefix[i] != 0) {
                if (i + 1U >= sizeof(path))
                        return -1;
                path[i] = prefix[i];
                ++i;
        }
        j = 0U;
        while (command[j] != 0) {
                if (i + 1U >= sizeof(path))
                        return -1;
                path[i++] = command[j++];
        }
        path[i] = 0;
        if (u_s6_pack(packed, U_PATH_WORDS, path) != 0 ||
            dsys_stat(packed, &st) != 0)
                return 0;
        return u_puts(outfd, path) != 0 || u_crlf(outfd) != 0 ? -1 : 1;
}

static int
util_cmd_which(int argc, kword_t **argv, struct u_io *io)
{
        struct vfs_stat st;
        int found;
        int rc;
        int a;

        if (argc < 2)
                return 2;
        rc = 0;
        for (a = 1; a < argc; ++a) {
                unsigned int n;
                unsigned int i;
                int slash;

                n = util_s6_len(argv[a]);
                slash = 0;
                for (i = 0U; i < n; ++i)
                        if (util_s6_ch(argv[a], i) == '/') {
                                slash = 1;
                                break;
                        }
                if (slash) {
                        if (dsys_stat(argv[a], &st) == 0) {
                                if (u_put_s6(io->out_fd, argv[a]) != 0 ||
                                    u_crlf(io->out_fd) != 0)
                                        return 1;
                                continue;
                        }
                        rc = 1;
                        continue;
                }
                found = util_which_path("/SYSTEM/EXEC/", argv[a],
                    io->out_fd);
                if (found < 0)
                        return 1;
                if (found == 0)
                        found = util_which_path("/OPTION/BASE/EXEC/", argv[a],
                            io->out_fd);
                if (found < 0)
                        return 1;
                if (found != 0)
                        continue;
                rc = 1;
        }
        return rc;
}
#endif
#endif

#if UTIL_GROUP == 2
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CMP
#include "cmp.h"
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HEAD
#include "s6rec-stream.h"
#include "s6-number.h"
#include "s6-getflags.h"
#include "s6_getopt.h"

static int
util_cmd_head(int argc, kword_t **argv, struct u_io *io)
{
        static const kword_t alphabet = PDP10_SIX6('N',':','C',':',' ',' ');
        struct s6opt_word spec, word, following;
        struct s6opt_result opt;
        kword_t limit, left;
        int first, chars, a, fd, own, tty, rc, next, kind;

        limit = 10UL;
        chars = 0;
        first = 1;
        /* Retain the documented leading positional record count. */
        if (argc > 1 && !u_s6_number(argv[1], 10U, 0777777777777UL,
            &limit, 0U))
                ++first;
        spec.words = &alphabet;
        spec.len = 4U;
        opt.offset = 0U;
        while (first < argc) {
                word.words = argv[first] + 1U;
                word.len = (unsigned int)(argv[first][0] & 0777777UL);
                if (first + 1 < argc) {
                        following.words = argv[first + 1] + 1U;
                        following.len = (unsigned int)(argv[first + 1][0] & 0777777UL);
                }
                kind = s6_getopt(&spec, &word,
                    first + 1 < argc ? &following : 0, &opt);
                first += opt.advance;
                if (kind == S6OPT_END)
                        break;
                if (kind != S6OPT_OPTION)
                        return util_error(io, "HEAD: INVALID OPTION", 0);
                if (u_s6_number_view(opt.arg.words, opt.first + opt.arg.len,
                    10U, 0777777777777UL, &limit, opt.first))
                        return util_error(io, "HEAD: INVALID COUNT", 0);
                chars = opt.option == 'C';
        }
        tty = dsys_isatty(io->out_fd) >= 0;
        rc = 0;
        a = first;
        do {
                own = a < argc && !U_S6_IS_DASH(argv[a]);
                fd = own ? dsys_open(argv[a], SYS_O_RDONLY) : io->in_fd;
                if (fd < 0) {
                        rc = util_error(io, "HEAD: OPEN FAILED", argv[a]);
                        continue;
                }
                if (argc - first > 1) {
                        if ((a != first && u_crlf(io->out_fd)) ||
                            u_puts(io->out_fd, "==> ") ||
                            (own ? u_put_s6(io->out_fd, argv[a]) :
                                u_puts(io->out_fd, "STANDARD INPUT")) ||
                            u_puts(io->out_fd, " <==") || u_crlf(io->out_fd)) {
                                if (own)
                                        (void)dsys_close(fd);
                                return 1;
                        }
                }
                /* Publish headings before bypassing the text sink. */
                if (!tty && u_text_sink_flush() != 0) {
                        if (own)
                                (void)dsys_close(fd);
                        return 1;
                }
                left = limit;
                next = 1;
                while (left && next == 1)
                        next = u_s6rec_prefix(fd, io->out_fd, tty, &left, chars);
                if (own && dsys_close(fd) != 0)
                        rc = 1;
                if (next != 1 && next != U_TEXT_EOF)
                        return util_error(io, "HEAD: STREAM FAILED", 0);
        } while (++a < argc);
        return rc;
}

#endif
#endif

#if UTIL_GROUP == 3 && DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_APROPOS
static int
util_contains(const char *line, const char *pat)
{
        unsigned int i;
        unsigned int j;

        if (pat[0] == 0)
                return 1;
        for (i = 0U; line[i] != 0; ++i) {
                for (j = 0U; pat[j] != 0 && line[i + j] == pat[j]; ++j)
                        ;
                if (pat[j] == 0)
                        return 1;
        }
        return 0;
}
#endif

#if UTIL_GROUP == 2
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_GREP
static int
util_cmd_grep(int argc, kword_t **argv, struct u_io *io)
{
        struct u_text_reader r;
        kword_t code[256], work[16], line[44];
        struct regsix regex;
        struct regsix_match match;
        int rc, found, flags, arg, invert, quiet, selected, error;
        int count, number, whole, names, multiple, standard;
        kword_t lineno, hits;

        flags = invert = quiet = found = error = 0;
        count = number = whole = names = 0;
        arg = 1;
        while (arg < argc && util_s6_ch(argv[arg], 0U) == '-') {
                unsigned int i;
                if (u_s6_eq(argv[arg], "--")) { ++arg; break; }
                if (u_s6_eq(argv[arg], "-")) break;
                for (i = 1U; i < util_s6_len(argv[arg]); ++i) {
                        switch (util_s6_ch(argv[arg], i)) {
                        case 'E': flags = REGSIX_ERE; break;
                        case 'F': flags = REGSIX_LITERAL; break;
                        case 'V': invert = 1; break;
                        case 'Q': quiet = 1; break;
                        case 'C': count = 1; break;
                        case 'N': number = 1; break;
                        case 'X': whole = 1; break;
                        case 'L': names = 1; break;
                        default: return 2;
                        }
                }
                ++arg;
        }
        if (arg == argc) return 2;
        regex.code = code;
        regex.capacity = sizeof(code) / sizeof(code[0]);
        if (regsix_comp(&regex, argv[arg] + 1, util_s6_len(argv[arg]), flags) != REGSIX_OK) {
                (void)util_error(io, "GREP: INVALID PATTERN", argv[arg]);
                return 2;
        }
        ++arg;
        multiple = argc - arg > 1;
        do {
                lineno = hits = 0;
                standard = arg == argc || u_s6_eq(argv[arg], "-");
                if (standard) U_TEXT_READER_INIT(&r, io->in_fd);
                else if (util_open_text_arg(&r, argv[arg]) != 0) {
                        (void)util_error(io, "GREP", argv[arg]);
                        error = 1;
                        continue;
                }
                while ((rc = standard ? u_text_getpacked_fd(io->in_fd, line + 1,
                    sizeof(line) / sizeof(line[0]) - 1U) :
                    u_text_gets6(&r, line, sizeof(line) / sizeof(line[0]))) >= 0) {
                        line[0] = (kword_t)rc;
                        ++lineno;
                        selected = regsix_exec(&regex, line + 1, (unsigned int)rc,
                            0U, &match, work, sizeof(work) / sizeof(work[0]));
                        if (selected < 0) { error = 1; break; }
                        if (whole && selected == REGSIX_OK &&
                            (match.start != 0 || match.end != rc)) selected = REGSIX_NOMATCH;
                        if ((selected == REGSIX_OK) == invert) continue;
                        found = 1;
                        ++hits;
                        if (quiet || names) break;
                        if (count) continue;
                        if ((multiple && (u_put_s6(io->out_fd, argv[arg]) || u_putc(io->out_fd, ':'))) ||
                            (number && (u_put_uint(io->out_fd, lineno) || u_putc(io->out_fd, ':')))) {
                                error = 1;
                                break;
                        }
                        if (u_put_s6(io->out_fd, line) != 0 || u_crlf(io->out_fd) != 0) {
                                error = 1;
                                break;
                        }
                }
                if (!standard) u_text_close(&r);
                if (rc == U_TEXT_ERROR) error = 1;
                if (quiet && found) return 0;
                if (!quiet && names && hits) {
                        if ((arg < argc ? u_put_s6(io->out_fd, argv[arg]) : u_puts(io->out_fd, "STDIN")) || u_crlf(io->out_fd)) error = 1;
                } else if (!quiet && !names && count) {
                        if ((multiple && (u_put_s6(io->out_fd, argv[arg]) || u_putc(io->out_fd, ':'))) ||
                            u_put_uint(io->out_fd, hits) || u_crlf(io->out_fd)) error = 1;
                }
        } while (++arg < argc);
        return error ? 2 : found ? 0 : 1;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WC
static int
util_cmd_wc(int argc, kword_t **argv, struct u_io *io)
{
        struct u_text_reader r;
        char line[UTIL_LINE_CHARS];
        kword_t lines;
        kword_t words;
        kword_t chars;
        unsigned int i;
        int inword;
        int rc;
        int first;
        int flags;
        int a;
        kword_t totals[3];

        flags = 0;
        first = 1;
        while (first < argc && util_s6_ch(argv[first], 0U) == '-') {
                if (u_s6_eq(argv[first], "--")) { ++first; break; }
                if (u_s6_eq(argv[first], "-")) break;
                for (i = 1U; i < util_s6_len(argv[first]); ++i) {
                        rc = util_s6_ch(argv[first], i);
                        if (rc == 'L') flags |= 1;
                        else if (rc == 'W') flags |= 2;
                        else if (rc == 'C' || rc == 'M') flags |= 4;
                        else return 2;
                }
                ++first;
        }
        if (flags == 0) flags = 7;
        totals[0] = totals[1] = totals[2] = 0UL;
        a = first;
        do {
        if (a == argc || u_s6_eq(argv[a], "-")) {
                if (u_text_open_fd(&r, io->in_fd) != 0) return 1;
        } else if (util_open_text_arg(&r, argv[a]) != 0)
                return util_error(io, "WC", argv[a]);
        lines = words = chars = 0UL;
        while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0) {
                ++lines;
                inword = 0;
                for (i = 0U; line[i] != 0; ++i) {
                        ++chars;
                        if (line[i] == ' ' || line[i] == '\t')
                                inword = 0;
                        else if (!inword) {
                                ++words;
                                inword = 1;
                        }
                }
                ++chars;
        }
        u_text_close(&r);
        if (rc == U_TEXT_ERROR)
                return 1;
        totals[0] += lines;
        totals[1] += words;
        totals[2] += chars;
        if ((flags & 1) && u_put_uint(io->out_fd, lines) != 0) return 1;
        if ((flags & 2) && ((flags & 1 && u_putc(io->out_fd, ' ') != 0) ||
            u_put_uint(io->out_fd, words) != 0)) return 1;
        if ((flags & 4) && ((flags & 3 && u_putc(io->out_fd, ' ') != 0) ||
            u_put_uint(io->out_fd, chars) != 0)) return 1;
        if (argc - first > 1 && (u_putc(io->out_fd, ' ') != 0 ||
            u_put_s6(io->out_fd, argv[a]) != 0)) return 1;
        if (u_crlf(io->out_fd) != 0) return 1;
        } while (++a < argc);
        if (argc - first > 1) {
                for (i = 0U; i < 3U; ++i) {
                        if (!(flags & (1 << i))) continue;
                        if (u_put_uint(io->out_fd, totals[i]) != 0 ||
                            u_putc(io->out_fd, ' ') != 0) return 1;
                }
                if (u_puts(io->out_fd, "TOTAL") != 0 ||
                    u_crlf(io->out_fd) != 0) return 1;
        }
        return 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEE
static int
util_cmd_tee(int argc, kword_t **argv, struct u_io *io)
{
        struct u_text_reader r;
        char line[UTIL_LINE_CHARS];
        int out;
        int rc;

        if (argc != 2)
                return 2;
        out = dsys_open(argv[1], SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC);
        if (out < 0)
                return util_error(io, "TEE", argv[1]);
        if (u_text_open_fd(&r, io->in_fd) != 0) {
                (void)dsys_close(out);
                return 1;
        }
        while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0) {
                if (util_put_line(io->out_fd, line) != 0 ||
                    util_write_s6rec_line(out, line) != 0) {
                        rc = U_TEXT_ERROR;
                        break;
                }
        }
        u_text_close(&r);
        if (dsys_close(out) != 0) return 1;
        return rc == U_TEXT_ERROR ? 1 : 0;
}
#endif
#endif

#if UTIL_GROUP == 1 && \
    (DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_EXPR || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BC)
struct util_expr {
        const char *s;
        unsigned int pos;
        int error;
};

static int util_expr_cmp(struct util_expr *st);

/** @brief Advance over expression spaces and tabs. */
static void
util_expr_skip(struct util_expr *st)
{
        while (st->s[st->pos] == ' ' || st->s[st->pos] == '\t')
                ++st->pos;
}

/** @brief Consume an optional sign and decimal digits, setting the parser error flag for missing digits. */
static int
util_expr_number(struct util_expr *st)
{
        int neg;
        int value;

        util_expr_skip(st);
        neg = 0;
        if (st->s[st->pos] == '-') {
                neg = 1;
                ++st->pos;
        }
        util_expr_skip(st);
        if (st->s[st->pos] < '0' || st->s[st->pos] > '9') {
                st->error = 1;
                return 0;
        }
        value = 0;
        while (st->s[st->pos] >= '0' && st->s[st->pos] <= '9') {
                value = value * 10 + st->s[st->pos] - '0';
                ++st->pos;
        }
        return neg ? -value : value;
}

/** @brief Evaluate a numeric atom or parenthesized expression, requiring its closing delimiter. */
static int
util_expr_primary(struct util_expr *st)
{
        int value;

        util_expr_skip(st);
        if (st->s[st->pos] != '(')
                return util_expr_number(st);
        ++st->pos;
        value = util_expr_cmp(st);
        util_expr_skip(st);
        if (st->s[st->pos] != ')') {
                st->error = 1;
                return 0;
        }
        ++st->pos;
        return value;
}

/** @brief Evaluate multiplicative operators left to right and flag division or remainder by zero. */
static int
util_expr_mul(struct util_expr *st)
{
        int value;

        value = util_expr_primary(st);
        for (;;) {
                int op;
                int rhs;

                util_expr_skip(st);
                op = st->s[st->pos];
                if (op != '*' && op != '/' && op != '%')
                        return value;
                ++st->pos;
                rhs = util_expr_primary(st);
                if (st->error)
                        return 0;
                if (op == '*')
                        value *= rhs;
                else if (rhs == 0) {
                        st->error = 1;
                        return 0;
                } else if (op == '/')
                        value /= rhs;
                else
                        value %= rhs;
        }
}

/** @brief Evaluate addition and subtraction over multiplicative operands. */
static int
util_expr_add(struct util_expr *st)
{
        int value;

        value = util_expr_mul(st);
        for (;;) {
                int op;
                int rhs;

                util_expr_skip(st);
                op = st->s[st->pos];
                if (op != '+' && op != '-')
                        return value;
                ++st->pos;
                rhs = util_expr_mul(st);
                if (st->error)
                        return 0;
                if (op == '+')
                        value += rhs;
                else
                        value -= rhs;
        }
}

/** @brief Consume a complete named comparison operator only when its trailing delimiter is valid. */
static int
util_expr_word(struct util_expr *st, const char *word)
{
        unsigned int p;
        unsigned int i;

        util_expr_skip(st);
        p = st->pos;
        for (i = 0U; word[i] != 0; ++i)
                if (st->s[p + i] != word[i])
                        return 0;
        if (st->s[p + i] != 0 && st->s[p + i] != ' ' &&
            st->s[p + i] != '\t' && st->s[p + i] != ')')
                return 0;
        st->pos = p + i;
        return 1;
}

/** @brief Evaluate named relational and equality operators over arithmetic expressions. */
static int
util_expr_cmp(struct util_expr *st)
{
        int value;

        value = util_expr_add(st);
        for (;;) {
                int rhs;

                if (util_expr_word(st, "EQ")) {
                        rhs = util_expr_add(st);
                        value = value == rhs;
                } else if (util_expr_word(st, "NE")) {
                        rhs = util_expr_add(st);
                        value = value != rhs;
                } else if (util_expr_word(st, "LT")) {
                        rhs = util_expr_add(st);
                        value = value < rhs;
                } else if (util_expr_word(st, "LE")) {
                        rhs = util_expr_add(st);
                        value = value <= rhs;
                } else if (util_expr_word(st, "GT")) {
                        rhs = util_expr_add(st);
                        value = value > rhs;
                } else if (util_expr_word(st, "GE")) {
                        rhs = util_expr_add(st);
                        value = value >= rhs;
                } else
                        return value;
                if (st->error)
                        return 0;
        }
}

/** @brief Decode and join counted operands with spaces in a bounded character buffer. */
static int
util_join_args(int argc, kword_t **argv, char *buf, int size)
{
        int n;

        while (--argc > 0) {
                ++argv;
                if (util_s6_text(*argv, buf, size) != 0)
                        return -1;
                if (argc == 1)
                        return 0;
                n = (int)util_s6_len(*argv);
                buf[n++] = ' ';
                size -= n;
                buf += n;
        }
        return -1;
}

/** @brief Evaluate a complete expression and reject parser errors or trailing text. */
static int
util_eval_expr_text(const char *text, int *out)
{
        struct util_expr st;

        st.s = text;
        st.pos = 0U;
        st.error = 0;
        *out = util_expr_cmp(&st);
        util_expr_skip(&st);
        return st.error || st.s[st.pos] != 0 ? -1 : 0;
}

/** @brief Write a signed decimal result using the unsigned decimal output helper. */
static int
util_put_int(int fd, int value)
{
        if (value < 0) {
                if (u_putc(fd, '-') != 0)
                        return 1;
                return u_put_uint(fd, (kword_t)(-value));
        }
        return u_put_uint(fd, (kword_t)value);
}

static int
util_cmd_expr(int argc, kword_t **argv, struct u_io *io)
{
        char expr[UTIL_LINE_CHARS];
        int value;

        if (argc < 2 || util_join_args(argc, argv, expr,
            sizeof(expr)) != 0 || util_eval_expr_text(expr, &value) != 0)
                return 2;
        if (util_put_int(io->out_fd, value) != 0 || u_crlf(io->out_fd) != 0)
                return 2;
        return value == 0 ? 1 : 0;
}

static int
util_cmd_bc(int argc, kword_t **argv, struct u_io *io)
{
        char expr[UTIL_LINE_CHARS];
        struct u_text_reader r;
        int value;
        int rc;

        if (argc > 1) {
                if (util_join_args(argc, argv, expr, sizeof(expr)) != 0 ||
                    util_eval_expr_text(expr, &value) != 0)
                        return 2;
                return util_put_int(io->out_fd, value) != 0 ||
                    u_crlf(io->out_fd) != 0;
        }
        if (u_text_open_fd(&r, io->in_fd) != 0)
                return 1;
        while ((rc = u_text_getline(&r, expr, sizeof(expr))) >= 0) {
                if (util_eval_expr_text(expr, &value) != 0)
                        break;
                if (util_put_int(io->out_fd, value) != 0 ||
                    u_crlf(io->out_fd) != 0) {
                        u_text_close(&r);
                        return 1;
                }
        }
        u_text_close(&r);
        if (rc == U_TEXT_EOF)
                return 0;
        return 2;
}
#endif

#if UTIL_GROUP == 1 && \
    (DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEST || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BRACKET)
static int
util_s6_same(const kword_t *a, const kword_t *b)
{
        unsigned int n;
        unsigned int i;

        n = util_s6_len(a);
        if (n != util_s6_len(b))
                return 0;
        for (i = 0U; i < n; ++i)
                if (util_s6_ch(a, i) != util_s6_ch(b, i))
                        return 0;
        return 1;
}

/** @brief Evaluate supported string and file predicates using counted strings and VFS metadata. */
static int
util_test_unary(const kword_t *op, const kword_t *arg)
{
        struct vfs_stat st;

        if (u_s6_eq(op, "-Z")) return util_s6_len(arg) == 0U ? 0 : 1;
        if (u_s6_eq(op, "-N")) return util_s6_len(arg) != 0U ? 0 : 1;
        if (u_s6_eq(op, "-NZ")) {
                if (util_s6_len(arg) == 0U) return 1;
                if (util_s6_len(arg) == 1U && util_s6_ch(arg, 0U) == '0') return 1;
                return 0;
        }
        if (dsys_stat((kword_t *)arg, &st) != 0)
                return (u_s6_eq(op, "-E") || u_s6_eq(op, "-R") ||
                    u_s6_eq(op, "-W") || u_s6_eq(op, "-X") ||
                    u_s6_eq(op, "-D") || u_s6_eq(op, "-F")) ? 1 : 2;
        if (u_s6_eq(op, "-E") || u_s6_eq(op, "-R") ||
            u_s6_eq(op, "-W") || u_s6_eq(op, "-X")) return 0;
        if (u_s6_eq(op, "-D")) return st.type == VFS_TYPE_DIR ? 0 : 1;
        if (u_s6_eq(op, "-F")) return st.type == VFS_TYPE_REG ? 0 : 1;
        return 2;
}

/** @brief Evaluate string equality or unsigned numeric comparisons and return TEST status. */
static int
util_test_binary(const kword_t *left, const kword_t *op, const kword_t *right)
{
        unsigned int l;
        unsigned int r;

        if (u_s6_eq(op, "=") || u_s6_eq(op, "EQ"))
                return util_s6_same(left, right) ? 0 : 1;
        if (u_s6_eq(op, "!=") || u_s6_eq(op, "NE"))
                return util_s6_same(left, right) ? 1 : 0;
        if (util_parse_uint(left, &l) != 0 || util_parse_uint(right, &r) != 0)
                return 2;
        if (u_s6_eq(op, "-EQ")) return l == r ? 0 : 1;
        if (u_s6_eq(op, "-NE")) return l != r ? 0 : 1;
        if (u_s6_eq(op, "-GT")) return l > r ? 0 : 1;
        if (u_s6_eq(op, "-GE")) return l >= r ? 0 : 1;
        if (u_s6_eq(op, "-LT")) return l < r ? 0 : 1;
        if (u_s6_eq(op, "-LE")) return l <= r ? 0 : 1;
        return 2;
}

static int
util_cmd_test(int argc, kword_t **argv, int bracket)
{
        if (bracket) {
                if (argc < 2 || !u_s6_eq(argv[argc - 1], "]"))
                        return 2;
                --argc;
        }
        if (argc == 1) return 1;
        if (argc == 2) return util_s6_len(argv[1]) != 0U ? 0 : 1;
        if (argc == 3) return util_test_unary(argv[1], argv[2]);
        if (argc == 4) return util_test_binary(argv[1], argv[2], argv[3]);
        return 2;
}
#endif

#if UTIL_GROUP == 2
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TAIL
static int
util_cmd_tail(int argc, kword_t **argv, struct u_io *io)
{
        char lines[31][UTIL_SORT_CHARS];
        struct u_text_reader r;
        unsigned int limit;
        unsigned int used;
        unsigned int total;
        unsigned int i;
        int first;
        int rc;

        limit = 10U;
        first = 1;
        if (argc > 1 && util_parse_uint(argv[1], &limit) == 0) {
                if (limit > 31U) limit = 31U;
                first = 2;
        }
        if (argc - first > 1)
                return 2;
        if (argc == first) {
                if (u_text_open_fd(&r, io->in_fd) != 0)
                        return 1;
        } else if (util_open_text_arg(&r, argv[first]) != 0)
                return util_error(io, "TAIL", argv[first]);
        used = 0U;
        total = 0U;
        while ((rc = u_text_getline(&r, lines[total % 31U],
            UTIL_SORT_CHARS)) >= 0) {
                ++total;
                if (used < limit) ++used;
        }
        u_text_close(&r);
        if (rc == U_TEXT_ERROR)
                return 1;
        for (i = 0U; i < used; ++i) {
                unsigned int index = (total - used + i) % 31U;
                if (util_put_line(io->out_fd, lines[index]) != 0)
                        return 1;
        }
        return 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CUT
static int
util_cmd_cut(int argc, kword_t **argv, struct u_io *io)
{
        struct u_text_reader r;
        char line[UTIL_LINE_CHARS];
        unsigned int first;
        unsigned int last;
        unsigned int i;
        int filearg;
        int rc;

        if (argc < 2 || util_parse_uint(argv[1], &first) != 0 || first == 0U)
                return 2;
        last = first;
        filearg = 2;
        if (argc > 2 && util_parse_uint(argv[2], &last) == 0)
                filearg = 3;
        if (last < first || argc - filearg > 1)
                return 2;
        if (argc == filearg) {
                if (u_text_open_fd(&r, io->in_fd) != 0)
                        return 1;
        } else if (util_open_text_arg(&r, argv[filearg]) != 0)
                return util_error(io, "CUT", argv[filearg]);
        while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0) {
                for (i = first - 1U; i < last && line[i] != 0; ++i)
                        if (u_putc(io->out_fd, line[i]) != 0) {
                                u_text_close(&r);
                                return 1;
                        }
                if (u_crlf(io->out_fd) != 0) {
                        u_text_close(&r);
                        return 1;
                }
        }
        u_text_close(&r);
        return rc == U_TEXT_ERROR ? 1 : 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_SORT
/** @brief Copy a string into a positive-capacity sorting buffer with NUL termination. */
static void
util_strcpy(char *dst, const char *src, unsigned int size)
{
        unsigned int i;
        for (i = 0U; i + 1U < size && src[i] != 0; ++i)
                dst[i] = src[i];
        dst[i] = 0;
}

static int
util_cmd_sort(int argc, kword_t **argv, struct u_io *io)
{
        char lines[UTIL_SORT_LINES][UTIL_SORT_CHARS];
        char tmp[UTIL_SORT_CHARS];
        struct u_text_reader r;
        unsigned int used;
        unsigned int i;
        unsigned int j;
        int rc;

        if (argc > 2)
                return 2;
        if (argc == 1) {
                if (u_text_open_fd(&r, io->in_fd) != 0) return 1;
        } else if (util_open_text_arg(&r, argv[1]) != 0)
                return util_error(io, "SORT", argv[1]);
        used = 0U;
        while (used < UTIL_SORT_LINES &&
            (rc = u_text_getline(&r, lines[used], UTIL_SORT_CHARS)) >= 0)
                ++used;
        if (used == UTIL_SORT_LINES && rc >= 0) {
                u_text_close(&r);
                return util_error(io, "SORT: TOO MANY RECORDS", 0);
        }
        u_text_close(&r);
        if (rc == U_TEXT_ERROR) return 1;
        for (i = 1U; i < used; ++i)
                for (j = i; j != 0U && strcmp(lines[j - 1U], lines[j]) > 0;
                    --j) {
                        util_strcpy(tmp, lines[j - 1U], sizeof(tmp));
                        util_strcpy(lines[j - 1U], lines[j], UTIL_SORT_CHARS);
                        util_strcpy(lines[j], tmp, UTIL_SORT_CHARS);
                }
        for (i = 0U; i < used; ++i)
                if (util_put_line(io->out_fd, lines[i]) != 0) return 1;
        return 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DD
/* The kernel rejects offsets with the 36-bit sign bit set. */
static int
dd_offset(unsigned int blocks, unsigned int size, kword_t *offset)
{
        if (blocks > 0377777777777UL / size)
                return -1;
        *offset = (kword_t)blocks * size;
        return 0;
}

static int
util_cmd_dd(int argc, kword_t **argv, struct u_io *io)
{
        kword_t buf[UTIL_WORD_BUF];
        kword_t inbuf[U_PATH_WORDS], outbuf[U_PATH_WORDS];
        kword_t key[2];
        kword_t *arg;
        int sep;
        unsigned int len, first;
        kword_t *inpath;
        kword_t *outpath;
        kword_t copied, skip_offset, seek_offset;

        unsigned int count, ibs, obs, skip, seek, left, output_left;
        int in, out, n, want, failed, notrunc;
        unsigned int ownership, fds;

        inpath = outpath = 0;
        count = skip = seek = 0U;
        ibs = obs = 1U;
        notrunc = 0;
        for (; argc > 1; --argc, ++argv) {
                arg = argv[1];
                len = (unsigned int)(arg[0] & 0777777UL);
                sep = u_s6_find(arg + 1, len, 0U, '=' - 040U);
                if (sep <= 0 || sep > 5 || (unsigned int)sep + 1U >= len)
                        return 2;
                key[0] = (unsigned int)sep;
                u_s6_slice(key + 1, arg + 1, 0U, (unsigned int)sep);
                first = (unsigned int)sep + 1U;
                if (u_s6_eq(key, "IF") || u_s6_eq(key, "OF")) {
                        if (len - first > (U_PATH_WORDS - 1U) * 6U) return 2;
                        {
                                kword_t *dst;
                                if (u_s6_eq(key, "IF")) dst = inpath = inbuf;
                                else dst = outpath = outbuf;
                                dst[0] = len - first;
                                u_s6_slice(dst + 1, arg + 1, first, len - first);
                        }
                } else if (u_s6_eq(key, "COUNT")) {
                        if (dd_parse_uint(arg, &count, first) != 0) return 2;
                } else if (u_s6_eq(key, "BS")) {
                        if (dd_parse_uint(arg, &ibs, first) != 0 || !ibs) return 2;
                        obs = ibs;
                } else if (u_s6_eq(key, "IBS")) {
                        if (dd_parse_uint(arg, &ibs, first) != 0 || !ibs) return 2;
                } else if (u_s6_eq(key, "OBS")) {
                        if (dd_parse_uint(arg, &obs, first) != 0 || !obs) return 2;
                } else if (u_s6_eq(key, "SKIP")) {
                        if (dd_parse_uint(arg, &skip, first) != 0) return 2;
                } else if (u_s6_eq(key, "SEEK")) {
                        if (dd_parse_uint(arg, &seek, first) != 0) return 2;
                } else if (u_s6_eq(arg, "CONV=NOTRUNC")) {
                        notrunc = 1;
                } else return 2;
        }
        if (dd_offset(skip, ibs, &skip_offset) ||
            dd_offset(seek, obs, &seek_offset)) return 2;
        in = inpath == 0 ? io->in_fd : dsys_open(inpath, SYS_O_RDONLY);
        if (in < 0) return util_error(io, "DD", inpath);
        if (skip_offset && u_skip_words(in, skip_offset, buf, UTIL_WORD_BUF)) {
                if (inpath != 0) (void)dsys_close(in);
                return util_error(io, "DD SKIP", inpath);
        }
        out = outpath == 0 ? io->out_fd : dsys_open(outpath,
            SYS_O_WRONLY | SYS_O_CREAT | ((notrunc || seek) ? 0 : SYS_O_TRUNC));
        if (out < 0) {
                if (inpath != 0) (void)dsys_close(in);
                return util_error(io, "DD", outpath);
        }
        /* Descriptors are kernel-allocated indices (0..SYS_RUN_FD_MAX-1).
         * Keep input/output in one pair of halfwords, and the diagnostic
         * descriptor with ownership in another.  This frees accumulators
         * for the full-width block counters and the copied-word tally. */
        ownership = ((unsigned int)io->err_fd << 18U) |
            (inpath ? 1U : 0U) | (outpath ? 2U : 0U);
        fds = ((unsigned int)in << 18U) | (unsigned int)out;
        copied = 0UL;
        if (seek_offset && dsys_seek(out, seek_offset, SYS_SEEK_SET) != seek_offset)
                goto error;
        /* Short reads consume only part of a block. COUNT zero is unlimited. */
        output_left = obs;
        do {
                left = ibs;
                do {
                        want = (int)UTIL_WORD_BUF;
                        if (left < UTIL_WORD_BUF) want = (int)left;
                        if ((unsigned int)want > output_left)
                                want = (int)output_left;
                        n = dsys_read_words((int)(fds >> 18U), buf, want);
                        if (n < 0 || n > want) goto error;
                        if (!n) goto done;
                        want = (int)u_write_words_count((int)(fds & 0777777U),
                            buf, (unsigned int)n);
                        copied += want;
                        if (want != n) goto error;
                        left -= (unsigned int)n;
                        output_left -= (unsigned int)n;
                        if (!output_left) output_left = obs;
                } while (left);
        } while (!count || --count);
done:
        failed = 0;
        goto close_files;
error:
        failed = 1;
close_files:
        if ((ownership & 1U) && dsys_close((int)(fds >> 18U)) != 0)
                failed = 1;
        if ((ownership & 2U) && dsys_close((int)(fds & 0777777U)) != 0)
                failed = 1;
        if (u_put_uint((int)(ownership >> 18U), copied) != 0 ||
            u_puts((int)(ownership >> 18U), " WORDS COPIED") != 0 ||
            u_crlf((int)(ownership >> 18U)) != 0) failed = 1;
        return failed ? 1 : 0;
}
#endif
#endif

#if UTIL_GROUP == 3
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_MAN || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HELP || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_APROPOS
static int
util_not_available(struct u_io *io, const char *what)
{
        return u_puts(io->err_fd, what) != 0 ||
            u_puts(io->err_fd, " NOT AVAILABLE") != 0 ||
            u_crlf(io->err_fd) != 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_MAN
/** @brief Render a selected topic from the installed manual bundle, reporting unavailable topics. */
static int
util_render_manual(const kword_t *topic, struct u_io *io)
{
        if (sixmd_render_topic("/SYSTEM/MANUAL/PAGES", topic,
            io->out_fd, 0) == 0)
                return 0;
        (void)util_not_available(io, "MANUAL");
        return 1;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HELP
/** @brief Render the short-help sections of an installed manual topic. */
static int
util_render_help(const kword_t *topic, struct u_io *io)
{
        int rc;

        rc = sixmd_render_topic("/SYSTEM/MANUAL/PAGES", topic, io->out_fd, 1);
        if (rc == 0)
                return 0;
        if (rc == 2) {
                (void)util_not_available(io, "HELP");
                return 1;
        }
        (void)util_not_available(io, "HELP");
        return 1;
}

/** @brief Stream an indented topic index from the supplied path. */
static int
util_manual_topics_path(const char *path, struct u_io *io)
{
        struct u_text_reader r;
        char line[UTIL_LINE_CHARS];
        int rc;

        if (u_text_open(&r, path) != 0)
                return -1;
        while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0)
                if (u_puts(io->out_fd, "  ") != 0 ||
                    u_puts(io->out_fd, line) != 0 ||
                    u_crlf(io->out_fd) != 0) {
                        u_text_close(&r);
                        return 1;
                }
        u_text_close(&r);
        return rc == U_TEXT_ERROR ? 1 : 0;
}

/** @brief Display the installed manual topic index or report that help is unavailable. */
static int
util_manual_topics(struct u_io *io)
{
        int rc;

        if (u_puts(io->out_fd, "MANUAL TOPICS") != 0 || u_crlf(io->out_fd) != 0)
                return 1;
        rc = util_manual_topics_path("/SYSTEM/MANUAL/INDEX", io);
        if (rc != 0) {
                (void)util_not_available(io, "HELP");
                return 1;
        }
        return 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_MAN
static int
util_cmd_man(int argc, kword_t **argv, struct u_io *io)
{
        if (argc != 2)
                return 2;
        return util_render_manual(argv[1], io);
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HELP
static int
util_cmd_help(int argc, kword_t **argv, struct u_io *io)
{
        if (argc == 1)
                return util_manual_topics(io);
        if (argc == 2)
                return util_render_help(argv[1], io);
        return 2;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_APROPOS
/** @brief Print index records containing the requested text and set the match indicator. */
static int
util_apropos_path(const char *path, const char *needle, struct u_io *io,
        int *foundp)
{
        struct u_text_reader r;
        char line[UTIL_LINE_CHARS];
        int rc;

        if (u_text_open(&r, path) != 0)
                return -1;
        while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0)
                if (util_contains(line, needle)) {
                        *foundp = 1;
                        if (util_put_line(io->out_fd, line) != 0) {
                                u_text_close(&r);
                                return 2;
                        }
                }
        u_text_close(&r);
        return rc == U_TEXT_ERROR ? 2 : 0;
}

static int
util_cmd_apropos(int argc, kword_t **argv, struct u_io *io)
{
        char needle[U_ARG_WORDS * 6U];
        int rc;
        int found;

        if (argc != 2 || util_s6_text(argv[1], needle, sizeof(needle)) != 0)
                return 2;
        found = 0;
        rc = util_apropos_path("/SYSTEM/MANUAL/INDEX", needle, io, &found);
        if (rc != 0) {
                (void)util_not_available(io, "APROPOS");
                return 1;
        }
        return found ? 0 : 1;
}
#endif
#endif

#if UTIL_GROUP == 2
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_STRINGS
static int
util_cmd_strings(int argc, kword_t **argv, struct u_io *io)
{
        struct u_text_reader r;
        char line[UTIL_LINE_CHARS];
        int a;
        int rc;

        if (argc < 2)
                return 2;
        for (a = 1; a < argc; ++a) {
                if (util_open_text_arg(&r, argv[a]) != 0)
                        return util_error(io, "STRINGS", argv[a]);
                while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0) {
                        unsigned int i;
                        unsigned int start;

                        start = 0U;
                        for (i = 0U;; ++i) {
                                int printable = line[i] >= 040 && line[i] <= 0176;
                                if (printable) continue;
                                if (i - start >= 4U) {
                                        unsigned int j;
                                        for (j = start; j < i; ++j)
                                                if (u_putc(io->out_fd, line[j]) != 0) {
                                                        u_text_close(&r);
                                                        return 1;
                                                }
                                        if (u_crlf(io->out_fd) != 0) {
                                                u_text_close(&r);
                                                return 1;
                                        }
                                }
                                if (line[i] == 0) break;
                                start = i + 1U;
                        }
                }
                u_text_close(&r);
                if (rc == U_TEXT_ERROR) return 1;
        }
        return 0;
}
#endif
#endif

#if UTIL_GROUP == 3
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TREE || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_FIND || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DU
static int
util_append_name(kword_t *dst, unsigned int words, const kword_t *base,
    const struct vfs_dirent *ent)
{
        char text[U_PATH_WORDS * 6U];
        unsigned int used;
        unsigned int i;
        kword_t name[U_PATH_WORDS];

        if (util_s6_text(base, text, sizeof(text)) != 0 ||
            u_s6_from_dirent(name, U_PATH_WORDS, ent) != 0)
                return -1;
        used = 0U;
        while (text[used] != 0) ++used;
        if (used == 0U || text[used - 1U] != '/') {
                if (used + 1U >= sizeof(text)) return -1;
                text[used++] = '/';
        }
        for (i = 0U; i < util_s6_len(name); ++i) {
                if (used + 1U >= sizeof(text)) return -1;
                text[used++] = (char)util_s6_ch(name, i);
        }
        text[used] = 0;
        return u_s6_pack(dst, words, text);
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TREE || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_FIND
static int
util_walk(const kword_t *path, unsigned int depth, int tree, struct u_io *io)
{
        struct vfs_stat st;
        struct vfs_dirent ent;
        kword_t child[U_PATH_WORDS];
        int fd;
        int rc;
        unsigned int i;

        if (dsys_stat((kword_t *)path, &st) != 0)
                return 1;
        if (tree)
                for (i = 0U; i < depth; ++i)
                        if (u_puts(io->out_fd, "  ") != 0) return 1;
        if (u_put_s6(io->out_fd, path) != 0 || u_crlf(io->out_fd) != 0)
                return 1;
        if (st.type != VFS_TYPE_DIR || depth >= 4U)
                return 0;
        fd = dsys_open((kword_t *)path, SYS_O_RDONLY);
        if (fd < 0) return 1;
        while ((rc = dsys_dirread(fd, &ent)) > 0) {
                kword_t name[U_PATH_WORDS];
                if (u_s6_from_dirent(name, U_PATH_WORDS, &ent) != 0) continue;
                if (u_s6_eq(name, ".") || u_s6_eq(name, "..")) continue;
                if (util_append_name(child, U_PATH_WORDS, path, &ent) != 0 ||
                    util_walk(child, depth + 1U, tree, io) != 0) {
                        (void)dsys_close(fd);
                        return 1;
                }
        }
        (void)dsys_close(fd);
        return rc < 0 ? 1 : 0;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DU
#define UTIL_DU_MAX_DEPTH 12U

/** @brief Traverse a bounded directory depth, avoiding dot entries, and sum and report native word lengths. */
static int
util_du_walk(const kword_t *path, unsigned int depth, kword_t *totalp,
    struct u_io *io)
{
        struct vfs_stat st;
        struct vfs_dirent ent;
        kword_t child[U_PATH_WORDS];
        kword_t total;
        kword_t child_total;
        int fd;
        int rc;

        if (dsys_stat((kword_t *)path, &st) != 0)
                return 1;
        total = st.size_words;
        if (st.type == VFS_TYPE_DIR && depth < UTIL_DU_MAX_DEPTH) {
                fd = dsys_open((kword_t *)path, SYS_O_RDONLY);
                if (fd < 0)
                        return 1;
                rc = 0;
                while ((rc = dsys_dirread(fd, &ent)) > 0) {
                        kword_t name[U_PATH_WORDS];
                        if (u_s6_from_dirent(name, U_PATH_WORDS, &ent) != 0)
                                continue;
                        if (u_s6_eq(name, ".") || u_s6_eq(name, ".."))
                                continue;
                        if (util_append_name(child, U_PATH_WORDS, path,
                            &ent) != 0 || util_du_walk(child, depth + 1U,
                            &child_total, io) != 0) {
                                (void)dsys_close(fd);
                                return 1;
                        }
                        total += child_total;
                }
                if (dsys_close(fd) != 0 || rc < 0)
                        return 1;
        }
        if (u_put_uint(io->out_fd, total) != 0 ||
            u_putc(io->out_fd, ' ') != 0 ||
            u_put_s6(io->out_fd, path) != 0 ||
            u_crlf(io->out_fd) != 0)
                return 1;
        *totalp = total;
        return 0;
}

static int
util_cmd_du(int argc, kword_t **argv, struct u_io *io)
{
        kword_t cwd[U_PATH_WORDS];
        kword_t total;
        int a;
        int rc;

        if (argc == 1) {
                if (dsys_getcwd(cwd, U_PATH_WORDS) != 0)
                        return 1;
                return util_du_walk(cwd, 0U, &total, io);
        }
        rc = 0;
        for (a = 1; a < argc; ++a)
                if (util_du_walk(argv[a], 0U, &total, io) != 0)
                        rc = 1;
        return rc;
}
#endif

#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TREE || \
    DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_FIND
static int
util_cmd_tree_find(int argc, kword_t **argv, struct u_io *io, int tree)
{
        kword_t dot[U_PATH_WORDS];
        int a;
        int rc;

        if (argc == 1) {
                if (u_s6_pack(dot, U_PATH_WORDS, ".") != 0) return 1;
                return util_walk(dot, 0U, tree, io);
        }
        rc = 0;
        for (a = 1; a < argc; ++a)
                if (util_walk(argv[a], 0U, tree, io) != 0)
                        rc = 1;
        return rc;
}
#endif
#endif

#if UTIL_GROUP == 1 && DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CAL
/** @brief Test the Gregorian leap-year rule for a calendar year. */
static int
util_leap(unsigned int year)
{
        return year % 4U == 0U && (year % 100U != 0U || year % 400U == 0U);
}

/** @brief Return the length of a valid month, including the Gregorian leap day. */
static unsigned int
util_month_days(unsigned int month, unsigned int year)
{
        static const unsigned int days[12] = {
                31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U
        };
        if (month == 2U && util_leap(year)) return 29U;
        return days[month - 1U];
}

/** @brief Compute the Gregorian weekday with Sunday numbered zero. */
static unsigned int
util_weekday(unsigned int year, unsigned int month, unsigned int day)
{
        unsigned int y;
        unsigned int m;
        unsigned int k;
        unsigned int j;
        unsigned int h;

        y = year;
        m = month;
        if (m < 3U) {
                m += 12U;
                --y;
        }
        k = y % 100U;
        j = y / 100U;
        h = (day + (13U * (m + 1U)) / 5U + k + k / 4U +
            j / 4U + 5U * j) % 7U;
        return (h + 6U) % 7U;
}

static int
util_cmd_cal(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int month;
        unsigned int year;
        unsigned int day;
        unsigned int col;

        month = 1U;
        year = 1970U;
        if (argc == 2) {
                if (util_parse_uint(argv[1], &year) != 0) return 2;
        } else if (argc == 3) {
                if (util_parse_uint(argv[1], &month) != 0 ||
                    util_parse_uint(argv[2], &year) != 0) return 2;
        } else if (argc != 1) return 2;
        if (month < 1U || month > 12U || year < 1U) return 2;
        if (u_put_uint(io->out_fd, month) != 0 || u_putc(io->out_fd, ' ') != 0 ||
            u_put_uint(io->out_fd, year) != 0 || u_crlf(io->out_fd) != 0 ||
            util_put_line(io->out_fd, "SU MO TU WE TH FR SA") != 0) return 1;
        col = util_weekday(year, month, 1U);
        for (day = 0U; day < col; ++day)
                if (u_puts(io->out_fd, "   ") != 0) return 1;
        for (day = 1U; day <= util_month_days(month, year); ++day) {
                if (day < 10U && u_putc(io->out_fd, ' ') != 0) return 1;
                if (u_put_uint(io->out_fd, day) != 0) return 1;
                ++col;
                if (col == 7U) {
                        col = 0U;
                        if (u_crlf(io->out_fd) != 0) return 1;
                } else if (u_putc(io->out_fd, ' ') != 0) return 1;
        }
        return col == 0U ? 0 : u_crlf(io->out_fd) != 0;
}
#endif


int
UTILITY_PROGRAM_ENTRY(DAIMOS_UTILITY_TOKEN)(int argc, kword_t **argv,
    kword_t **envp, struct u_io *io)
{
        if (argc <= 0 || argv == 0 || io == 0)
                return 1;
#if DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TRUE
        (void)envp;
        return 0;
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_FALSE
        (void)envp;
        return 1;
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CHECK
        (void)envp;
        return util_cmd_check(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BASENAME
        (void)envp;
        return util_cmd_basename(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DIRNAME
        (void)envp;
        return util_cmd_dirname(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_ENV
        return util_cmd_env(argc, argv, envp, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WHICH
        (void)envp;
        return util_cmd_which(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_EXPR
        (void)envp;
        return util_cmd_expr(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BC
        (void)envp;
        return util_cmd_bc(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEST
        (void)envp;
        return util_cmd_test(argc, argv, 0);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_BRACKET
        (void)envp;
        return util_cmd_test(argc, argv, 1);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CAL
        (void)envp;
        return util_cmd_cal(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CMP
        (void)envp;
        return u_cmp(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HEAD
        (void)envp;
        return util_cmd_head(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_GREP
        (void)envp;
        return util_cmd_grep(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_WC
        (void)envp;
        return util_cmd_wc(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TEE
        (void)envp;
        return util_cmd_tee(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TAIL
        (void)envp;
        return util_cmd_tail(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_CUT
        (void)envp;
        return util_cmd_cut(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_SORT
        (void)envp;
        return util_cmd_sort(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DD
        (void)envp;
        return util_cmd_dd(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_STRINGS
        (void)envp;
        return util_cmd_strings(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_MAN
        (void)envp;
        return util_cmd_man(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_HELP
        (void)envp;
        return util_cmd_help(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_APROPOS
        (void)envp;
        return util_cmd_apropos(argc, argv, io);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_TREE
        (void)envp;
        return util_cmd_tree_find(argc, argv, io, 1);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_FIND
        (void)envp;
        return util_cmd_tree_find(argc, argv, io, 0);
#elif DAIMOS_UTILITY_PROGRAM == UTILITY_PROGRAM_DU
        (void)envp;
        return util_cmd_du(argc, argv, io);
#else
        (void)envp;
        return 2;
#endif
}
