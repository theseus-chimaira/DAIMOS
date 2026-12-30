/** @file cmp.c
 * @brief Compare word streams independently of short reads, with optional mismatch listings.
 */
#include "cmp.h"
#include "s6-getflags.h"
#include "stream-words.h"
#include "text.h"

#define CMP_WORD_MAX 0777777777777UL
#define CMP_LIST 1U
#define CMP_SILENT 2U
#define CMP_DIFFER 4U

/* A raw stream may return a short successful read, not necessarily EOF.
 * Retain its unconsumed words independently of the other input. */
static int
cmp_fill(struct u_text_reader *r)
{
        int n;
        if (r->pos != r->used)
                return 1;
        n = dsys_read_words(r->fd, r->words, U_TEXT_READ_WORDS);
        if (n < 0 || n > (int)U_TEXT_READ_WORDS)
                return -1;
        r->pos = 0U;
        r->used = (unsigned int)n;
        return n != 0;
}

/* Only one shared S6REC sink can be attached. Use it around each complete
 * short report, including errors on redirected stderr. No data copying
 * uses the sink; -S does not attach it or emit diagnostic records. */
static int
cmp_report(int fd, const char *label, kword_t pos,
    const kword_t *path, const kword_t *a, const kword_t *b)
{
        int sink, rc;
        sink = dsys_isatty(fd) < 0;
        if (sink && u_text_sink_attach(fd) != 0)
                return 1;
        rc = (label != 0 && u_puts(fd, label) != 0) ||
            (path != 0 ? u_put_s6(fd, path) : u_put_uint(fd, pos)) != 0 ||
            (a != 0 && (u_putc(fd, ' ') != 0 ||
            u_put_octal(fd, *a, 12U) != 0 || u_putc(fd, ' ') != 0 ||
            u_put_octal(fd, *b, 12U) != 0)) || u_crlf(fd) != 0;
        if (sink && u_text_sink_detach() != 0)
                rc = 1;
        return rc;
}

/** @brief Report an input or output failure unless silent comparison was requested. */
static int
cmp_error(struct u_io *io, unsigned int flags, const char *label,
    const kword_t *path)
{
        /* An empty counted path also suppresses the numeric field. */
        static const kword_t empty = 0UL;
        if (!(flags & CMP_SILENT))
                (void)cmp_report(io->err_fd, label, 0UL,
                    path != 0 ? path : &empty, 0, 0);
        return 2;
}

/* Never require seeking: exactly the same skip semantics for pipes.
 * Use the final comparison status convention for all failures. */
static int
cmp_skip(struct u_text_reader *r, kword_t count, struct u_io *io,
    unsigned int flags, const char *eof_label)
{
        int n, got;
        kword_t requested;

        requested = count;
        while (count != 0UL) {
                n = count > U_TEXT_READ_WORDS ? (int)U_TEXT_READ_WORDS :
                    (int)count;
                got = dsys_read_words(r->fd, r->words, (unsigned int)n);
                if (got < 0 || got > n)
                        break;
                if (got == 0) {
                        if ((flags & CMP_SILENT) ||
                            cmp_report(io->out_fd, eof_label, requested,
                                0, 0, 0) == 0)
                                return 1;
                        break;
                }
                count -= (kword_t)got;
        }
        return count == 0UL ? 0 :
            cmp_error(io, flags, "CMP: SKIP FAILED", 0);
}

/** @brief Compare buffered word prefixes, report requested differences and detect unequal lengths or offset overflow. */
static int
cmp_streams(struct u_text_reader readers[2],
    struct u_io *io, unsigned int flags)
{
        int na, nb, n, left, equal;
        kword_t pos, *pa, *pb;

        pos = 0UL;
        for (;;) {
                na = cmp_fill(&readers[0]);
                if (na < 0)
                        return cmp_error(io, flags, "CMP: READ FAILED", 0);
                nb = cmp_fill(&readers[1]);
                if (nb < 0)
                        return cmp_error(io, flags, "CMP: READ FAILED", 0);
                if (na == 0 && nb == 0)
                        return (flags & CMP_DIFFER) != 0U;
                if (na == 0 || nb == 0) {
                        if (!(flags & CMP_SILENT) && cmp_report(io->out_fd,
                            na == 0 ? "INPUT 1 EOF AT WORD " :
                            "INPUT 2 EOF AT WORD ", pos, 0, 0, 0) != 0)
                                return 2;
                        return 1;
                }
                /* Both available counts are bounded by 16. Signed
                 * counters avoid full-word unsigned ordering in the
                 * inner loop; compute an offset only on a mismatch. */
                n = (int)(readers[0].used - readers[0].pos);
                if ((int)(readers[1].used - readers[1].pos) < n)
                        n = (int)(readers[1].used - readers[1].pos);
                pa = readers[0].words + readers[0].pos;
                pb = readers[1].words + readers[1].pos;
                /* Check once per chunk, not once per equal word. */
                if ((kword_t)n > CMP_WORD_MAX - pos)
                        return cmp_error(io, flags, "CMP: OFFSET OVERFLOW", 0);
                /* Advance both cursors now. The remaining count gives
                 * the distance back from the end of this chunk. */
                readers[0].pos += (unsigned int)n;
                readers[1].pos += (unsigned int)n;
                pos += (kword_t)n;
                left = n;
                while (left != 0) {
                        equal = u_word_equal_prefix(pa, pb, left);
                        left -= equal;
                        if (left == 0)
                                break;
                        pa += equal;
                        pb += equal;
                        flags |= CMP_DIFFER;
                        if (flags & CMP_SILENT)
                                return 1;
                        if (cmp_report(io->out_fd,
                            flags & CMP_LIST ? 0 : "DIFFER WORD ",
                            pos - (kword_t)left, 0,
                            flags & CMP_LIST ? pa : 0, pb) != 0)
                                return 2;
                        if (!(flags & CMP_LIST))
                                return 1;
                        ++pa;
                        ++pb;
                        --left;
                }
        }
}

/** @brief Open the requested inputs, apply initial skips, compare their words, close owned descriptors and return comparison status. */
int
u_cmp(int argc, kword_t **argv, struct u_io *io)
{
        static const kword_t options = PDP10_SIX6('L','S',' ',' ',' ',' ');
        struct u_text_reader readers[2];
        kword_t skip1, skip2;
        unsigned int flags;
        int i, rc, fa, fb, own1, own2;

        i = u_s6_getflags(argc, argv, options, &flags);
        if (i < 0)
                return cmp_error(io, flags, "CMP: INVALID OPTION", 0);
        skip1 = skip2 = 0UL;
        if (flags == (CMP_LIST | CMP_SILENT) || argc - i < 2 || argc - i > 4 ||
            (argc - i >= 3 && u_s6_decimal36(argv[i+2], &skip1)) ||
            (argc - i == 4 && u_s6_decimal36(argv[i+3], &skip2)))
                return cmp_error(io, flags, "CMP: INVALID USAGE", 0);
        argv += i;
        own1 = !U_S6_IS_DASH(argv[0]);
        own2 = !U_S6_IS_DASH(argv[1]);
        if (!own1 && !own2)
                return cmp_error(io, flags, "CMP: TWO STDIN OPERANDS", 0);
        fa = own1 ? dsys_open(argv[0], SYS_O_RDONLY) : io->in_fd;
        if (fa < 0)
                return cmp_error(io, flags, "CMP: OPEN FAILED: ", argv[0]);
        fb = own2 ? dsys_open(argv[1], SYS_O_RDONLY) : io->in_fd;
        if (fb < 0) {
                rc = cmp_error(io, flags, "CMP: OPEN FAILED: ", argv[1]);
                if (own1)
                        (void)dsys_close(fa);
                return rc;
        }
        U_TEXT_READER_INIT(&readers[0], fa);
        U_TEXT_READER_INIT(&readers[1], fb);
        rc = cmp_skip(&readers[0], skip1, io, flags, "INPUT 1 EOF BEFORE SKIP ");
        if (rc == 0)
                rc = cmp_skip(&readers[1], skip2, io, flags, "INPUT 2 EOF BEFORE SKIP ");
        if (rc == 0)
                rc = cmp_streams(readers, io, flags);
        if (!U_S6_IS_DASH(argv[0]) && dsys_close(readers[0].fd) != 0)
                rc = cmp_error(io, flags, "CMP: CLOSE FAILED: ", argv[0]);
        if (own2 && dsys_close(readers[1].fd) != 0)
                rc = cmp_error(io, flags, "CMP: CLOSE FAILED: ", argv[1]);
        return rc;
}
