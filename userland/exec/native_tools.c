/* Small native utilities. Each selection is a separate ordinary executable.
 * Packed SIXBIT is retained throughout; no heap or temporary files.
 * Bounds and numeric formats follow the former ASM sources and SIXMD pages.
 */
#include "text.h"
#include "native_tools.h"

#define WORD_MASK 0777777777777UL
#define HALF_MASK 0777777UL
#define RECORD_WORDS 20U
#define RECORD_CHARS (RECORD_WORDS * 6U)

#if NATIVE_TOOL == NATIVE_TR || NATIVE_TOOL == NATIVE_REV
/** @brief Extract a raw SIXBIT character at an index in a packed payload. */
static unsigned int
digit(const kword_t *p, unsigned int i)
{
        return (unsigned int)((p[i / 6U] >> (30U - i % 6U * 6U)) & 077UL);
}

#endif

#if NATIVE_TOOL == NATIVE_TR || NATIVE_TOOL == NATIVE_REV || \
    NATIVE_TOOL == NATIVE_ASCII2SIX
static void
set_digit(kword_t *p, unsigned int i, unsigned int value)
{
        unsigned int shift;
        kword_t mask;

        shift = 30U - i % 6U * 6U;
        mask = 077UL << shift;
        p[i / 6U] = (p[i / 6U] & (WORD_MASK ^ mask)) |
            ((kword_t)value << shift);
}
#endif

#if NATIVE_TOOL == NATIVE_SLEEP || NATIVE_TOOL == NATIVE_FACTOR || \
    NATIVE_TOOL == NATIVE_PRIME || NATIVE_TOOL == NATIVE_BENCH || \
    NATIVE_TOOL == NATIVE_RAND || NATIVE_TOOL == NATIVE_SEQ || \
    NATIVE_TOOL == NATIVE_MKFIFO
#include "s6-number.h"
#define number_from u_s6_number
#define number(s,r,m,v) number_from((s),(r),(m),(v),0U)
#endif

#if NATIVE_TOOL == NATIVE_SEQ
#define SEQ_BIAS 0400000000000UL

/* Represent signed values by their unsigned offset from the minimum.
 * Distances across zero then fit one word, without signed overflow. */
static int
seq_number(const kword_t *s, kword_t *value)
{
        unsigned int first, ch;
        int negative;
        kword_t magnitude;

        if ((s[0] & HALF_MASK) == 0UL)
                return 1;
        ch = (unsigned int)((s[1] >> 30U) & 077UL);
        negative = ch == ('-' - 040);
        first = negative || ch == ('+' - 040) ? 1U : 0U;
        if (number_from(s, 10U, negative ? SEQ_BIAS : SEQ_BIAS - 1UL,
            &magnitude, first))
                return 1;
        *value = negative ? SEQ_BIAS - magnitude : SEQ_BIAS + magnitude;
        return 0;
}

/** @brief Write a signed sequence value represented internally as an unsigned biased word. */
static int
seq_put(kword_t value)
{
        if (value < SEQ_BIAS)
                return u_putc(1, '-') || u_put_uint(1, SEQ_BIAS - value);
        return u_put_uint(1, value - SEQ_BIAS);
}
#endif

#if NATIVE_TOOL == NATIVE_BENCH || NATIVE_TOOL == NATIVE_CPUSPEED || \
    NATIVE_TOOL == NATIVE_RAND
/* TIME36 has one-second resolution. Modulo-day subtraction handles midnight. */
static int
ticks(kword_t *value)
{
        kword_t t;

        t = dsys_gettime();
        if ((long)t < 0)
                return 1;
        *value = ((((t >> 12U) & 037UL) * 60UL +
            ((t >> 6U) & 077UL)) * 60UL + (t & 077UL)) * 60UL;
        return 0;
}
#endif

#if NATIVE_TOOL == NATIVE_TR || NATIVE_TOOL == NATIVE_UNIQ || \
    NATIVE_TOOL == NATIVE_REV || NATIVE_TOOL == NATIVE_SIX2ASCII
static int
records(int argc, kword_t **argv)
{
        kword_t line[RECORD_WORDS + 1U];
#if NATIVE_TOOL == NATIVE_UNIQ
        kword_t previous[RECORD_WORDS];
        int have, previous_len, same;
#endif
#if NATIVE_TOOL == NATIVE_TR
        unsigned int map[64], from, to, j;
#endif
        unsigned int words;
#if NATIVE_TOOL != NATIVE_SIX2ASCII
        unsigned int i;
#endif
        int len;

        (void)argc;
        (void)argv;
#if NATIVE_TOOL == NATIVE_TR
        if (argc != 3)
                return 1;
        for (i = 0U; i < 64U; ++i)
                map[i] = i;
        from = (unsigned int)(argv[1][0] & HALF_MASK);
        to = (unsigned int)(argv[2][0] & HALF_MASK);
        /* First occurrence wins, even if its position has no destination. */
        for (i = 0U; i < from; ++i) {
                for (j = 0U; j < i; ++j)
                        if (digit(argv[1] + 1, j) == digit(argv[1] + 1, i))
                                break;
                if (j == i && i < to)
                        map[digit(argv[1] + 1, i)] = digit(argv[2] + 1, i);
        }
#endif
#if NATIVE_TOOL == NATIVE_UNIQ
        have = 0;
        previous_len = 0;
#endif
        for (;;) {
                len = u_text_getpacked_fd(0, line + 1, RECORD_WORDS);
                if (len == U_TEXT_EOF)
                        return 0;
                if (len < 0)
                        return 1;
                words = ((unsigned int)len + 5U) / 6U;
                /* Ignore input padding when comparing records. */
                if (len % 6 != 0)
                        line[words] &= WORD_MASK << (36U - (len % 6) * 6U);
#if NATIVE_TOOL == NATIVE_UNIQ
                same = have && len == previous_len;
                for (i = 0U; i < words; ++i) {
                        if (same && line[i + 1U] != previous[i])
                                same = 0;
                        previous[i] = line[i + 1U];
                }
                previous_len = len;
                have = 1;
                if (same)
                        continue;
#elif NATIVE_TOOL == NATIVE_REV
                for (i = 0U; i < (unsigned int)len / 2U; ++i) {
                        unsigned int a, b;
                        a = digit(line + 1, i);
                        b = digit(line + 1, (unsigned int)len - i - 1U);
                        set_digit(line + 1, i, b);
                        set_digit(line + 1, (unsigned int)len - i - 1U, a);
                }
#elif NATIVE_TOOL == NATIVE_TR
                for (i = 0U; i < (unsigned int)len; ++i)
                        set_digit(line + 1, i, map[digit(line + 1, i)]);
#endif
#if NATIVE_TOOL == NATIVE_SIX2ASCII
                line[0] = (kword_t)len;
                if (u_put_s6(1, line) || u_crlf(1))
                        return 1;
#else
                line[0] = (1UL << 30U) | (kword_t)len;
                if (u_write_words_all(1, line, words + 1U))
                        return 1;
#endif
        }
}
#endif

#if NATIVE_TOOL == NATIVE_ASCII2SIX
/** @brief Convert character input to bounded SIXBIT text records using the legacy character mapping. */
static int
convert(void)
{
        kword_t line[RECORD_WORDS + 1U];
        unsigned int len, i;
        int ch;

        len = 0U;
        for (i = 0U; i <= RECORD_WORDS; ++i)
                line[i] = 0;
        for (;;) {
                ch = dsys_readchar(0);
                if (ch == -1)
                        return 1;
                if (ch < 0 && ch != -2)
                        return 1;
                if (ch == -2 || (ch & 0177) == '\n') {
                        if (ch == -2 && len == 0U)
                                return 0;
                        line[0] = (1UL << 30U) | len;
                        if (u_write_words_all(1, line, 1U + (len + 5U) / 6U))
                                return 1;
                        if (ch == -2)
                                return 0;
                        len = 0U;
                        for (i = 1U; i <= RECORD_WORDS; ++i)
                                line[i] = 0;
                } else if ((ch & 0177) != '\r' && len < RECORD_CHARS) {
                        /* Legacy conversion takes low seven bits, then low six
                         * bits after subtracting SPACE. It does not case-fold. */
                        set_digit(line + 1, len++, (unsigned int)(ch - 040) & 077U);
                }
        }
}
#endif

#if NATIVE_TOOL == NATIVE_OD || NATIVE_TOOL == NATIVE_DIS || \
    NATIVE_TOOL == NATIVE_SUM || NATIVE_TOOL == NATIVE_DXRINFO
static int
word_file(int argc, kword_t **argv)
{
        kword_t buf[16];
#if NATIVE_TOOL != NATIVE_DXRINFO
        kword_t w;
#if NATIVE_TOOL == NATIVE_SUM
        kword_t sum;
#else
        kword_t offset;
#endif
#endif
        unsigned int i;
        int fd, n, rc;

#if NATIVE_TOOL == NATIVE_DXRINFO
        if (argc != 2)
                return 1;
#endif
        fd = argc > 1 ? dsys_open(argv[1], SYS_O_RDONLY) : 0;
        if (fd < 0)
                return 1;
        rc = 0;
#if NATIVE_TOOL == NATIVE_DXRINFO
        for (i = 0U; i < 3U;) {
                n = dsys_read_words(fd, buf + i, 3U - i);
                if (n <= 0 || (unsigned int)n > 3U - i) {
                        rc = 1;
                        break;
                }
                i += (unsigned int)n;
        }
        if (!rc && ((buf[0] >> 18U) != 0447062UL ||
            (buf[2] >> 18U) > (buf[1] >> 18U) ||
            !(buf[2] & HALF_MASK) || (buf[2] & HALF_MASK) > 1024UL))
                rc = 1;
        if (!rc)
                rc = u_puts(1, "ENTRY ") || u_put_octal(1, buf[0] & HALF_MASK, 6U) || u_crlf(1) ||
                    u_puts(1, "IMAGE ") || u_put_octal(1, buf[1] >> 18U, 6U) || u_crlf(1) ||
                    u_puts(1, "BSS   ") || u_put_octal(1, buf[1] & 077777UL, 6U) || u_crlf(1) ||
                    u_puts(1, "TEXT  ") || u_put_octal(1, buf[2] >> 18U, 6U) || u_crlf(1) ||
                    u_puts(1, "STACK ") || u_put_octal(1, buf[2] & HALF_MASK, 6U) || u_crlf(1) ||
                    u_puts(1, "RELOC ") || u_put_octal(1, ((buf[1] >> 18U) + 35UL) / 36UL, 6U) || u_crlf(1);
#else
#if NATIVE_TOOL == NATIVE_SUM
        sum = 0;
#else
        offset = 0;
#endif
        while (!rc && (n = dsys_read_words(fd, buf, 16U)) > 0) {
                if (n > 16) {
                        rc = 1;
                        break;
                }
                for (i = 0U; i < (unsigned int)n && !rc; ++i) {
                        w = buf[i] & WORD_MASK;
#if NATIVE_TOOL == NATIVE_SUM
                        sum = (sum + w) & WORD_MASK;
#else
                        rc = u_put_octal(1, offset & HALF_MASK, 6U) ||
                            u_putc(1, ' ') || u_put_octal(1, w, 12U);
#if NATIVE_TOOL == NATIVE_DIS
                        if (!rc)
                                rc = u_putc(1, ' ') || u_put_octal(1, (w >> 27U) & 0777UL, 6U) ||
                                    u_putc(1, ' ') || u_put_octal(1, (w >> 23U) & 017UL, 6U) ||
                                    u_putc(1, ' ') || u_put_octal(1, (w >> 22U) & 1UL, 6U) ||
                                    u_putc(1, ' ') || u_put_octal(1, (w >> 18U) & 017UL, 6U) ||
                                    u_putc(1, ' ') || u_put_octal(1, w & HALF_MASK, 6U);
#endif
                        if (!rc)
                                rc = u_crlf(1);
#endif
#if NATIVE_TOOL != NATIVE_SUM
                        ++offset;
#endif
                }
        }
        if (!rc && n < 0)
                rc = 1;
#if NATIVE_TOOL == NATIVE_SUM
        if (!rc)
                rc = u_put_octal(1, sum, 12U) || u_crlf(1);
#endif
#endif
        if (argc > 1 && dsys_close(fd) != 0)
                rc = 1;
        return rc;
}
#endif

/** @brief Dispatch the build-selected native utility, validating its operands and returning command status. */
static int
run(int argc, kword_t **argv)
{
#if NATIVE_TOOL == NATIVE_ID
        int uid, gid;

        (void)argv;
        if (argc != 1)
                return 2;
        uid = dsys_procctl(SYS_PROCCTL_GETUID, 0U);
        gid = dsys_procctl(SYS_PROCCTL_GETGID, 0U);
        if (uid < 0 || gid < 0)
                return 1;
        return u_puts(1, "UID=") || u_put_uint(1, (kword_t)uid) ||
            u_puts(1, " GID=") || u_put_uint(1, (kword_t)gid) || u_crlf(1);
#elif NATIVE_TOOL == NATIVE_TTY
        int tty;

        (void)argv;
        if (argc != 1)
                return 2;
        tty = dsys_procctl(SYS_PROCCTL_GETTTY, 0U);
        if (tty < 0)
                return 1;
        if (!SYS_TTY_IS_ATTACHED(tty)) {
                (void)u_puts(1, "NO CONTROLLING TTY");
                (void)u_crlf(1);
                return 1;
        }
        return u_puts(1, "TTY ") || u_put_uint(1, SYS_TTY_ID(tty)) ||
            u_crlf(1);
#elif NATIVE_TOOL == NATIVE_SEQ
        kword_t first, step, last, distance;
        int descending;

        first = SEQ_BIAS + 1UL;
        step = SEQ_BIAS + 1UL;
        if (argc < 2 || argc > 4 ||
            seq_number(argv[argc - 1], &last) ||
            (argc >= 3 && seq_number(argv[1], &first)) ||
            (argc == 4 && seq_number(argv[2], &step)) ||
            step == SEQ_BIAS)
                return 2;
        descending = step < SEQ_BIAS;
        step = descending ? SEQ_BIAS - step : step - SEQ_BIAS;
        while (descending ? first >= last : first <= last) {
                if (seq_put(first) || u_crlf(1))
                        return 1;
                distance = descending ? first - last : last - first;
                if (step > distance)
                        break;
                first = descending ? first - step : first + step;
        }
        return 0;
#elif NATIVE_TOOL == NATIVE_MKFIFO
        kword_t mode;
        int i, rc;

        mode = 0666UL;
        i = 1;
        if (argc > 1 && u_s6_eq(argv[1], "-M")) {
                if (argc < 4 || number(argv[2], 8U, 0777UL, &mode))
                        return 2;
                i = 3;
        }
        if (i < argc && u_s6_eq(argv[i], "--"))
                ++i;
        else if (i < argc && argv[i][0] != 0UL &&
            ((argv[i][1] >> 30U) & 077UL) == ('-' - 040))
                return 2;
        if (i == argc)
                return 2;
        rc = 0;
        for (; i < argc; ++i) {
                if (dsys_mkfifo(argv[i], (unsigned int)mode) != 0) {
                        (void)u_puts(2, "?MKFIFO ");
                        (void)u_put_s6(2, argv[i]);
                        (void)u_crlf(2);
                        rc = 1;
                }
        }
        return rc;
#elif NATIVE_TOOL == NATIVE_LN
        if (argc != 4 || !u_s6_eq(argv[1], "-S"))
                return 2;
        return dsys_symlink(argv[2], argv[3]) == 0 ? 0 : 1;
#elif NATIVE_TOOL == NATIVE_TR || NATIVE_TOOL == NATIVE_UNIQ || \
    NATIVE_TOOL == NATIVE_REV || NATIVE_TOOL == NATIVE_SIX2ASCII
        return records(argc, argv);
#elif NATIVE_TOOL == NATIVE_ASCII2SIX
        (void)argc;
        (void)argv;
        return convert();
#elif NATIVE_TOOL == NATIVE_OD || NATIVE_TOOL == NATIVE_DIS || \
    NATIVE_TOOL == NATIVE_SUM || NATIVE_TOOL == NATIVE_DXRINFO
        return word_file(argc, argv);
#elif NATIVE_TOOL == NATIVE_ARGS
        int i;
        for (i = 0; i < argc; ++i)
                if (u_put_uint(1, (kword_t)i) || u_puts(1, ": ") ||
                    u_put_s6(1, argv[i]) || u_crlf(1))
                        return 1;
        return 0;
#elif NATIVE_TOOL == NATIVE_YES
        for (;;)
                if ((argc > 1 ? u_put_s6(1, argv[1]) : u_putc(1, 'Y')) || u_crlf(1))
                        return 1;
#elif NATIVE_TOOL == NATIVE_SLEEP
        kword_t seconds;
        if (argc != 2 || number(argv[1], 10U, SYS_SLEEP_TICKS_MAX / 60U, &seconds))
                return 1;
        return dsys_sleep((unsigned int)(seconds * 60UL)) < 0 ? 1 : 0;
#elif NATIVE_TOOL == NATIVE_PRIME || NATIVE_TOOL == NATIVE_FACTOR
        kword_t n, d;
        int first;
        if (argc != 2 || number(argv[1], 10U, HALF_MASK, &n))
                return NATIVE_TOOL == NATIVE_PRIME ? 2 : 1;
#if NATIVE_TOOL == NATIVE_PRIME
        for (d = 2; d * d <= n; ++d)
                if (n % d == 0)
                        break;
        first = n >= 2 && d * d > n;
        if (u_puts(1, first ? "PRIME" : "COMPOSITE") || u_crlf(1))
                return 1;
        return first ? 0 : 1;
#else
        first = 1;
        for (d = 2; d * d <= n; ++d) {
                while (n % d == 0) {
                        if ((!first && u_putc(1, ' ')) || u_put_uint(1, d))
                                return 1;
                        first = 0;
                        n /= d;
                }
        }
        if (first || n > 1) {
                if ((!first && u_putc(1, ' ')) || u_put_uint(1, n))
                        return 1;
        }
        return u_crlf(1);
#endif
#elif NATIVE_TOOL == NATIVE_RAND
        kword_t state, count;
        if (ticks(&state))
                state = 1;
        count = 1;
        if ((argc > 1 && number(argv[1], 8U, WORD_MASK, &state)) ||
            (argc > 2 && number(argv[2], 10U, 0377777777777UL, &count)))
                return 1;
        while (count-- != 0) {
                state = (state * 040715UL + 1UL) & WORD_MASK;
                if (u_put_octal(1, state, 12U) || u_crlf(1))
                        return 1;
        }
        return 0;
#elif NATIVE_TOOL == NATIVE_CRC
        unsigned int crc, i;
        int ch;
        (void)argc;
        (void)argv;
        crc = 0177777U;
        while ((ch = dsys_readchar(0)) >= 0) {
                crc ^= (unsigned int)(ch & 0377) << 8U;
                for (i = 0U; i < 8U; ++i)
                        crc = ((crc << 1U) ^ ((crc & 0100000U) ? 010041U : 0U)) & 0177777U;
        }
        if (ch != -2)
                return 1;
        return u_put_octal(1, (kword_t)crc, 6U) || u_crlf(1);
#elif NATIVE_TOOL == NATIVE_BENCH || NATIVE_TOOL == NATIVE_CPUSPEED
        kword_t start, now, elapsed, count;
        volatile kword_t work;
        if (ticks(&start))
                return 1;
        work = 0;
#if NATIVE_TOOL == NATIVE_BENCH
        count = 100000UL;
        if (argc > 1 && number(argv[1], 10U, 0377777777777UL, &count))
                return 1;
        for (now = 0; now < count; ++now)
                ++work;
        if (ticks(&now))
                return 1;
        elapsed = (now + 5184000UL - start) % 5184000UL;
        return u_put_uint(1, count) || u_putc(1, ' ') || u_put_uint(1, elapsed) || u_crlf(1);
#else
        (void)argc;
        (void)argv;
        do {
                for (count = 0; count < 1000UL; ++count)
                        ++work;
                if (ticks(&now))
                        return 1;
                elapsed = (now + 5184000UL - start) % 5184000UL;
        } while (elapsed < 60UL);
        return u_put_uint(1, work) || u_crlf(1);
#endif
#else
#error Select NATIVE_TOOL
#endif
}

/** @brief Attach the text sink for redirected character-oriented commands and preserve raw record output for converters. */
int
main(int argc, kword_t **argv)
{
        int rc, sink;

        sink = 0;
#if NATIVE_TOOL != NATIVE_TR && NATIVE_TOOL != NATIVE_UNIQ && \
    NATIVE_TOOL != NATIVE_REV && NATIVE_TOOL != NATIVE_ASCII2SIX && \
    NATIVE_TOOL != NATIVE_SIX2ASCII
        sink = dsys_isatty(1) < 0 && u_text_sink_attach(1) == 0;
#endif
        rc = run(argc, argv);
        if (sink && u_text_sink_detach() != 0)
                rc = 1;
        return rc;
}
