/*
 * Streaming DSH grammar parser producing bounded postfix records in a
 * reusable heap-backed arena.
 */

#include "dsh_postfix.h"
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
        struct dsh_pull *input;
        unsigned int pos,ntokens,depth,kw;
        kword_t saved_header;
        /* Positive: live lookahead; zero: EOF; negative: reader/lexer error. */
        int status;
        kword_t *body;
        int capacity, words, pending;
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

        if (p->status<=0)
                return 1;
        if (stops == 0U)
                return 0;
        t = p->cursor;
        {
                unsigned int kw=p->kw;
                if(!kw && DSH_RECORD_TYPE(t)!=DSH_T_RPAREN)
                        return 0;
                return (stops & (1U<<kw))!=0U;
        }
}

/*
 * Ensure room for emitted words and pending headers, growing the arena in
 * place or relocating its live prefix with bounded slack.
 */
static int
pf_room(struct dsh_parser *p,int n)
{
        int need=p->words+p->pending+n,i;
        kword_t *body;
        if(need<=p->capacity) return 1;
        /* Bound allocation slack to 3 words. */
        need=(need+3)&~3;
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
        if (p->used>=p->max_nodes || !pf_room(p,1))
                return dsh_mark_error(p,DSH_E_OVERFLOW,DSH_PE_NONE);
        ++p->used;
        ++p->pending;
        return DSH_OK;
}

/* Fill span/count when the subtree closes and return its header index. */
static unsigned int
pf_finish(struct dsh_parser *p, unsigned int start, unsigned int count,
    kword_t h)
{
        unsigned int at=p->words++;
        p->body[at]=h|((kword_t)(at-start+1U)<<5U)|((kword_t)count<<15U);
        --p->pending;
        return at;
}

/*
 * Append a unary or binary postfix parent header using the child spans and
 * node counts.
 */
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
        *out=pf_finish(p,start,count,(kword_t)type);
        return DSH_OK;
}

/* Admit each token exactly once, including skipped tokens on a
 * rejected input unit. A saved header supplies the synthetic line
 * separator without copying a second lookahead record. */
static void
pf_next(struct dsh_parser *p)
{
        int n;
        unsigned int separator;
        if(p->saved_header) {
                p->cursor[0]=p->saved_header;
                p->saved_header=0;
                p->kw=dsh_record_kw(p->cursor);
                return;
        }
        for(;;) {
                /* A successful token always advances the line cursor. */
                separator=!p->pos && p->ntokens!=0U;
                n=dsh_lex_next(p->input->line,&p->pos,p->cursor);
                if(n>0) break;
                if(n<0) goto end;
                if(p->input->mode==2 || !p->depth) goto end;
                n=dsh_pull_line(p->input);
                if(n<0) goto end;
                p->pos=0;
        }
        p->ntokens+=1U+separator;
        if(p->ntokens>DSH_SCRIPT_MAX_TOKENS) {
                n=DSH_E_OVERFLOW;
                goto end;
        }
        p->kw=dsh_record_kw(p->cursor);
        if(separator) {
                p->saved_header=p->cursor[0];
                p->cursor[0]=(kword_t)DSH_T_SEMI<<DSH_RECORD_TYPE_SHIFT;
                p->kw=0U;
        }
        return;
end:
        p->status=n;
}

/* Consume a live matching keyword and report whether it was present. */
static int
dsh_accept_word(struct dsh_parser *p, unsigned int kw)
{
        if (p->status>0 && p->kw == kw) {
                if (kw>=DSH_K_FI && kw<=DSH_K_END && p->depth)
                        --p->depth;
                (void)pf_next(p);
                return 1;
        }
        return 0;
}

/* Require and consume a keyword, returning a syntax error on mismatch. */
static int
dsh_expect_word(struct dsh_parser *p,unsigned int kw)
{
        if(dsh_accept_word(p,kw))return DSH_OK;
        return DSH_E_SYNTAX;
}

/* Require and consume a token of the specified record type. */
static int
dsh_expect_token(struct dsh_parser *p,int type)
{
        if(p->status<=0 || DSH_RECORD_TYPE(p->cursor)!=type)
                return DSH_E_SYNTAX;
        (void)pf_next(p);
        return DSH_OK;
}

/* Output may overwrite consumed input, never unread records. */
static kword_t *
pf_gap(struct dsh_parser *p,int n,int tail)
{
        kword_t *dst;
        int i;
        if(!pf_room(p,n)) return 0;
        dst=p->body+p->words-tail;
        for(i=tail;i>0;--i) dst[i-1+n]=dst[i-1];
        p->words+=n;
        return dst;
}

/*
 * Insert a counted record before the reserved output tail and advance the
 * emitted word count.
 */
static int
pf_record_tail(struct dsh_parser *p,const kword_t *record,int tail)
{
        kword_t *dst=pf_gap(p,(int)dsh_record_words(record),tail);
        if(!dst) return DSH_E_OVERFLOW;
        (void)dsh_record_copy(record,dst);
        return DSH_OK;
}

#define pf_record(p,r) pf_record_tail(p,r,0)

/*
 * Copy the lookahead as a counted argument, consume it and increment the
 * header argument count on success.
 */
static int
dsh_take_arg(struct dsh_parser *p, kword_t *header)
{
        int rc = pf_record(p,p->cursor);
        pf_next(p);
        if (rc == DSH_OK) {
                *header += 1UL<<20U;

        }
        return rc;
}

/*
 * Collect bounded simple-command arguments, redirections and supported
 * substitution records before emitting the postfix header. Return the
 * header index on success, or a negative parser error.
 */
static int
dsh_parse_simple(struct dsh_parser *p, unsigned int stops)
{
        /* The span field is unused during collection. Keep the start
         * index there (bounded by PF62_MAX_WORDS), then replace it with
         * the real span before publishing the finished header. */
        kword_t h=DSH_N_SIMPLE|((kword_t)p->words<<5U);
        int tail=0;
        int rc;

        rc = pf_reserve(p);
        if (rc != DSH_OK)
                return rc;
        while (!dsh_at_stop(p, stops)) {
                int rtype = DSH_RECORD_TYPE(p->cursor);
                if (DSH_IS_REDIR(rtype)) {
                        unsigned int count = PF62_FLAGS(h) & DSH_REDIR_COUNT;
                        const kword_t *record = p->cursor;
                        kword_t *dest;
                        if (DSH_MINIMAL_PROFILE && rtype == DSH_T_HERE)
                                return DSH_E_SYNTAX;
                        if (count == DSH_REDIR_MAX) return DSH_E_OVERFLOW;
                        if (!DSH_IS_DUP(rtype)) {
                                pf_next(p);
                                if (p->status<=0 ||
                                    (rtype==DSH_T_HERE ?
                                     (DSH_RECORD_TYPE(p->cursor)!=DSH_T_HERE || !DSH_RECORD_QUOTED(p->cursor)) :
                                     DSH_RECORD_TYPE(p->cursor)!=DSH_T_WORD))
                                        return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
                                record = p->cursor;
                        }
                        int size=(int)dsh_record_words(record);
                        dest=pf_gap(p,size,0);
                        if(!dest) return DSH_E_OVERFLOW;
                        tail+=size;
                        (void)dsh_record_copy(record,dest);
                        dest[0] = (dest[0] & ~((kword_t)DSH_T_TYPE_MASK << DSH_RECORD_TYPE_SHIFT)) |
                            ((kword_t)rtype << DSH_RECORD_TYPE_SHIFT);
                        pf_next(p);
                        h += 1UL<<25U;
                        continue;
                }
                if (rtype == DSH_T_DOLLAR_LPAREN) {
                        unsigned int a;
                        struct dsh_s6 command;
                        int words;

                        /* One standalone unquoted substitution argument,
                         * containing a bounded simple worker command. */
                        if ((PF62_FLAGS(h) & DSH_SUBST_ARG) != 0U ||
                            PF62_ARGC(h) >= DSH_PARSE_MAX_WORDS)
                                return dsh_mark_error(p, DSH_E_SYNTAX,
                                    DSH_PE_WORD);
                        a = PF62_ARGC(h);
                        h |= (kword_t)(DSH_SUBST_ARG |
                            (a << 4U)) << 25U;
                        dsh_s6_clear(&command);
                        (void)pf_next(p);
                        while (p->status>0 &&
                            DSH_RECORD_TYPE(p->cursor) !=
                            DSH_T_RPAREN) {
                                const kword_t *t;

                                t = p->cursor;
                                if (DSH_RECORD_TYPE(t) != DSH_T_WORD ||
                                    DSH_RECORD_QUOTED(t))
                                        return dsh_mark_error(p,
                                            DSH_E_SYNTAX, DSH_PE_WORD);
                                /* An unquoted word is nonempty, so the
                                 * joined length also tracks the first part. */
                                if (command.len != 0U &&
                                    dsh_s6_append(&command, ' ') != 0)
                                        return DSH_E_OVERFLOW;
                                if (dsh_s6_append_record(&command, t) != 0)
                                        return DSH_E_OVERFLOW;
                                (void)pf_next(p);
                        }
                        if (command.len == 0U || p->status<=0)
                                return dsh_mark_error(p, DSH_E_SYNTAX,
                                    DSH_PE_RPAREN);
                        (void)pf_next(p);
                        /* The joined substitution has no mask lanes.
                         * Reserve its exact extent before direct packing. */
                        words = 1U + (command.len + 5U) / 6U;
                        {
                                kword_t *dest=pf_gap(p,words,tail);
                                if(!dest) return DSH_E_OVERFLOW;
                                (void)dsh_s6_pack(&command,dest,words);
                                dest[0] |= (kword_t)DSH_T_WORD<<DSH_RECORD_TYPE_SHIFT;
                        }
                        h += 1UL<<20U;

                        continue;
                }
                if (rtype != DSH_T_WORD)
                        break;
                {
                        unsigned int kw = p->kw;

                        if (kw == DSH_K_AND || kw == DSH_K_OR)
                                break;
                }
                if (PF62_ARGC(h) >= DSH_PARSE_MAX_WORDS)
                        return dsh_mark_error(p, DSH_E_OVERFLOW,
                            DSH_PE_WORD);
                if(pf_record_tail(p,p->cursor,tail)) return DSH_E_OVERFLOW;
                pf_next(p);
                h+=1UL<<20U;

        }
        if (PF62_ARGC(h) == 0U)
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_COMMAND);
        return (int)pf_finish(p,PF62_SPAN(h),1U,h&~(01777UL<<5U));
}

/*
 * Parse condition, THEN and optional ELSE lists through FI and emit the
 * conditional subtree header.
 */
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
        *out=pf_finish(p,start,p->used-used,(kword_t)DSH_N_IF|
            ((kword_t)(else_part!=DSH_NONE)<<25U));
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
        if(p->status<=0 || DSH_RECORD_TYPE(p->cursor)!=DSH_T_WORD)
                return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_WORD);
        rc=pf_reserve(p);
        if(rc!=DSH_OK)return rc;
        return dsh_take_arg(p,h);
}

/*
 * Collect bounded word arguments up to DO, rejecting nonword tokens and
 * excess arguments.
 */
static int
pf_args_to_do(struct dsh_parser *p,kword_t *h,int overflow)
{
        while(p->status>0 && p->kw!=DSH_K_DO) {
                if(DSH_RECORD_TYPE(p->cursor)!=DSH_T_WORD)
                        return dsh_mark_error(p,DSH_E_SYNTAX,DSH_PE_WORD);
                if(PF62_ARGC(*h)>=DSH_PARSE_MAX_WORDS)
                        return dsh_mark_error(p,overflow,DSH_PE_WORD);
                if(dsh_take_arg(p,h)!=DSH_OK)return DSH_E_OVERFLOW;
        }
        return DSH_OK;
}

static int pf_arm(struct dsh_parser *,unsigned int *);

/*
 * Parse named FOR, CASE or DEF constructs and their bodies or arms before
 * closing the postfix node.
 */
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
        if (type != DSH_N_DEF) {
                rc = dsh_expect_word(p, DSH_K_IN);
                if (rc != DSH_OK)
                        return rc;
                if(type==DSH_N_FOR) {
                        rc=pf_args_to_do(p,n,DSH_E_OVERFLOW);
                        if(rc!=DSH_OK)return rc;
                }
        }
        if(type==DSH_N_CASE) {
                if(p->status<=0 || p->kw==DSH_K_ESAC)
                        return DSH_E_SYNTAX;
                rc=pf_arm(p,&body);
                if(rc!=DSH_OK)return rc;
                rc=dsh_expect_word(p,DSH_K_ESAC);
        } else rc=dsh_parse_do_body(p,&body);
        if(rc!=DSH_OK)return rc;
        *out=pf_finish(p,start,p->used-used,h);
        return DSH_OK;
}

/* Parse the condition and DO/DONE body of a WHILE or UNTIL construct. */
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
        if(p->status>0 && p->kw!=DSH_K_ESAC) {
                rc=pf_arm(p,&next);
                if(rc!=DSH_OK)return rc;
                h|=1UL<<25U;
        }
        *out=pf_finish(p,start,p->used-used,h);
        return DSH_OK;
}

/* Parse a BEGIN/END command list and append its group header. */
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

/* Parse a parenthesized command list, requiring its closing token. */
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

/*
 * Dispatch lookahead to a compound-command parser or the simple-command
 * parser.
 */
static int
dsh_parse_command(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        const kword_t *t;

        if (dsh_at_stop(p, stops))
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_COMMAND);
        t = p->cursor;
        if(p->kw>=DSH_K_FI && p->kw<=DSH_K_END)
                return DSH_E_SYNTAX;
        /* Only a compound command in command position opens a unit. */
        if(p->kw>=DSH_K_IF && p->kw<=DSH_K_BEGIN) ++p->depth;
        switch (p->kw) {
        case DSH_K_IF: return dsh_parse_if(p, out);
        case DSH_K_FOR: return dsh_parse_named(p, out, DSH_N_FOR);
        case DSH_K_WHILE: return dsh_parse_loop(p, out, DSH_N_WHILE);
        case DSH_K_UNTIL: return dsh_parse_loop(p, out, DSH_N_UNTIL);
        case DSH_K_DEF: return dsh_parse_named(p, out, DSH_N_DEF);
        case DSH_K_CASE: return dsh_parse_named(p, out, DSH_N_CASE);
        case DSH_K_BEGIN: return dsh_parse_group(p, out);
        default: break;
        }
        if (DSH_RECORD_TYPE(t) == DSH_T_LPAREN)
                return dsh_parse_paren_group(p, out);
        {
                int rc=dsh_parse_simple(p,stops);
                if(rc<0) return rc;
                *out=(unsigned int)rc;
                return DSH_OK;
        }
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
                while(p->status>0 && DSH_RECORD_TYPE(p->cursor)==DSH_T_PIPE) {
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
                op=(int)p->kw;
                if(op==DSH_K_AND)op=DSH_N_AND;
                else if(op==DSH_K_OR)op=DSH_N_OR;
                else break;
                (void)pf_next(p);
        }
        *out=left;
        return DSH_OK;
}

/* Consume consecutive semicolon and background separator tokens. */
static void
pf_skip_separators(struct dsh_parser *p)
{
        while (p->status>0 &&
            (DSH_RECORD_TYPE(p->cursor) == DSH_T_SEMI ||
             DSH_RECORD_TYPE(p->cursor) == DSH_T_BG))
                (void)pf_next(p);
}

/*
 * Parse successive AND/OR units, wrapping background commands and linking
 * sequential lists until a stop token.
 */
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
                sep=p->status>0 ? DSH_RECORD_TYPE(p->cursor) : DSH_T_EOF;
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

/*
 * Parse a complete input unit under a node budget, draining remaining input
 * on grammar or resource failure before returning.
 */
int
dsh_parse_reader(struct dsh_pull *input,unsigned int max_nodes,
    unsigned int *root,unsigned int *used)
{
        struct dsh_parser p;
        int rc;
        p.input=input;
        p.pos=p.ntokens=p.depth=0;
        p.saved_header=0;
        p.status=1;
        p.body=input->script->tokens;
        p.capacity=p.words=p.pending=0;
        p.max_nodes=max_nodes;
        p.used=0;
        pf_next(&p);
        if(p.status<=0) {*used=0;return p.status;}
        rc=dsh_parse_list(&p,0U,root);
        if(!rc && p.status>0) rc=DSH_E_SYNTAX;
        /* Never execute before the entire old input unit is admitted.
         * Even on early grammar/resource failure, drain through its
         * remaining lexical records and continuation lines. */
        while(p.status>0) {
                /* On rejection, drain outstanding compound delimiters. */
                if(p.kw>=DSH_K_FI && p.kw<=DSH_K_END && p.depth)
                        --p.depth;
                else if(p.kw>=DSH_K_IF && p.kw<=DSH_K_BEGIN && p.depth)
                        ++p.depth;
                pf_next(&p);
        }
        if(p.status<0) return p.status;
        if(rc) return rc;
        *used=p.used;
        return DSH_OK;
}
