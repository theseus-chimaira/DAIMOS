/* Interactive/session-only code, independent of the language engine.
 * This module is still linked resident until optional pinned loading
 * can be validated without repeated tape access. */
#include "dsh_interactive.h"
#include "text.h"
#include "dsh_heap.h"
#include "../edcore/edcore.h"
#if DSH_ENABLE_HISTORY && DSH_ENABLE_EDITOR
#include "dsh_regex.h"
#endif

/* Cache at most sixteen variable-sized records, without growing APR. */
#define DSH_HISTORY_MAX 16U
#if DSH_ENABLE_HISTORY
#define DSH_HISTORY_BUDGET 512U
#define DSH_HISTORY_S6REC_TEXT (1UL << 30)
/* Persistence state: disabled, first validation required, validated,
 * damaged before any local append, or blocked after uncertainty.
 * Cache discard must never clear a persistent write block. */
#define DSH_HISTORY_CHECK 1U
#define DSH_HISTORY_READY 2U
#define DSH_HISTORY_PREFIX 3U
#define DSH_HISTORY_BLOCKED 4U

/* Each cache record contains next, character count, and packed payload.
 * The persistent file remains authoritative for evicted records.
 */
static kword_t *dsh_history;
static unsigned int dsh_history_count;
/* Charge the worst allocator overhead (two header and two slack words)
 * in addition to the two record header words and the packed payload. */
static unsigned int dsh_history_cost;
static struct dsh_s6 dsh_history_path;
static unsigned int dsh_history_persistent;
static int dsh_history_disk_dirty;

/* The packed path is consumed by OPEN before the reader is initialized.
 * These two roles never overlap; the offset ring and record remain separate. */
union dsh_history_io {
        kword_t path[U_PATH_WORDS];
        struct u_text_reader reader;
};
#endif

void dsh_put_prompt(struct dsh_state *st, unsigned int more);
static int dsh_s6_literal(struct dsh_s6 *dst, const char *text);

#if !DSH_ENABLE_EDITOR
/* Basic raw input needs only an end cursor. Preserve local cancellation
 * and the existing foreground job-control policy without EDCORE. */
static int
dsh_basic_append(int ch)
{
        int pos;

        pos = (int)dsh_input_line.len;
        if (pos >= (int)DSH_LINE_MAX_CHARS || ch < 040 || ch > 0137)
                return -1;
        dsh_input_line.words[pos / 6] |=
            (kword_t)(ch - 040) << (30 - 6 * (pos % 6));
        ++dsh_input_line.len;
        return 0;
}

/*
 * Handle end-only raw input, backspace, lowercase folding and tab
 * conversion, echoing accepted SIXBIT characters.
 */
static void
dsh_basic_key(int ch)
{
        int pos;

        if (ch == 010 || ch == 0177) {
                pos = (int)dsh_input_line.len;
                if (pos != 0) {
                        --pos;
                        dsh_input_line.words[pos / 6] &=
                            ~(077UL << (30 - 6 * (pos % 6)));
                        --dsh_input_line.len;
                        (void)u_puts(1, "\b \b");
                }
                return;
        }
        if (ch >= 'a' && ch <= 'z')
                ch -= 'a' - 'A';
        if (ch == '\t')
                ch = ' ';
        if (ch < 040 || ch > 0137)
                return;
        if (dsh_basic_append(ch) != 0)
                (void)u_putc(1, 007);
        else
                (void)u_putc(1, ch);
}
#endif

#if DSH_ENABLE_HISTORY
/* Emit the requested number of terminal backspaces. */
static void
dsh_echo_back(unsigned int n)
{
        while (n-- != 0U)
                (void)u_putc(1, '\b');
}

/* Echo the input suffix to move the terminal cursor to the end of the line. */
static void
dsh_echo_to_end(unsigned int *cursor)
{
        while (*cursor < dsh_input_line.len) {
                (void)u_putc(1, dsh_line_get(&dsh_input_line, *cursor));
                ++*cursor;
        }
}

/*
 * Erase the current echoed input and replace it with a recalled line,
 * leaving the cursor at its end.
 */
static void
dsh_echo_replace_line(const struct dsh_line *line, unsigned int *cursor)
{
        unsigned int old_len;
        unsigned int i;

        old_len = dsh_input_line.len;
        dsh_echo_to_end(cursor);
        dsh_echo_back(old_len);
        for (i = 0U; i < old_len; ++i)
                (void)u_putc(1, ' ');
        dsh_echo_back(old_len);
        dsh_input_line = *line;
        for (i = 0U; i < dsh_input_line.len; ++i)
                (void)u_putc(1, dsh_line_get(&dsh_input_line, i));
        *cursor = dsh_input_line.len;
}

/* Unlink before freeing: the heap may immediately return the tail. */
static void
dsh_history_evict(void)
{
        kword_t *p, *prev;

        p = dsh_history;
        if (p == 0)
                return;
        prev = 0;
        while (p[0] != 0UL) {
                prev = p;
                p = (kword_t *)(unsigned long)p[0];
        }
        if (prev != 0)
                prev[0] = 0;
        else {
                dsh_history = 0;
                dsh_history_disk_dirty = 0;
        }
        --dsh_history_count;
        dsh_history_cost -= (unsigned int)(((int)p[1] + 5) / 6) + 6U;
        dsh_heap_free(p);
}
#endif

#if DSH_ENABLE_HISTORY
/* Invoked by the mandatory heap path before requesting another APR page.
 * No allocation, I/O, or references to a freed history record survive. */
void
dsh_history_discard(void)
{
#if DSH_ENABLE_HISTORY
        kword_t *p;

        while ((p = dsh_history) != 0) {
                dsh_history = (kword_t *)(unsigned long)p[0];
                dsh_heap_free(p);
        }
        dsh_history_count = 0U;
        dsh_history_cost = 0U;
        dsh_history_disk_dirty = 0;
#endif
}

#endif

#if DSH_ENABLE_HISTORY
/*
 * Cache a nonempty packed line within the record-count and word budgets,
 * evicting old entries when necessary.
 */
static void
dsh_history_remember(const struct dsh_line *line)
{
        kword_t *p;
        unsigned int words;

        if (line->len == 0U)
                return;
        words = (unsigned int)(((int)line->len + 5) / 6);
        while (dsh_history_count == DSH_HISTORY_MAX ||
            dsh_history_cost > DSH_HISTORY_BUDGET - (words + 6U) ||
            (p = dsh_heap_try(words + 2U)) == 0) {
                if (dsh_history == 0)
                        return;
                dsh_history_evict();
        }
        p[0] = (kword_t)(unsigned long)dsh_history;
        p[1] = line->len;
        u_s6_slice(p+2,line->words,0U,line->len);
        dsh_history = p;
        ++dsh_history_count;
        dsh_history_cost += words + 6U;
}

/*
 * Choose the optional history path from HISTFILE or HOME and initialize its
 * validation state.
 */
static void
dsh_history_path_init(struct dsh_state *st)
{
        struct dsh_s6 name;
        const kword_t *value;
        unsigned int len;
        const char *suffix;
        unsigned int i;

        dsh_history_persistent = 0U;
        dsh_s6_clear(&dsh_history_path);
        if (dsh_s6_literal(&name, "HISTFILE") != 0)
                return;
        value = dsh_var_view(st, &name, &len);
        if (value != 0) {
                if (len != 0U &&
                    dsh_s6_append_words(&dsh_history_path,len,value) == 0)
                        dsh_history_persistent = DSH_HISTORY_CHECK;
                return;
        }
        if (dsh_s6_literal(&name, "HOME") != 0)
                return;
        value = dsh_var_view(st, &name, &len);
        if (value == 0 || len == 0U ||
            dsh_s6_append_words(&dsh_history_path,len,value) != 0)
                return;
        suffix = "/.DSH_HISTORY";
        /* HOME=/ is the normal ROOT login; avoid constructing //... . */
        if (dsh_s6_get(&dsh_history_path,
            dsh_history_path.len - 1U) == '/')
                ++suffix;
        for (i = 0U; suffix[i] != 0; ++i)
                if (dsh_s6_append(&dsh_history_path, suffix[i]) != 0) {
                        dsh_s6_clear(&dsh_history_path);
                        return;
                }
        dsh_history_persistent = DSH_HISTORY_CHECK;
}

/* One matching policy for !PREFIX and interactive literal search.
 * designator is one for !PREFIX
 * (skip its leading exclamation mark), zero for literal substring search. */
static int
dsh_history_match(const struct dsh_line *line,
    const struct dsh_line *pattern, int designator)
{
        int count,last;

        /* Line lengths are bounded; designator is zero or one. */
        count=(int)pattern->len-designator;
        last=(int)line->len-count;
        if (count<0 || last<0) return 0;
        return u_s6_match(line->words,designator?0U:(unsigned int)last,
            pattern->words,(unsigned int)designator,(unsigned int)count);
}

/* A lookup carries either an ordinary packed pattern or a compiled
 * regular expression. Null selects every record; no expression is
 * recompiled while scanning either the cache or the persistent file. */
struct dsh_history_query {
        union {
                const struct dsh_line *literal;
#if DSH_ENABLE_EDITOR
                const struct dsh_regex *regex;
#endif
        } pattern;
        int mode;
};

static int
dsh_history_selected(const struct dsh_line *line,const struct dsh_history_query *q)
{
        if(!q) return 1;
#if DSH_ENABLE_EDITOR
        if(q->mode==2)
                return dsh_regex_exec(q->pattern.regex,line->words,line->len,0)==REGSIX_OK;
#endif
        return dsh_history_match(line,q->pattern.literal,q->mode);
}

/* Cache lookup never allocates or retains a pointer across file I/O. */
static int
dsh_history_cached(unsigned int index, struct dsh_line *line)
{
        kword_t *p=dsh_history;

        while(p && index--) p=(kword_t *)(unsigned long)p[0];
        if(!p) return 0;
        dsh_line_clear(line);
        line->len=(unsigned int)p[1];
        u_s6_slice(line->words,p+2,0U,line->len);
        return 1;
}

/* Read the valid prefix with the existing bounded reader. For append
 * validation, offsets is null and no ring storage is required. */
static unsigned int
dsh_history_scan(struct u_text_reader *reader,kword_t *words,kword_t *offsets)
{
        kword_t offset=0UL;
        unsigned int count=0U;
        int n;

        while((n=u_text_getpacked(reader,words,DSH_LINE_MAX_WORDS))>=0) {
                if(n && offsets) offsets[count++ & (DSH_HISTORY_MAX-1U)]=offset;
                offset+=(kword_t)(1+(n+5)/6);
        }
        if(n!=U_TEXT_EOF) {
                if(dsh_history_persistent==DSH_HISTORY_CHECK)
                        dsh_history_persistent=DSH_HISTORY_PREFIX;
                else if(dsh_history_persistent==DSH_HISTORY_READY)
                        dsh_history_persistent=DSH_HISTORY_BLOCKED;
                dsh_diag_line("DSH: HISTFILE DAMAGED; VALID PREFIX LOADED");
        }
        return count;
}

/* One disk scan per lookup, even for an unsuccessful search. Keep the
 * existing last-sixteen offset ring and test only retained records. Cache
 * positions remain authoritative as in indexed recall. Never publish a
 * result before closing its owned reader. */
static int
dsh_history_disk(int index,int step,const struct dsh_history_query *query,
    struct dsh_line *line)
{
        union dsh_history_io io;
        kword_t offsets[DSH_HISTORY_MAX];
        kword_t offset;
        unsigned int count,slot,age;
        int fd,n;

        if(!dsh_history_persistent ||
            (dsh_history_disk_dirty && dsh_history_persistent!=DSH_HISTORY_PREFIX) ||
            dsh_s6_pack(&dsh_history_path,io.path,U_PATH_WORDS)!=0) return 0;
        fd=dsh_fd_open(io.path,SYS_O_RDONLY);
        if(fd<0) return 0;
        if(dsys_seek(fd,0UL,SYS_SEEK_SET)!=0UL) {
                (void)dsh_fd_close(fd);
                return 0;
        }
        (void)u_text_open_fd(&io.reader,fd);
        count=dsh_history_scan(&io.reader,line->words,offsets);
        while(index>=(int)dsh_history_count && index<(int)DSH_HISTORY_MAX) {
                age=(unsigned int)index;
                /* A damaged file found before our first write has no
                 * cached local commands in its valid prefix. */
                if(dsh_history_persistent==DSH_HISTORY_PREFIX)
                        age-=dsh_history_count;
                if(age<count) {
                        slot=(count-age-1U)&(DSH_HISTORY_MAX-1U);
                        offset=offsets[slot];
                        if(dsys_seek(io.reader.fd,offset,SYS_SEEK_SET)!=offset) break;
                        (void)u_text_open_fd(&io.reader,io.reader.fd);
                        n=u_text_getpacked(&io.reader,line->words,DSH_LINE_MAX_WORDS);
                        if(n<=0) break;
                        line->len=(unsigned int)n;
                        if(dsh_history_selected(line,query))
                                goto found;
                }
                if(!step) break;
                index+=step;
        }
        index=-1;
found:
        /* Publish a match only after closing the descriptor in the reader. */
        if(dsh_fd_close(io.reader.fd)!=0) return 0;
        return index+1;
}

/* Return the one-based age of the closest match, or zero. step==0
 * selects exactly one record, +1 older and -1 newer. designator is
 * one for !PREFIX, zero for literal search. A disk miss never
 * causes repeated full-file scans. Output is scratch on failure. */
static int
dsh_history_find(int index,int step,const struct dsh_history_query *query,
    struct dsh_line *line)
{
        int rc;

        while(index>=0 && index<(int)DSH_HISTORY_MAX) {
                if(index>=(int)dsh_history_count) {
                        rc=dsh_history_disk(index,step,query,line);
                        if(rc || step>=0 || !dsh_history_count) return rc;
                        index=(int)dsh_history_count-1;
                } else {
                        if(dsh_history_cached((unsigned int)index,line) &&
                            dsh_history_selected(line,query)) return index+1;
                        if(!step) break;
                        index+=step;
                }
        }
        return 0;
}

/* The command-designator and ordinary recall keep their literal contract. */
static int
dsh_history_lookup(int index,int step,const struct dsh_line *pattern,
    int designator,struct dsh_line *line)
{
        struct dsh_history_query query;
        query.pattern.literal=pattern;
        query.mode=designator;
        return dsh_history_find(index,step,&query,line);
}

#if DSH_ENABLE_EDITOR
/* A BRE with no metacharacters is exactly the existing raw SIXBIT
 * substring search. Keep this allocation-free even when history cache
 * storage is exhausted. A true expression uses one transient program. */
static int
dsh_history_search(int index,int step,const struct dsh_line *pattern,
    struct dsh_line *line)
{
        unsigned int i;
        int ch,rc;
        struct dsh_history_query query;
        struct dsh_regex regex;

        for(i=0;i<pattern->len;++i) {
                ch=dsh_line_get(pattern,i);
                if(ch=='.' || ch=='^' || ch=='$' || ch=='[' ||
                    ch=='*' || ch=='\\' || ch=='@') break;
        }
        if(i==pattern->len) return dsh_history_lookup(index,step,pattern,0,line);
        rc=dsh_regex_open(&regex,pattern->words,pattern->len,0,1);
        if(rc) return 0;
        query.pattern.regex=&regex;
        query.mode=2;
        rc=dsh_history_find(index,step,&query,line);
        dsh_regex_close(&regex);
        return rc;
}
#endif

/*
 * Retrieve one bounded history index through the shared cache and disk
 * lookup, returning its one-based age or zero.
 */
static int
dsh_history_get(unsigned int index,struct dsh_line *line)
{
        return dsh_history_find((int)index,0,0,line);
}

/* Whole-line, one-pass substitution. !1 is the latest record, !16 the
 * oldest retained record, !! is !1, and !PREFIX chooses the newest match.
 * Whitespace/quotes/operators in the designator are not interpreted here.
 * Do not change the input or consume history on a failed lookup. */
static int
dsh_history_expand(struct dsh_line *line)
{
        struct dsh_line found;
        unsigned int i,n=0U;
        int ch;
        if (line->len<2U || dsh_line_get(line,0U)!='!') return 0;
        ch=dsh_line_get(line,1U);
        if (ch=='!' && line->len==2U) n=1U;
        else if (ch>='0' && ch<='9') {
                for (i=1U;i<line->len;++i) {
                        ch=dsh_line_get(line,i);
                        if (ch<'0'||ch>'9') return 0;
                        n=n*10U+(unsigned int)(ch-'0');
                        if (n>DSH_HISTORY_MAX) return -1;
                }
                if (!n) return -1;
        } else {
                for (i=1U;i<line->len;++i) {
                        ch=dsh_line_get(line,i);
                        if (!(ch>='A'&&ch<='Z') && !(ch>='0'&&ch<='9') &&
                            ch!='_' && ch!='/' && ch!='.' && ch!='-') return 0;
                }
                if(dsh_history_lookup(0,1,line,1,&found)) {
                        *line=found;
                        return 1;
                }
                return -1;
        }
        if (!dsh_history_get(n-1U,&found)) return -1;
        *line=found;
        return 1;
}

/*
 * Remember the input line and, when permitted, append one complete S6REC to
 * validated persistent history.
 */
static void
dsh_history_add(void)
{
        union dsh_history_io io;
        kword_t rec[DSH_LINE_MAX_WORDS + 1U];
        unsigned int count;
        int fd;
        int write_rc;
        int close_rc;

        if (dsh_input_line.len == 0U)
                return;
        dsh_history_remember(&dsh_input_line);
        if (!dsh_history_persistent ||
            dsh_s6_pack(&dsh_history_path, io.path, U_PATH_WORDS) != 0)
                return;
        if (dsh_history_persistent >= DSH_HISTORY_PREFIX) {
                dsh_history_disk_dirty = dsh_history != 0;
                return;
        }
        /* Validate through the same descriptor that will append. Once
         * checked, cooperating record writers preserve the valid prefix.
         * Never attempt automatic repair or append behind a damaged tail. */
        fd = dsh_fd_open(io.path, SYS_O_RDWR | SYS_O_CREAT | SYS_O_APPEND);
        if (fd < 0) {
                dsh_history_disk_dirty = dsh_history != 0;
                return;
        }
        if (dsh_history_persistent == DSH_HISTORY_CHECK) {
                if (dsys_seek(fd,0UL,SYS_SEEK_SET)!=0UL) {
                        dsh_history_persistent=DSH_HISTORY_BLOCKED;
                        dsh_diag_line("DSH: HISTFILE CHECK FAILED");
                } else {
                        (void)u_text_open_fd(&io.reader,fd);
                        (void)dsh_history_scan(&io.reader,rec+1U,0);
                        if (dsh_history_persistent==DSH_HISTORY_CHECK)
                                dsh_history_persistent=DSH_HISTORY_READY;
                }
                if (dsh_history_persistent>=DSH_HISTORY_PREFIX) {
                        dsh_history_disk_dirty=dsh_history!=0;
                        (void)dsh_fd_close(fd);
                        return;
                }
        }
        count = 1U + (dsh_input_line.len + 5U) / 6U;
        rec[0] = DSH_HISTORY_S6REC_TEXT | (kword_t)dsh_input_line.len;
        u_s6_slice(rec+1,dsh_input_line.words,0U,dsh_input_line.len);
        /* Exactly one all-or-nothing provider request. Never retry a
         * suffix or an unknown outcome, even after cache eviction. */
        write_rc = dsys_write_words(fd,rec,SYS_WRITE_RECORD_APPEND|count);
        close_rc = dsh_fd_close(fd);
        if (write_rc != (int)count || close_rc != 0) {
                dsh_history_disk_dirty = dsh_history != 0;
                if (write_rc != -1 || close_rc != 0) {
                        dsh_history_persistent = DSH_HISTORY_BLOCKED;
                        (void)u_puts(2,"DSH: HISTFILE OUTCOME UNKNOWN; WRITES DISABLED");
                } else
                        dsh_diag_line("DSH: HISTFILE WRITE FAILED");
        }
}
#endif

#if DSH_ENABLE_HISTORY || DSH_ENABLE_COMPLETION
/* Both history substitution and completion distinguish PS1 from PS2. */
static unsigned int dsh_prompt_more;
#endif

#if DSH_ENABLE_COMPLETION

/*
 * Complete the word at the end of input or list ambiguous candidates on a
 * repeated TAB, updating the editor state.
 */
static int
dsh_complete_tab(struct dsh_state *st, struct edcore_line *line,int list_ambiguous
#if DSH_ENABLE_EDITOR
    ,struct edcore_undo *undo
#endif
    )
{
        struct dsh_s6 word;
        struct dsh_s6 match;
        unsigned int cursor;
        unsigned int i;
        int ch;

        cursor = line->cursor;
        if (cursor != dsh_input_line.len ||
            !dsh_complete_line(&dsh_input_line,&word,&match))
                return 0;
        if (match.len == word.len) {
                if (!list_ambiguous)
                        return 2;
                if (u_crlf(1) != 0 ||
                    !dsh_complete_line(&dsh_input_line,&word,0))
                        return 0;
                dsh_put_prompt(st, dsh_prompt_more);
                for (i = 0U; i < dsh_input_line.len; ++i)
                        (void)u_putc(1, dsh_line_get(&dsh_input_line, i));
                line->cursor = dsh_input_line.len;
                return 1;
        }
        if (match.len < word.len)
                return 0;
        for (i = word.len; i < match.len; ++i) {
                ch = dsh_s6_get(&match, i);
#if DSH_ENABLE_EDITOR
                if (edcore_s6_key_undo(line,dsh_input_line.words,&dsh_input_line.len,
                    DSH_LINE_MAX_CHARS,ch,undo)!=0) break;
#else
                if (dsh_basic_append(ch)!=0) break;
                (void)u_putc(1,ch);
#endif
                ++cursor;
        }
        line->cursor = cursor;
        return i > word.len;
}

#endif

#if DSH_ENABLE_HISTORY && DSH_ENABLE_EDITOR
struct dsh_history_nav {
        struct dsh_line draft, pattern;
        int pos, step;
        unsigned int cursor;
};

/*
 * Read an editable BRE history-search pattern, then redraw the original
 * input and restore its cursor.
 */
static int
dsh_history_search_input(struct dsh_state *st,struct dsh_line *pattern,
    struct edcore_line *line,int key)
{
        struct edcore_line input;
        int ch,accepted=0;
        unsigned int i;

        (void)u_crlf(1);
        (void)u_putc(1,key);
        dsh_line_clear(pattern);
        input.cursor=0U;input.command=0;input.fd=1;
        for(;;) {
                ch=dsys_readchar(0);
                if(ch==-2) continue;
                if(ch<0) return -1;
                if(ch==033 || ch==003) break;
                if(ch=='\r' || ch=='\n') {accepted=pattern->len!=0U;break;}
                if(ch==004) break;
                if(edcore_s6_key(&input,pattern->words,&pattern->len,
                    DSH_LINE_MAX_CHARS,ch)!=0) (void)u_putc(1,007);
        }
        (void)u_crlf(1);
        dsh_put_prompt(st,dsh_prompt_more);
        for(i=0U;i<dsh_input_line.len;++i)
                (void)u_putc(1,dsh_line_get(&dsh_input_line,i));
        dsh_echo_back(dsh_input_line.len-line->cursor);
        return accepted;
}

/* EDCORE recognizes VI actions. History owns record selection and the
 * draft. Ctrl-P is the existing shell binding, with insert-mode recall. */
static int
dsh_history_navigate(struct dsh_state *st,struct edcore_line *line,
    struct dsh_history_nav *nav,int action)
{
        struct dsh_line recalled;
        int age=0,vi=action!=0;

        if(vi && dsh_prompt_more) {
                (void)u_putc(1,007);
                return 0;
        }
        if(action==EDCORE_NAV_NEXT) {
                if(nav->pos==0) {
                        dsh_echo_replace_line(&nav->draft,&line->cursor);
                        nav->pos=-1;
                        dsh_echo_back(line->cursor-nav->cursor);
                        line->cursor=nav->cursor;
                        return 1;
                }
                if(nav->pos>0) age=dsh_history_get((unsigned int)(nav->pos-1),&recalled);
        } else if(action==EDCORE_SEARCH_BACK || action==EDCORE_SEARCH_FORWARD ||
            action==EDCORE_SEARCH_REPEAT) {
                if(action!=EDCORE_SEARCH_REPEAT) {
                        nav->step=0;
                        age=dsh_history_search_input(st,&nav->pattern,line,
                            action==EDCORE_SEARCH_BACK?'/':'?');
                        if(age<0) return -1;
                        if(age) nav->step=action==EDCORE_SEARCH_BACK?1:-1;
                }
                if(nav->step) {
                        int start=nav->pos+nav->step;
                        if(nav->pos<0) start=nav->step>0?0:(int)DSH_HISTORY_MAX-1;
                        age=dsh_history_search(start,nav->step,&nav->pattern,&recalled);
                } else age=0;
        } else {
                age=dsh_history_get((unsigned int)(nav->pos+1),&recalled);
        }
        if(age) {
                if(nav->pos<0) {
                        nav->draft=dsh_input_line;
                        nav->cursor=line->cursor;
                        if(nav->cursor==nav->draft.len && nav->cursor) --nav->cursor;
                }
                nav->pos=age-1;
                dsh_echo_replace_line(&recalled,&line->cursor);
                line->command=vi;
                if(vi && line->cursor) {dsh_echo_back(1U);--line->cursor;}
        } else if(vi) (void)u_putc(1,007);
        return dsh_fd_status(st,0)==0?(age!=0):-1;
}
#endif

/*
 * Read raw terminal input using the selected editing, history and
 * completion features, handling cancellation and EOF.
 */
int
dsh_getline_tty(struct dsh_state *st)
{
#if DSH_ENABLE_EDITOR || DSH_ENABLE_HISTORY || DSH_ENABLE_COMPLETION
        struct edcore_line line;
#endif
#if DSH_ENABLE_EDITOR
        struct edcore_undo undo;
        kword_t undo_words[DSH_LINE_MAX_WORDS];
#endif
#if DSH_ENABLE_HISTORY
#if DSH_ENABLE_EDITOR
        struct dsh_history_nav nav;
#else
        int history_pos;
#endif
#endif
#if DSH_ENABLE_COMPLETION
        int tab_pending;
#endif
        int ch;

#if !DSH_ENABLE_COMPLETION
        (void)st;
#endif

        dsh_line_clear(&dsh_input_line);
#if DSH_ENABLE_EDITOR || DSH_ENABLE_HISTORY || DSH_ENABLE_COMPLETION
        line.cursor = 0U;
        line.command = 0;
        line.fd = 1;
#endif
#if DSH_ENABLE_EDITOR
        undo.words=undo_words;
        undo.state=0;
#endif
#if DSH_ENABLE_HISTORY
#if DSH_ENABLE_EDITOR
        nav.pos=-1;
        nav.step=0;
#else
        history_pos = -1;
#endif
#endif
#if DSH_ENABLE_COMPLETION
        tab_pending = 0;
#endif
        for (;;) {
                ch = dsys_readchar(0);
                if (ch == -2)
                        continue;
                if (ch < 0)
                        return -1;
#if DSH_ENABLE_COMPLETION
                if (ch != '\t')
                        tab_pending = 0;
#endif
                if (ch == '\r' || ch == '\n') {
                        (void)u_crlf(1);
#if DSH_ENABLE_HISTORY
                        if (!dsh_prompt_more) {
                                int expanded=dsh_history_expand(&dsh_input_line);
                                if (expanded<0) {
                                        dsh_diag_line("DSH: HISTORY NOT FOUND");
                                        return 1;
                                }
                                if (expanded) {
                                        unsigned int i;
                                        for(i=0U;i<dsh_input_line.len;++i)
                                                (void)u_putc(1,dsh_line_get(&dsh_input_line,i));
                                        (void)u_crlf(1);
                                }
                        }
                        dsh_history_add();
                        if (dsh_fd_status(st, 0) != 0)
                                return -1;
#endif
                        return 0;
                }
                if (ch == 003) {
                        /* Interactive DSH owns a RAW/no-echo TTY while it is
                         * editing, so the kernel deliberately does not turn
                         * Ctrl-C into a process event here.  Cancel the whole
                         * logical shell input locally.  Foreground children
                        * run in signal-enabled cooked mode and therefore keep
                        * the normal kernel Ctrl-C process-group semantics. */
                        dsh_line_clear(&dsh_input_line);
                        (void)u_puts(1, "^C");
                        (void)u_crlf(1);
                        return 1;
                }
#if DSH_ENABLE_HISTORY
                if (ch == 020 && line.command<=1) {
#if DSH_ENABLE_EDITOR
                        int rc=dsh_history_navigate(st,&line,&nav,0);
                        if(rc<0) return -1;
                        if(rc) undo.state=0;
#else
                        struct dsh_line recalled;
                        if(dsh_history_get((unsigned int)(history_pos+1),&recalled)) {
                                ++history_pos;
                                dsh_echo_replace_line(&recalled,&line.cursor);
                                line.command=0;
                        }
                        if(dsh_fd_status(st,0)!=0) return -1;
#endif
                        continue;
                }
#endif
                if (ch == 004) {        /* Ctrl-D: EOF on an empty line */
                        if (dsh_input_line.len == 0U)
                                return -1;
                        (void)u_putc(1, 007);
                        continue;
                }
#if DSH_ENABLE_COMPLETION
                if (ch == '\t') {
                        int cr;

                        cr = line.command ? 0 :
                            dsh_complete_tab(st,&line,tab_pending
#if DSH_ENABLE_EDITOR
                            ,&undo
#endif
                            );
                        if (dsh_fd_status(st, 0) != 0)
                                return -1;
                        if (cr == 2) {
                                tab_pending = 1;
                                continue;
                        }
                        tab_pending = 0;
                        if (!cr)
                                (void)u_putc(1, 007);
                        continue;
                }
#endif
#if DSH_ENABLE_EDITOR
                /* With completion disabled, TAB remains a word separator. */
                if (ch == '\t')
                        ch = ' ';
                {
                        int action=edcore_s6_key_undo(&line,dsh_input_line.words,
                            &dsh_input_line.len,DSH_LINE_MAX_CHARS,ch,&undo);
#if DSH_ENABLE_HISTORY
                        if(action>0) {
                                int rc=dsh_history_navigate(st,&line,&nav,action);
                                if(rc<0) return -1;
                                if(rc) undo.state=0;
                        } else
#endif
                        if(action) (void)u_putc(1,007);
                }
#else
                dsh_basic_key(ch);
#if DSH_ENABLE_HISTORY || DSH_ENABLE_COMPLETION
                line.cursor = dsh_input_line.len;
#endif
#endif
        }
}

/*
 * Pack a fixed uppercase SIXBIT-compatible C string into bounded shell-word
 * storage.
 */
static int
dsh_s6_literal(struct dsh_s6 *dst, const char *text)
{
        unsigned int i;

        /* All callers pass fixed uppercase SIXBIT-compatible literals.
         * Interactive/user-provided text uses the normal conversion path.
         * Avoid an unnecessary case test in this private helper.
         */
        dsh_s6_clear(dst);
        for (i = 0U; text[i] != 0; ++i) {
                if (dsh_s6_append(dst, (unsigned char)text[i]) != 0)
                        return -1;
        }
        return 0;
}

/*
 * Print the primary or continuation prompt, using the expanded template
 * when supported and available.
 */
void
dsh_put_prompt(struct dsh_state *st, unsigned int more)
{
#if !DSH_MINIMAL_PROFILE
        struct dsh_s6 name,pattern;
        const kword_t *value;
        unsigned int len;
#else
        (void)st;
#endif

#if DSH_ENABLE_HISTORY || DSH_ENABLE_COMPLETION
        dsh_prompt_more = more;
#endif
#if !DSH_MINIMAL_PROFILE
        if (dsh_s6_literal(&name, more ? "PS2" : "PS1") == 0) {
                value = dsh_var_view(st, &name, &len);
                dsh_s6_clear(&pattern);
                if (value != 0 && !dsh_s6_append_words(&pattern,len,value) &&
                    dsh_expand_prompt(st, &pattern, &name) == 0) {
                        (void)dsh_s6_put(1, &name);
                        return;
                }
        }
#endif
        (void)u_puts(1, more ? "> " : "# ");
}

/* Execute an existing optional login profile and report execution failure. */
static int
dsh_login_profile(struct dsh_state *st, const struct dsh_s6 *path)
{
        struct vfs_stat sb;
        kword_t packed[U_PATH_WORDS];
        int rc;

        if (dsh_s6_pack(path, packed, U_PATH_WORDS) != 0)
                return DSH_ERROR;
        if (dsys_stat(packed, &sb) != 0)
                return 0;               /* missing profiles are optional */
        rc = dsh_execute_file(st, path);
        if (rc == 0)
                return 0;
        (void)u_puts(2, "DSH: PROFILE: ");
        (void)dsh_s6_put(2, path);
        (void)u_crlf(2);
        return rc;
}

/*
 * Run system and HOME login profiles and retain the first nonzero profile
 * status.
 */
static void
dsh_login_profiles(struct dsh_state *st)
{
        struct dsh_s6 path;
        struct dsh_s6 home_name;
        const kword_t *home;
        unsigned int len;
        const char *suffix;
        unsigned int i;
        int profile_status;
        int rc;

        profile_status = 0;
        if (dsh_s6_literal(&path, "/CONFIG/DSH.PROFILE") == 0)
                profile_status = dsh_login_profile(st, &path);
        if (dsh_s6_literal(&home_name, "HOME") != 0)
                goto done;
        home = dsh_var_view(st, &home_name, &len);
        if (home == 0 || len == 0U)
                goto done;
        dsh_s6_clear(&path);
        if (dsh_s6_append_words(&path,len,home) != 0)
                goto done;
        suffix = "/.DSH.PROFILE";
        for (i = 0U; suffix[i] != 0; ++i)
                if (dsh_s6_append(&path, suffix[i]) != 0)
                        goto done;
        rc = dsh_login_profile(st, &path);
        if (rc != 0 && profile_status == 0)
                profile_status = rc;
done:
        if (profile_status != 0)
                st->status = (unsigned int)profile_status;
}

/* Enter RAW only after all mandatory startup loads have succeeded. */
int
dsh_interactive_enter_tty(void)
{
        return dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_RAW) ==
            (int)SYS_TTY_MODE_RAW ? 0 : 1;
}

/* Login profiles may execute scripts and thus require the pinned parser.
 * Do not call this continuation from a replaceable startup overlay. */
void
dsh_interactive_begin(struct dsh_state *st, int login, int interactive)
{
        if (login)
                dsh_login_profiles(st);
        if (interactive) {
#if DSH_ENABLE_HISTORY
                dsh_history_path_init(st);
#endif
                (void)u_puts(1, "DSH V1");
                (void)u_crlf(1);
        }
}
