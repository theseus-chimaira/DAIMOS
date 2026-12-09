#include "dsh_postfix_v197.h"
#include "dsh_lex.h"
#include "dsh_heap.h"
/* Stop sets use the shared keyword ordinals; bit zero is reserved for
 * the nonword closing parenthesis. */
#define DSH_STOP_RPAREN 1U
#define DSH_STOP_THEN  (1U << DSH_K_THEN)
#define DSH_STOP_ELSE  (1U << DSH_K_ELSE)
#define DSH_STOP_FI    (1U << DSH_K_FI)
#define DSH_STOP_DO    (1U << DSH_K_DO)
#define DSH_STOP_DONE  (1U << DSH_K_DONE)
#define DSH_STOP_END   (1U << DSH_K_END)
#define DSH_STOP_ESAC  (1U << DSH_K_ESAC)
#define DSH_STOP_WHEN  (1U << DSH_K_WHEN)

struct dsh_parser {
        kword_t cursor[PF63_RECORD_WORDS];
        struct dsh_pull_v217 *input;
        unsigned int pos,line_started;
        kword_t saved_header;
        int bad_depth;
        int error;
        unsigned int remaining;
        kword_t *body;
        int capacity, words, pending;
        unsigned int arg_used;
        int max_nodes;
        int used;
};

static int dsh_parse_list(struct dsh_parser *p, unsigned int stops,
        unsigned int *out);

/* The compact resident dispatcher always supplies a null diagnostic. */
#define dsh_mark_error(p, code, expect) (code)

static int
dsh_at_stop(const struct dsh_parser *p, unsigned int stops)
{
        const kword_t *t;

        if (p->remaining == 0U)
                return 1;
        if (stops == 0U)
                return 0;
        t = p->cursor;
        if ((stops & DSH_STOP_RPAREN) != 0U &&
            DSH_RECORD_TYPE(t) == DSH_T_RPAREN)
                return 1;
        {
                unsigned int kw = dsh_record_kw(t);
                return kw != 0U && (stops & (1U << kw)) != 0U;
        }
}

static int
pf_room_v217(struct dsh_parser *p,int n)
{
        int need=p->words+p->pending+n,i;
        kword_t *body;
        if(need<=p->capacity) return 1;
        /* At most seven spare words, independent of input length.
         * PF62_MAX_WORDS is a multiple of eight. */
        need=(need+7)&~7;
        if(need>(int)PF62_MAX_WORDS) return 0;
        if(!dsh_heap_grow(p->body,need)) {
                body=dsh_heap_alloc(need);
                if(!body) return 0;
                for(i=0;i<p->words;++i) body[i]=p->body[i];
                dsh_heap_free(p->body);
                p->body=body;
                p->input->script->tokens=body;
        }
        p->capacity=need;
        return 1;
}

/* Reserve a header without writing it until its subtree is complete. */
static int
pf_reserve(struct dsh_parser *p)
{
        if (p->used>=p->max_nodes || !pf_room_v217(p,1))
                return dsh_mark_error(p,DSH_E_OVERFLOW,DSH_PE_NONE);
        ++p->used;
        ++p->pending;
        return DSH_OK;
}

/* Span/count fields are filled only once, when the subtree closes. */
static void
pf_finish(struct dsh_parser *p, unsigned int start, unsigned int count,
    kword_t h,unsigned int *out)
{
        *out=p->words;
        p->body[p->words]=h|
            ((kword_t)(p->words-start+1U)<<5U)|
            ((kword_t)count<<15U);
        ++p->words;
        --p->pending;
}

static int
dsh_link_node(struct dsh_parser *p,int type,unsigned int left,
    unsigned int right,unsigned int *out)
{
        kword_t h=p->body[left];
        unsigned int start=left+1U-PF62_SPAN(h);
        unsigned int count=1U+PF62_COUNT(h);
        int rc=pf_reserve(p);
        if(rc!=DSH_OK)return rc;
        if(right!=DSH_NONE)count+=PF62_COUNT(p->body[right]);
        pf_finish(p,start,count,(kword_t)type,out);
        return DSH_OK;
}

/* Admit each token exactly once, including skipped tokens on a
 * rejected input unit. A saved header supplies the synthetic line
 * separator without copying a second lookahead record. */
static void
pf_next(struct dsh_parser *p)
{
        struct dsh_script *script=p->input->script;
        int n;
        unsigned int separator,kw;
        if(p->saved_header) {
                p->cursor[0]=p->saved_header;
                p->saved_header=0;
                return;
        }
        for(;;) {
                n=dsh_lex_next_v216(p->input->line,&p->pos,p->cursor);
                if(n>0) break;
                if(n<0) goto end;
                if(p->bad_depth) {n=DSH_E_SYNTAX;goto end;}
                if(p->input->mode==2 || !script->depth) goto end;
                n=dsh_pull_line_v217(p->input);
                if(n<0) goto end;
                p->pos=p->line_started=0;
        }
        separator=!p->line_started && script->ntokens!=0U;
        script->ntokens+=1U+separator;
        if(script->ntokens>DSH_SCRIPT_MAX_TOKENS) {
                n=DSH_E_OVERFLOW;
                goto end;
        }
        p->line_started=1;
        if(p->input->mode!=2) {
                kw=dsh_record_kw(p->cursor);
                if(kw>=DSH_K_IF && kw<=DSH_K_BEGIN) ++script->depth;
                else if(kw>=DSH_K_FI && kw<=DSH_K_END) {
                        if(!script->depth) p->bad_depth=1;
                        else --script->depth;
                }
        }
        if(separator) {
                p->saved_header=p->cursor[0];
                p->cursor[0]=(kword_t)DSH_T_SEMI<<DSH_RECORD_TYPE_SHIFT;
        }
        return;
end:
        p->remaining=0;
        p->error=n;
}

static int
dsh_accept_word(struct dsh_parser *p, unsigned int kw)
{
        if (p->remaining != 0U && dsh_record_kw(p->cursor) == kw) {
                (void)pf_next(p);
                return 1;
        }
        return 0;
}

static int
dsh_expect_word(struct dsh_parser *p,unsigned int kw)
{
        if(dsh_accept_word(p,kw))return DSH_OK;
        return DSH_E_SYNTAX;
}

static int
dsh_expect_token(struct dsh_parser *p,int type)
{
        if(p->remaining==0U || DSH_RECORD_TYPE(p->cursor)!=type)
                return DSH_E_SYNTAX;
        (void)pf_next(p);
        return DSH_OK;
}

/* Output may overwrite consumed input, never unread records. */
static kword_t *
pf_gap_v216b(struct dsh_parser *p,int n,int tail)
{
        kword_t *dst;
        int i;
        if(!pf_room_v217(p,n)) return 0;
        dst=p->body+p->words-tail;
        for(i=tail;i>0;--i) dst[i-1+n]=dst[i-1];
        p->words+=n;
        return dst;
}

static int
pf_record_tail_v216b(struct dsh_parser *p,const kword_t *record,int tail)
{
        kword_t *dst=pf_gap_v216b(p,(int)dsh_record_words(record),tail);
        if(!dst) return DSH_E_OVERFLOW;
        (void)dsh_record_copy(record,dst);
        return DSH_OK;
}

#define pf_record(p,r) pf_record_tail_v216b(p,r,0)

static int
dsh_take_arg(struct dsh_parser *p, kword_t *header)
{
        int rc = pf_record(p,p->cursor);
        pf_next(p);
        if (rc == DSH_OK) {
                *header += 1UL<<20U;
                ++p->arg_used;
        }
        return rc;
}

static int
dsh_parse_simple(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        unsigned int start=p->words;
        kword_t h=DSH_N_SIMPLE, *n=&h;
        int tail=0;
        int rc;

        rc = pf_reserve(p);
        if (rc != DSH_OK)
                return rc;
        while (!dsh_at_stop(p, stops)) {
                int rtype = DSH_RECORD_TYPE(p->cursor);
                if (DSH_IS_REDIR(rtype)) {
                        unsigned int count = PF62_FLAGS(*n) & DSH_REDIR_COUNT;
                        const kword_t *record = p->cursor;
                        kword_t *dest;
                        if (DSH_MINIMAL_PROFILE && rtype == DSH_T_HERE)
                                return DSH_E_SYNTAX;
                        if (count == DSH_REDIR_MAX) return DSH_E_OVERFLOW;
                        if (!DSH_IS_DUP(rtype)) {
                                pf_next(p);
                                if (!p->remaining ||
                                    (rtype==DSH_T_HERE ?
                                     (DSH_RECORD_TYPE(p->cursor)!=DSH_T_HERE || !DSH_RECORD_QUOTED(p->cursor)) :
                                     DSH_RECORD_TYPE(p->cursor)!=DSH_T_WORD))
                                        return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
                                record = p->cursor;
                        }
                        int size=(int)dsh_record_words(record);
                        dest=pf_gap_v216b(p,size,0);
                        if(!dest) return DSH_E_OVERFLOW;
                        tail+=size;
                        (void)dsh_record_copy(record,dest);
                        pf_next(p);
                        dest[0] = (dest[0] & ~((kword_t)DSH_T_TYPE_MASK << DSH_RECORD_TYPE_SHIFT)) |
                            ((kword_t)rtype << DSH_RECORD_TYPE_SHIFT);
                        *n += 1UL<<25U;
                        continue;
                }
                if (rtype == DSH_T_DOLLAR_LPAREN) {
                        unsigned int a;
                        unsigned int parts;
                        struct dsh_s6 command;
                        int words;

                        /* One standalone unquoted substitution argument,
                         * containing a bounded simple worker command. */
                        if ((PF62_FLAGS(*n) & DSH_SUBST_ARG) != 0U ||
                            PF62_ARGC(*n) >= DSH_PARSE_MAX_WORDS)
                                return dsh_mark_error(p, DSH_E_SYNTAX,
                                    DSH_PE_WORD);
                        a = PF62_ARGC(*n);
                        dsh_s6_clear(&command);
                        *n |= (kword_t)(DSH_SUBST_ARG |
                            (a << 4U)) << 25U;
                        (void)pf_next(p);
                        parts = 0U;
                        while (p->remaining != 0U &&
                            DSH_RECORD_TYPE(p->cursor) !=
                            DSH_T_RPAREN) {
                                const kword_t *t;

                                t = p->cursor;
                                if (DSH_RECORD_TYPE(t) != DSH_T_WORD ||
                                    DSH_RECORD_QUOTED(t))
                                        return dsh_mark_error(p,
                                            DSH_E_SYNTAX, DSH_PE_WORD);
                                if (parts++ != 0U &&
                                    dsh_s6_append(&command, ' ') != 0)
                                        return DSH_E_OVERFLOW;
                                if (dsh_s6_append_record(&command, t) != 0)
                                        return DSH_E_OVERFLOW;
                                (void)pf_next(p);
                        }
                        if (parts == 0U || p->remaining == 0U)
                                return dsh_mark_error(p, DSH_E_SYNTAX,
                                    DSH_PE_RPAREN);
                        (void)pf_next(p);
                        /* The joined substitution has no mask lanes.
                         * Reserve its exact extent before direct packing. */
                        words = 1U + (command.len + 5U) / 6U;
                        {
                                kword_t *dest=pf_gap_v216b(p,words,tail);
                                if(!dest) return DSH_E_OVERFLOW;
                                (void)dsh_s6_pack(&command,dest,words);
                                dest[0] |= (kword_t)DSH_T_WORD<<DSH_RECORD_TYPE_SHIFT;
                        }
                        *n += 1UL<<20U;
                        ++p->arg_used;
                        continue;
                }
                if (rtype != DSH_T_WORD)
                        break;
                {
                        unsigned int kw = dsh_record_kw(p->cursor);

                        if (kw == DSH_K_AND || kw == DSH_K_OR)
                                break;
                }
                if (PF62_ARGC(*n) >= DSH_PARSE_MAX_WORDS)
                        return dsh_mark_error(p, DSH_E_OVERFLOW,
                            DSH_PE_WORD);
                if(pf_record_tail_v216b(p,p->cursor,tail)) return DSH_E_OVERFLOW;
                pf_next(p);
                *n+=1UL<<20U;
                ++p->arg_used;
        }
        if (PF62_ARGC(*n) == 0U)
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_COMMAND);
        pf_finish(p,start,1U,h,out);
        return DSH_OK;
}

static int
dsh_parse_if(struct dsh_parser *p, unsigned int *out)
{
        unsigned int start=p->words, used=p->used;
        unsigned int cond;
        unsigned int then_part;
        unsigned int else_part;
        int rc;

        (void)pf_next(p);
        rc = dsh_parse_list(p, DSH_STOP_THEN, &cond);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_expect_word(p, DSH_K_THEN);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_parse_list(p, DSH_STOP_ELSE | DSH_STOP_FI, &then_part);
        if (rc != DSH_OK)
                return rc;
        else_part = DSH_NONE;
        if (dsh_accept_word(p, DSH_K_ELSE)) {
                rc = dsh_parse_list(p, DSH_STOP_FI, &else_part);
                if (rc != DSH_OK)
                        return rc;
        }
        rc = dsh_expect_word(p, DSH_K_FI);
        if (rc != DSH_OK)
                return rc;
        rc = pf_reserve(p);
        if (rc != DSH_OK)
                return rc;
        pf_finish(p,start,p->used-used,(kword_t)DSH_N_IF|
            ((kword_t)(else_part!=DSH_NONE)<<25U),out);
        return DSH_OK;
}

/* Common DO/list/DONE sequence; callers retain their reservation point. */
static int
dsh_parse_do_body(struct dsh_parser *p,unsigned int *body)
{
        int rc=dsh_expect_word(p,DSH_K_DO);
        if(rc==DSH_OK)rc=dsh_parse_list(p,DSH_STOP_DONE,body);
        if(rc==DSH_OK)rc=dsh_expect_word(p,DSH_K_DONE);
        return rc;
}

/* Consume opening keyword, require the first operand, then reserve. */
static int
pf_named_first(struct dsh_parser *p,kword_t *h)
{
        int rc;
        (void)pf_next(p);
        if(p->remaining==0U || DSH_RECORD_TYPE(p->cursor)!=DSH_T_WORD)
                return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_WORD);
        rc=pf_reserve(p);
        if(rc!=DSH_OK)return rc;
        return dsh_take_arg(p,h);
}

static int
pf_args_to_do(struct dsh_parser *p,kword_t *h,int overflow)
{
        while(p->remaining != 0U && dsh_record_kw(p->cursor)!=DSH_K_DO) {
                if(DSH_RECORD_TYPE(p->cursor)!=DSH_T_WORD)
                        return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_WORD);
                if(PF62_ARGC(*h)>=DSH_PARSE_MAX_WORDS)
                        return dsh_mark_error(p,overflow,DSH_PE_WORD);
                if(dsh_take_arg(p,h)!=DSH_OK)return DSH_E_OVERFLOW;
        }
        return DSH_OK;
}

static int
dsh_parse_named(struct dsh_parser *p, unsigned int *out, int type)
{
        unsigned int start=p->words, used=p->used;
        kword_t h=type;
        unsigned int body;
        kword_t *n=&h;
        int rc;

        rc=pf_named_first(p,n);
        if(rc!=DSH_OK)return rc;
        if (type == DSH_N_FOR) {
                rc = dsh_expect_word(p, DSH_K_IN);
                if (rc != DSH_OK)
                        return rc;
                rc=pf_args_to_do(p,n,DSH_E_OVERFLOW);
                if(rc!=DSH_OK)return rc;
        }
        rc=dsh_parse_do_body(p,&body);
        if(rc!=DSH_OK)return rc;
        pf_finish(p,start,p->used-used,h,out);
        return DSH_OK;
}

static int
dsh_parse_loop(struct dsh_parser *p, unsigned int *out, int type)
{
        unsigned int cond;
        unsigned int body;
        int rc;

        (void)pf_next(p);
        rc = dsh_parse_list(p, DSH_STOP_DO, &cond);
        if (rc != DSH_OK)
                return rc;
        rc=dsh_parse_do_body(p,&body);
        if(rc!=DSH_OK)return rc;
        return dsh_link_node(p, type, cond, body, out);
}

/* Parse an arm at the same reservation point as V54. Its successor
 * is emitted before closing the current arm. The global 16-node
 * budget bounds this recursion, including malformed input. */
static int
pf_arm(struct dsh_parser *p,unsigned int *out)
{
        unsigned int start=p->words,body,next,used=p->used;
        kword_t h=DSH_N_CASE_ARM;
        int rc;
        if(!dsh_accept_word(p,DSH_K_WHEN))
                return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_WORD);
        rc=pf_reserve(p);
        if(rc!=DSH_OK)return rc;
        rc=pf_args_to_do(p,&h,DSH_E_SYNTAX);
        if(rc!=DSH_OK)return rc;
        if(!PF62_ARGC(h))
                return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_WORD);
        rc=dsh_expect_word(p,DSH_K_DO);
        if(rc!=DSH_OK)return rc;
        rc=dsh_parse_list(p,DSH_STOP_WHEN|DSH_STOP_ESAC,&body);
        if(rc!=DSH_OK)return rc;
        if(p->remaining != 0U && dsh_record_kw(p->cursor)!=DSH_K_ESAC) {
                rc=pf_arm(p,&next);
                if(rc!=DSH_OK)return rc;
                h|=1UL<<25U;
        }
        pf_finish(p,start,p->used-used,h,out);
        return DSH_OK;
}

static int
dsh_parse_case(struct dsh_parser *p,unsigned int *out)
{
        unsigned int start=p->words,arm,used=p->used;
        kword_t h=DSH_N_CASE;
        int rc;
        rc=pf_named_first(p,&h);
        if(rc!=DSH_OK)return rc;
        rc=dsh_expect_word(p,DSH_K_IN);
        if(rc!=DSH_OK)return rc;
        if(p->remaining == 0U || dsh_record_kw(p->cursor)==DSH_K_ESAC)
                return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_WORD);
        rc=pf_arm(p,&arm);
        if(rc!=DSH_OK)return rc;
        rc=dsh_expect_word(p,DSH_K_ESAC);
        if(rc!=DSH_OK)return rc;
        pf_finish(p,start,p->used-used,h,out);
        return DSH_OK;
}

static int
dsh_parse_group(struct dsh_parser *p, unsigned int *out)
{
        unsigned int body;
        int rc;

        (void)pf_next(p);
        rc = dsh_parse_list(p, DSH_STOP_END, &body);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_expect_word(p, DSH_K_END);
        if (rc != DSH_OK)
                return rc;
        return dsh_link_node(p, DSH_N_GROUP, body, DSH_NONE, out);
}

static int
dsh_parse_paren_group(struct dsh_parser *p, unsigned int *out)
{
        int rc;

        (void)pf_next(p);
        rc = dsh_parse_list(p, DSH_STOP_RPAREN, out);
        if (rc != DSH_OK)
                return rc;
        return dsh_expect_token(p, DSH_T_RPAREN);
}

static int
dsh_parse_command(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        const kword_t *t;

        if (dsh_at_stop(p, stops))
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_COMMAND);
        t = p->cursor;
        switch (dsh_record_kw(t)) {
        case DSH_K_IF: return dsh_parse_if(p, out);
        case DSH_K_FOR: return dsh_parse_named(p, out, DSH_N_FOR);
        case DSH_K_WHILE: return dsh_parse_loop(p, out, DSH_N_WHILE);
        case DSH_K_UNTIL: return dsh_parse_loop(p, out, DSH_N_UNTIL);
        case DSH_K_DEF: return dsh_parse_named(p, out, DSH_N_DEF);
        case DSH_K_CASE: return dsh_parse_case(p, out);
        case DSH_K_BEGIN: return dsh_parse_group(p, out);
        default: break;
        }
        if (DSH_RECORD_TYPE(t) == DSH_T_LPAREN)
                return dsh_parse_paren_group(p, out);
        return dsh_parse_simple(p, stops, out);
}

/* Parse a pipeline, optionally negated as a whole, then left-associate
 * AND/OR chains. Keep the same reservation order at each reduction. */
static int
dsh_parse_andor(struct dsh_parser *p,unsigned int stops,unsigned int *out)
{
        unsigned int left=0U, pipe, right;
        int op=DSH_N_EMPTY, rc, negate;
        for (;;) {
                negate=dsh_accept_word(p,DSH_K_NOT);
                rc=dsh_parse_command(p,stops,&pipe);
                if(rc!=DSH_OK)return rc;
                while(p->remaining!=0U && DSH_RECORD_TYPE(p->cursor)==DSH_T_PIPE) {
                        (void)pf_next(p);
                        rc=dsh_parse_command(p,stops,&right);
                        if(rc!=DSH_OK)return rc;
                        rc=dsh_link_node(p,DSH_N_PIPE,pipe,right,&pipe);
                        if(rc!=DSH_OK)return rc;
                }
                if(negate) {
                        rc=dsh_link_node(p,DSH_N_NOT,pipe,DSH_NONE,&pipe);
                        if(rc!=DSH_OK)return rc;
                }
                if(op==DSH_N_EMPTY)left=pipe;
                else {
                        rc=dsh_link_node(p,op,left,pipe,&left);
                        if(rc!=DSH_OK)return rc;
                }
                if(dsh_at_stop(p,stops))break;
                op=(int)dsh_record_kw(p->cursor);
                if(op==DSH_K_AND)op=DSH_N_AND;
                else if(op==DSH_K_OR)op=DSH_N_OR;
                else break;
                (void)pf_next(p);
        }
        *out=left;
        return DSH_OK;
}

static void
pf_skip_separators(struct dsh_parser *p)
{
        while (p->remaining != 0U &&
            (DSH_RECORD_TYPE(p->cursor) == DSH_T_SEMI ||
             DSH_RECORD_TYPE(p->cursor) == DSH_T_BG))
                (void)pf_next(p);
}

static int
dsh_parse_list(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        unsigned int result=DSH_NONE,current;
        int rc,sep;
        pf_skip_separators(p);
        if(dsh_at_stop(p,stops))
                return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_COMMAND);
        for (;;) {
                rc=dsh_parse_andor(p,stops,&current);
                if(rc!=DSH_OK)return rc;
                sep=p->remaining ? DSH_RECORD_TYPE(p->cursor) : DSH_T_EOF;
                if(sep==DSH_T_SEMI || sep==DSH_T_BG) {
                        (void)pf_next(p);
                        if(sep==DSH_T_BG) {
                                rc=dsh_link_node(p,DSH_N_BG,current,DSH_NONE,&current);
                                if(rc!=DSH_OK)return rc;
                        }
                } else if(!dsh_at_stop(p,stops))break;
                if(result==DSH_NONE)result=current;
                else {
                        rc=dsh_link_node(p,DSH_N_LIST,result,current,&result);
                        if(rc!=DSH_OK)return rc;
                }
                if(sep!=DSH_T_SEMI && sep!=DSH_T_BG)break;
                pf_skip_separators(p);
                if(dsh_at_stop(p,stops))break;
        }
        *out=result;
        return DSH_OK;
}

int
dsh_parse_reader_v217(struct dsh_pull_v217 *input,unsigned int max_nodes,
    unsigned int *root,unsigned int *used)
{
        struct dsh_parser p;
        int rc;
        p.input=input;
        p.pos=p.line_started=0;
        p.saved_header=0;
        p.bad_depth=p.error=0;
        p.remaining=1;
        p.body=input->script->tokens;
        p.capacity=p.words=p.pending=0;
        p.max_nodes=max_nodes;
        p.used=p.arg_used=0;
        pf_next(&p);
        if(!p.remaining) {*used=0;return p.error;}
        rc=dsh_parse_list(&p,0U,root);
        if(!rc && p.remaining) rc=DSH_E_SYNTAX;
        /* Never execute before the entire old input unit is admitted.
         * Even on early grammar/resource failure, drain through its
         * remaining lexical records and continuation lines. */
        while(p.remaining) pf_next(&p);
        if(p.error) return p.error;
        if(rc) return rc;
        *used=p.used;
        return DSH_OK;
}
