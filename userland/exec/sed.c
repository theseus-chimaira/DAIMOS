/** @file sed.c
 * @brief Implement bounded regular-expression substitution on SIXBIT text records.
 */
#include "text.h"
#include "u.h"

#define SED_LINE_CHARS 256U
#define SED_PATTERN_CHARS 64U

/** @brief Decode a counted argument to a NUL-terminated buffer if it fits. */
static unsigned int
sed_arg_text(const kword_t *arg, char *dst, unsigned int size)
{
        unsigned int n;
        unsigned int i;
        unsigned int sh;

        n = (unsigned int)(arg[0] & 0777777UL);
        if (n + 1U > size) return 0U;
        for (i = 0U; i < n; ++i) {
                sh = 30U - (i % 6U) * 6U;
                dst[i] = (char)(((arg[1U + i / 6U] >> sh) & 077UL) + 040UL);
        }
        dst[n] = 0;
        return n;
}

/* Compile once and edit the packed pattern space directly. */
#include "../libregsix/regsix.h"
#include "../edcore/edcore.h"
#define LINE_WORDS 43U
static kword_t workspace[8], expanded[LINE_WORDS];
struct sed_address {
        unsigned int number;
        struct regsix regex;
};
struct sed_command {
        struct sed_command *next, *output_next;
        struct regsix regex;
        kword_t *replacement;
        unsigned int replacement_len, groups, address_count, occurrence;
        int expand_match, global, print_match, address_negate, range_active;
        char opcode;
        struct sed_address addresses[2];
};
static struct sed_command *commands;
static unsigned int record_number;
static int last_record, need_last, need_hold;

/* Return match, no match, or error for one address. */
static int
sed_address_match(struct sed_address *a, const kword_t *line, unsigned int len)
{
        struct regsix_match match;
        int rc;
        if (a->number == 0777777U) return last_record;
        if (a->number) return record_number == a->number;
        rc = regsix_exec(&a->regex,line,len,0U,&match,workspace,8U);
        if (rc == REGSIX_OK) return 1;
        if (rc == REGSIX_NOMATCH) return 0;
        return -1;
}
static unsigned int capture_words;
static kword_t *capture_work;

/* Treat all named files as one input stream. */
static struct u_text_reader input_reader;
static int input_arg, input_argc, input_open, input_status;
static kword_t **input_argv;
static int
sed_next(kword_t *line)
{
        char path[U_PATH_WORDS * 6U];
        int rc;
        for (;;) {
                if (!input_open) {
                        if (input_arg >= input_argc) return U_TEXT_EOF;
                        if (!sed_arg_text(input_argv[input_arg++],path,sizeof(path)) ||
                            u_text_open(&input_reader,path)) {
                                input_status = 1;
                                continue;
                        }
                        input_open = 1;
                }
                rc = u_text_gets6(&input_reader,line,LINE_WORDS+1U);
                if (rc >= 0) return rc;
                u_text_close(&input_reader);
                input_open = 0;
                if (rc != U_TEXT_EOF) input_status = 1;
        }
}

static int
sed_stream(int print_only)
{
        kword_t storage[LINE_WORDS+1U], *line, *next, *swap, *hold;
        int next_rc;
        struct regsix_match matches[10];
        int ranges[20];
        unsigned int g;
        unsigned int len, first, removed, count, remaining;
        const kword_t *payload;
        int rc, selected, addressed, deleted, quit;
        struct sed_command *command, *pending, **output_tail;

        line = storage;
        hold = need_hold ? malloc((LINE_WORDS+1U)*sizeof(kword_t)) : 0;
        if (need_hold && !hold) return 1;
        if (hold) hold[0] = 0;
        next = need_last ? malloc((LINE_WORDS+1U)*sizeof(kword_t)) : 0;
        if (need_last && !next) return 1;
        rc = sed_next(line);
        while (rc >= 0) {
                next_rc = need_last ? sed_next(next) : 0;
                last_record = need_last && next_rc == U_TEXT_EOF;
                len = (unsigned int)rc;
                deleted = quit = 0;
                pending = 0;
                output_tail = &pending;
                ++record_number;
                for (command = commands; command; command = command->next) {
                first = 0;
                addressed = 1;
                if (command->address_count) {
                        if (command->range_active) {
                                rc = sed_address_match(&command->addresses[1],line+1,len);
                                if (rc < 0) return 1;
                                if (rc || (command->addresses[1].number &&
                                    command->addresses[1].number != 0777777U &&
                                    record_number >= command->addresses[1].number)) command->range_active = 0;
                        } else {
                                addressed = sed_address_match(&command->addresses[0],line+1,len);
                                if (addressed < 0) return 1;
                                if (addressed && command->address_count == 2U &&
                                    (!command->addresses[1].number ||
                                    (command->addresses[1].number == 0777777U ? !last_record :
                                    record_number < command->addresses[1].number)))
                                        command->range_active = 1;
                        }
                }
                if (command->address_negate) addressed = !addressed;
                if (!addressed) continue;
                /* SIXBIT single-record hold space. */
                if (command->opcode == 'H') {
                        hold[0] = len;
                        u_s6_slice(hold+1,line+1,0U,len);
                        continue;
                }
                if (command->opcode == 'G') {
                        len = (unsigned int)hold[0];
                        u_s6_slice(line+1,hold+1,0U,len);
                        continue;
                }
                if (command->opcode == 'X') {
                        line[0] = len;
                        swap = line; line = hold; hold = swap;
                        len = (unsigned int)line[0];
                        continue;
                }
                if (command->opcode == 'A') {
                        command->output_next = 0;
                        *output_tail = command;
                        output_tail = &command->output_next;
                        continue;
                }
                if (command->opcode == 'I' || command->opcode == 'C') {
                        if (command->opcode == 'I' || !command->range_active) {
                                if (u_put_s6(1,command->replacement) || u_crlf(1)) return 1;
                        }
                        if (command->opcode == 'C') { deleted = 1; break; }
                        continue;
                }
                if (command->opcode == 'D') { deleted = 1; break; }
                if (command->opcode == 'Q') { quit = 1; break; }
                if (command->opcode == '=') {
                        if (u_put_uint(1,record_number) || u_crlf(1)) return 1;
                        continue;
                }
                if (command->opcode == 'P') {
                        line[0] = len;
                        if (u_put_s6(1,line) || u_crlf(1)) return 1;
                        continue;
                }
                if (command->opcode == 'Y') {
                        for (g = 0; g < len; ++g) {
                                unsigned int code, mapped;
                                code = (line[1U+g/6U] >> (30U-6U*(g%6U))) & 077U;
                                mapped = (command->replacement[code/6U] >>
                                    (30U-6U*(code%6U))) & 077U;
                                if (mapped != code && edcore_s6_replace(line+1,len,g,mapped)) return 1;
                        }
                        continue;
                }
                selected = 0;
                remaining = command->occurrence;
                do {
                        if (command->groups)
                                rc = regsix_captures(&command->regex,line+1,len,first,matches,command->groups,capture_work,capture_words);
                        else
                                rc = regsix_exec(&command->regex,line+1,len,first,matches,workspace,8U);
                        if (rc == REGSIX_NOMATCH) break;
                        if (rc != REGSIX_OK) return 1;
                        removed = (unsigned int)(matches[0].end-matches[0].start);
                        /* Skip preceding matches without modifying the record. */
                        if (remaining > 1U) {
                                --remaining;
                                first = (unsigned int)matches[0].end;
                                if (!removed) ++first;
                                if (first > len) break;
                                continue;
                        }
                        payload = command->replacement;
                        count = command->replacement_len;
                        if (command->expand_match) {
                                for (g = 0; g <= command->groups; ++g) {
                                        ranges[2U*g] = matches[g].start;
                                        ranges[2U*g+1U] = matches[g].end;
                                }
                                rc = edcore_s6_expand(expanded,LINE_WORDS*6U,
                                    command->replacement,command->replacement_len,line+1,
                                    ranges,command->groups);
                                if (rc < 0) return 1;
                                count = (unsigned int)rc;
                                payload = expanded;
                        }
                        if (edcore_s6_splice(line+1,&len,LINE_WORDS*6U,
                            (unsigned int)matches[0].start,removed,payload,
                            count)) return 1;
                        selected = 1;
                        first = (unsigned int)matches[0].start + count;
                        if (!removed) ++first;
                } while ((command->global || !selected) && first <= len);
                if (selected && command->print_match) {
                        line[0] = len;
                        if (u_put_s6(1,line) || u_crlf(1)) return 1;
                }
                }
                line[0] = len;
                if (!deleted && !print_only &&
                    (u_put_s6(1,line) || u_crlf(1))) return 1;
                for (command = pending; command; command = command->output_next)
                        if (u_put_s6(1,command->replacement) || u_crlf(1)) return 1;
                if (quit) {
                        if (input_open) u_text_close(&input_reader);
                        return input_status;
                }
                if (need_last) {
                        swap = line; line = next; next = swap;
                        rc = next_rc;
                } else rc = sed_next(line);
        }
        return input_status;
}

/* Compile one expression; the caller owns the zeroed command. */
static int
sed_compile(struct sed_command *command, kword_t *arg)
{
        char expr[SED_PATTERN_CHARS * 2U + 8U];
        char old[SED_PATTERN_CHARS], newtext[SED_PATTERN_CHARS];
        unsigned int n, i, o, q;
        int rc;
        kword_t packed[12];
        n = sed_arg_text(arg, expr, sizeof(expr));
        if (!n) return 2;
        i = 0U;
        while (command->address_count < 2U) {
                struct sed_address *ad;
                ad = &command->addresses[command->address_count];
                if (expr[i] >= '0' && expr[i] <= '9') {
                        o = i;
                        while (i < n && expr[i] >= '0' && expr[i] <= '9') ++i;
                        rc = u_s6_uint(arg+1,i,o,10U,0377777U);
                        if (rc <= 0) return 2;
                        ad->number = (unsigned int)rc;
                } else if (expr[i] == '$') {
                        ad->number = 0777777U;
                        need_last = 1;
                        ++i;
                } else if (expr[i] == '/') {
                        ++i;
                        o = 0U;
                        while (i < n && expr[i] != '/') {
                                if (o + 1U >= sizeof(old)) return 2;
                                if (expr[i] == '\\') {
                                        if (i + 1U >= n || o + 2U >= sizeof(old)) return 2;
                                        old[o++] = expr[i++];
                                }
                                old[o++] = expr[i++];
                        }
                        if (i >= n || !o) return 2;
                        ++i;
                        old[o] = 0;
                        if (u_s6_pack(packed,12U,old) < 0) return 2;
                        ad->regex.code = malloc(128U*sizeof(kword_t));
                        if (!ad->regex.code) return 1;
                        ad->regex.capacity = 128U;
                        if (regsix_comp(&ad->regex,packed+1,o,0) != REGSIX_OK) return 2;
                } else {
                        if (command->address_count) return 2;
                        break;
                }
                ++command->address_count;
                if (i >= n || expr[i] != ',') break;
                if (command->address_count == 2U) return 2;
                ++i;
        }
        if (i < n && expr[i] == '!') { command->address_negate = 1; ++i; }
        command->opcode = expr[i];
        if (expr[i] == 'A' || expr[i] == 'I' || expr[i] == 'C') {
                ++i;
                if (expr[i] != ' ') return 2;
                ++i;
                command->replacement = malloc(((n-i+5U)/6U+1U)*sizeof(kword_t));
                if (!command->replacement) return 1;
                if (u_s6_pack(command->replacement,(n-i+5U)/6U+1U,expr+i) < 0) return 2;
                return 0;
        }
        if (n-i == 1U && (expr[i] == 'H' || expr[i] == 'G' || expr[i] == 'X')) {
                need_hold = 1;
                return 0;
        }
        if (n-i == 1U && (expr[i] == 'D' || expr[i] == 'P' || expr[i] == 'Q' || expr[i] == '=')) return 0;
        if (n-i < 4U || (expr[i] != 'S' && expr[i] != 'Y') || expr[i+1U] == '\\') return 2;
        n -= i;
        for (o = 0; o <= n; ++o) expr[o] = expr[o+i];
        o = 0U;
        i = 2U;
        while (i < n && expr[i] != expr[1]) {
                if (o + 1U >= sizeof(old)) return 2;
                if (expr[i] == '\\') {
                        if (i + 1U >= n || o + 2U >= sizeof(old)) return 2;
                        old[o++] = expr[i++];
                }
                old[o++] = expr[i++];
        }
        if (i >= n || o == 0U) return 2;
        old[o] = 0; ++i;
        q = 0U;
        while (i < n && expr[i] != expr[1]) {
                if (q + 1U >= sizeof(newtext)) return 2;
                if (expr[i] == '\\') {
                        if (i + 1U >= n || q + 2U >= sizeof(newtext)) return 2;
                        newtext[q++] = expr[i++];
                }
                newtext[q++] = expr[i++];
        }
        if (command->opcode == 'Y') {
                unsigned int from, to, j;
                if (i+1U != n || o != q) return 2;
                command->replacement = malloc(11U*sizeof(kword_t));
                if (!command->replacement) return 1;
                memset(command->replacement,0,11U*sizeof(kword_t));
                for (j = 0; j < 64U; ++j)
                        edcore_s6_replace(command->replacement,64U,j,j);
                for (j = 0; j < o; ++j) {
                        from = (unsigned int)(old[j]-040) & 077U;
                        to = (unsigned int)(newtext[j]-040) & 077U;
                        if (old[j] == '\\' || newtext[j] == '\\') return 2;
                        edcore_s6_replace(command->replacement,64U,from,to);
                }
                return 0;
        }
        newtext[q] = 0;
        if (i == n) return 2;
        ++i;
        while (i < n) {
                if (expr[i] == 'P') command->print_match = 1;
                else if (expr[i] == 'G') command->global = 1;
                else if (expr[i] >= '1' && expr[i] <= '9' && !command->occurrence) {
                        do {
                                if (command->occurrence > 258U) return 2;
                                command->occurrence = command->occurrence * 10U +
                                    (unsigned int)(expr[i]-'0');
                                ++i;
                        } while (i < n && expr[i] >= '0' && expr[i] <= '9');
                        continue;
                } else return 2;
                ++i;
        }
        if (command->global && command->occurrence) return 2;
        for (i = 0; i < q; ++i) {
                if (newtext[i] != '\\') continue;
                if (++i == q) return 2;
                if (newtext[i] >= '1' && newtext[i] <= '9' &&
                    (unsigned int)(newtext[i]-'0') > command->groups)
                        command->groups = (unsigned int)(newtext[i]-'0');
        }
        if (u_s6_pack(packed,12U,old) < 0) return 2;
        command->regex.code = malloc(128U*sizeof(kword_t));
        if (!command->regex.code) return 1;
        command->regex.capacity = 128U;
        if (regsix_comp(&command->regex,packed+1,o,command->groups ? REGSIX_CAPTURE : 0) != REGSIX_OK) return 2;
        if (command->groups > regsix_groups(&command->regex)) return 2;
        if (command->groups) {
                unsigned int words = regsix_capture_words(&command->regex,command->groups);
                if (words > capture_words) capture_words = words;
        }
        if (u_s6_pack(packed,12U,newtext) < 0) return 2;
        command->replacement_len = q;
        command->expand_match = u_s6_find(packed+1,q,0U,006U) >= 0 ||
            u_s6_find(packed+1,q,0U,074U) >= 0;
        command->replacement = malloc(((q+5U)/6U+1U)*sizeof(kword_t));
        if (!command->replacement) return 1;
        u_s6_slice(command->replacement,packed+1,0U,q);
        return 0;
}

/* Append one compiled expression to the program. */
static int
sed_append_one(struct sed_command ***tail, kword_t *arg)
{
        struct sed_command *command;
        int rc;
        command = malloc(sizeof(*command));
        if (!command) return 1;
        memset(command,0,sizeof(*command));
        rc = sed_compile(command,arg);
        if (rc) return rc;
        **tail = command;
        *tail = &command->next;
        return 0;
}

/* Split only outside address and substitution delimiters. */
static int
sed_append(struct sed_command ***tail, kword_t *arg)
{
        char expr[LINE_WORDS*6U+1U];
        kword_t packed[LINE_WORDS+1U];
        unsigned int n, i, start, end, fields;
        char delimiter;
        int rc;
        n = sed_arg_text(arg,expr,sizeof(expr));
        if (!n) return 2;
        i = 0;
        while (i < n) {
                while (expr[i] == ' ' || expr[i] == ';') ++i;
                if (i == n || expr[i] == '#') break;
                start = i;
                /* Scan at most two addresses. */
                for (;;) {
                        if (expr[i] == '/') {
                                ++i;
                                while (i < n && expr[i] != '/') {
                                        if (expr[i] == '\\' && i+1U < n) ++i;
                                        ++i;
                                }
                                if (i == n) return 2;
                                ++i;
                        } else if (expr[i] == '$') ++i;
                        else while (expr[i] >= '0' && expr[i] <= '9') ++i;
                        if (expr[i] != ',') break;
                        ++i;
                }
                if (expr[i] == '!') ++i;
                if (expr[i] == 'S' || expr[i] == 'Y') {
                        if (i+1U >= n) return 2;
                        delimiter = expr[i+1U];
                        i += 2U;
                        fields = 2U;
                        while (i < n && fields) {
                                if (expr[i] == '\\' && i+1U < n) ++i;
                                else if (expr[i] == delimiter) --fields;
                                ++i;
                        }
                }
                while (i < n && expr[i] != ';') ++i;
                end = i;
                while (end > start && expr[end-1U] == ' ') --end;
                expr[end] = 0;
                if (u_s6_pack(packed,LINE_WORDS+1U,expr+start) < 0) return 2;
                rc = sed_append_one(tail,packed);
                if (rc) return rc;
                if (i < n) ++i;
        }
        return 0;
}

/* A script file contains one expression per S6REC record. */
static int
sed_script(struct sed_command ***tail, kword_t *arg)
{
        struct u_text_reader reader;
        kword_t record[LINE_WORDS+1U];
        char path[U_PATH_WORDS*6U];
        int rc, status = 0;
        if (!sed_arg_text(arg,path,sizeof(path)) || u_text_open(&reader,path)) return 1;
        while ((rc = u_text_gets6(&reader,record,LINE_WORDS+1U)) >= 0) {
                if (!rc || ((record[1] >> 30U) & 077U) == 003U) continue;
                status = sed_append(tail,record);
                if (status) break;
        }
        u_text_close(&reader);
        return status ? status : (rc == U_TEXT_EOF ? 0 : 1);
}

int
main(int argc, kword_t **argv, kword_t **envp)
{
        int argi = 1, print_only = 0, rc, explicit_script = 0;
        struct sed_command **tail = &commands;
        (void)envp;
        while (argi < argc) {
                if (u_s6_eq(argv[argi],"-N")) {
                        print_only = 1; ++argi; continue;
                }
                if (u_s6_eq(argv[argi],"-F")) {
                        explicit_script = 1;
                        if (++argi == argc) return 2;
                        rc = sed_script(&tail,argv[argi++]);
                        if (rc) return rc;
                        continue;
                }
                if (u_s6_eq(argv[argi],"-E")) {
                        explicit_script = 1;
                        if (++argi == argc) return 2;
                } else if (explicit_script || commands) break;
                rc = sed_append(&tail,argv[argi++]);
                if (rc) return rc;
        }
        if (!commands && !explicit_script) return 2;
        if (capture_words) {
                capture_work = malloc(capture_words*sizeof(kword_t));
                if (!capture_work) return 1;
        }
        input_arg = argi;
        input_argc = argc;
        input_argv = argv;
        if (argi == argc) {
                if (u_text_open_fd(&input_reader,0)) return 1;
                input_open = 1;
        }
        return sed_stream(print_only);
}
