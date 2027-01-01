/* Standard DSH owns transient REGSiX programs and execution workspace. */
#include "dsh.h"
#include "dsh_heap.h"
#include "dsh_regex.h"

static kword_t *
regex_alloc(unsigned int words,int optional)
{
#if DSH_ENABLE_HISTORY
        if(optional) return dsh_heap_try(words);
#else
        (void)optional;
#endif
        return dsh_heap_alloc(words);
}

void
dsh_regex_close(struct dsh_regex *rx)
{
        if(rx->work) dsh_heap_free(rx->work);
        if(rx->program.code) dsh_heap_free(rx->program.code);
        rx->work=0;
        rx->program.code=0;
}

/* Grow the caller-owned compilation budget only on REGSIX_SPACE.
 * Do not retain a partial program, and never retry a syntax error.
 * An optional history search must not evict records or grow APR. */
int
dsh_regex_open(struct dsh_regex *rx,const kword_t *pat,unsigned int len,
    int flags,int optional)
{
        unsigned int cap;
        int rc;

        rx->program.code=0;
        rx->work=0;
        rx->groups=0;
        if(len>REGSIX_MAX_PROGRAM_WORDS-2U) return REGSIX_SPACE;
        cap=len+2U;
        for(;;) {
                rx->program.code=regex_alloc(cap,optional);
                if(!rx->program.code) return REGSIX_SPACE;
                rx->program.capacity=cap;
                rc=regsix_comp(&rx->program,pat,len,flags);
                if(!rc) break;
                dsh_heap_free(rx->program.code);
                rx->program.code=0;
                if(rc!=REGSIX_SPACE || cap==REGSIX_MAX_PROGRAM_WORDS) return rc;
                cap*=2U;
                if(cap>REGSIX_MAX_PROGRAM_WORDS) cap=REGSIX_MAX_PROGRAM_WORDS;
        }
        if(flags&REGSIX_CAPTURE) rx->groups=regsix_groups(&rx->program);
        /* With no subgroups, the ordinary bitmap executor also returns
         * match[0]; do not reserve the unused capture queue workspace. */
        if(rx->groups) rx->words=regsix_capture_words(&rx->program,rx->groups);
        else rx->words=2U*((rx->program.used+35U)/36U);
        rx->work=regex_alloc(rx->words,optional);
        if(rx->work) return REGSIX_OK;
        dsh_regex_close(rx);
        return REGSIX_SPACE;
}

int
dsh_regex_exec(const struct dsh_regex *rx,const kword_t *text,unsigned int len,
    struct regsix_match *match)
{
        if(rx->groups)
                return regsix_captures(&rx->program,text,len,0U,match,
                    rx->groups,rx->work,rx->words);
        return regsix_exec(&rx->program,text,len,0U,match,rx->work,rx->words);
}

/* Emit a substring of a counted shell argument using the packed writer. */
static int
regex_output(const kword_t *text,unsigned int first,unsigned int length)
{
        kword_t part[DSH_S6_MAX_WORDS+1U];

        part[0]=length;
        u_s6_slice(part+1,text,first,length);
        return u_put_s6(1,part);
}

/* REGEX [-E] [-C | -S] [--] PATTERN SUBJECT [REPLACEMENT].
 * Exit status: 0 match, 1 no match, 2 invalid request or resource error.
 * Capture output is one numbered line per group, with offsets and text;
 * a substitution writes one record, changing the first match only. */
int
dsh_regex_command(unsigned int argc,kword_t **argv)
{
        struct dsh_regex rx;
        struct regsix_match match[REGSIX_MAX_CAPTURES+1U];
        const kword_t *text, *arg;
        kword_t *expanded;
        unsigned int i, len, groups, start, end;
        int flags=0, mode=0, rc, opt;

        for(i=1;i<argc;++i) {
                arg=argv[i];
                if(arg[0]!=2U || (arg[1]>>30U)!=015U) break;
                opt=(int)((arg[1]>>24U)&077U);
                if(opt==015) {++i;break;}
                if(opt=='E'-040) flags|=REGSIX_ERE;
                else if(!mode && (opt=='C'-040 || opt=='S'-040))
                        mode=opt;
                else return 2;
        }
        if(argc-i!=(mode=='S'-040?3U:2U)) return 2;
        if(mode) flags|=REGSIX_CAPTURE;
        rc=dsh_regex_open(&rx,argv[i]+1,argv[i][0],flags,0);
        if(rc!=REGSIX_OK) return 2;
        groups=rx.groups;
        text=argv[i+1]+1;
        len=(unsigned int)argv[i+1][0];
        rc=dsh_regex_exec(&rx,text,len,match);
        dsh_regex_close(&rx);
        if(rc==REGSIX_NOMATCH) {
                if(mode=='S'-040 &&
                    (u_put_s6(1,argv[i+1]) || u_crlf(1))) return 2;
                return 1;
        }
        if(rc!=REGSIX_OK) return 2;
        if(!mode) return 0;
        if(mode=='C'-040) {
                for(i=0;i<=groups;++i) {
                        if(u_put_uint(1,(kword_t)i) || u_putc(1,' ')) return 2;
                        if(match[i].start<0) {
                                if(u_putc(1,'-') || u_crlf(1)) return 2;
                                continue;
                        }
                        start=(unsigned int)match[i].start;
                        end=(unsigned int)match[i].end;
                        if(u_put_uint(1,start) || u_putc(1,' ') ||
                            u_put_uint(1,end) || u_putc(1,' ') ||
                            regex_output(text,start,end-start) || u_crlf(1))
                                return 2;
                }
                return 0;
        }
        start=(unsigned int)match[0].start;
        end=(unsigned int)match[0].end;
        expanded=dsh_heap_alloc(DSH_LINE_MAX_WORDS+1U);
        if(!expanded) return 2;
        rc=regsix_expand(expanded+1,DSH_LINE_MAX_CHARS-(len-end+start),
            argv[i+2]+1,argv[i+2][0],text,len,match,groups);
        if(rc>=0) {
                expanded[0]=(kword_t)rc;
                rc=(regex_output(text,0,start) || u_put_s6(1,expanded) ||
                    regex_output(text,end,len-end) || u_crlf(1))?2:0;
        } else rc=2;
        dsh_heap_free(expanded);
        return rc;
}
