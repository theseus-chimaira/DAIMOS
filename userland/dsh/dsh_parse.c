#include "dsh_parse.h"
#include "dsh_lex.h"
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
        const dsh_record *tokens;
        unsigned int ntokens;
        unsigned int pos;
        struct dsh_node *nodes;
        unsigned int max_nodes;
        unsigned int used;
        dsh_record *args;
        struct dsh_parse_diag *diag;
};

static int dsh_parse_list(struct dsh_parser *p, unsigned int stops,
        unsigned int *out);

void
dsh_parse_diag_clear(struct dsh_parse_diag *diag)
{
        if (diag == 0)
                return;
        diag->code = DSH_OK;
        diag->token = 0;
        diag->expect = DSH_PE_NONE;
}

static int
dsh_mark_error(struct dsh_parser *p, int code, unsigned int expect)
{
        if (p != 0 && p->diag != 0 && p->diag->code == DSH_OK) {
                p->diag->code = code;
                p->diag->token = p->pos;
                p->diag->expect = expect;
        }
        return code;
}

void
dsh_node_clear(struct dsh_node *n, int type)
{
        n->type = type;
        n->child[DSH_CHILD_LEFT] = DSH_NONE;
        n->child[DSH_CHILD_RIGHT] = DSH_NONE;
        n->child[DSH_CHILD_EXTRA] = type == DSH_N_SIMPLE ? 0U : DSH_NONE;
        n->argc = 0U;
        n->redir[0] = 0;
        n->redir[1] = 0;
        n->redir[2] = 0;
        n->args = 0;
}

static unsigned int
dsh_expect_id_kw(unsigned int kw)
{
        switch (kw) {
        case DSH_K_THEN:
                return DSH_PE_THEN;
        case DSH_K_ELSE:
                return DSH_PE_ELSE;
        case DSH_K_FI:
                return DSH_PE_FI;
        case DSH_K_IN:
                return DSH_PE_IN;
        case DSH_K_DO:
                return DSH_PE_DO;
        case DSH_K_DONE:
                return DSH_PE_DONE;
        case DSH_K_END:
                return DSH_PE_END;
        case DSH_K_ESAC:
                return DSH_PE_ESAC;
        default:
                return DSH_PE_WORD;
        }
}

static int
dsh_at_stop(const struct dsh_parser *p, unsigned int stops)
{
        const kword_t *t;

        if (p->pos >= p->ntokens)
                return 1;
        if (stops == 0U)
                return 0;
        t = p->tokens[p->pos];
        if ((stops & DSH_STOP_RPAREN) != 0U &&
            DSH_RECORD_TYPE(t) == DSH_T_RPAREN)
                return 1;
        {
                unsigned int kw = dsh_record_kw(t);
                return kw != 0U && (stops & (1U << kw)) != 0U;
        }
}

static int
dsh_alloc_node(struct dsh_parser *p, int type, unsigned int *out)
{
        if (p == 0 || out == 0)
                return DSH_E_ARG;
        if (p->used >= p->max_nodes)
                return dsh_mark_error(p, DSH_E_OVERFLOW, DSH_PE_NONE);
        *out = p->used;
        {
                struct dsh_node *n = &p->nodes[p->used];
                dsh_node_clear(n, type);
                n->args = p->args;
        }
        p->used++;
        return DSH_OK;
}

/* Allocate a completed binary/unary AST node at the same point in
 * the grammar as the old repeated allocation sequences. */
static int
dsh_link_node(struct dsh_parser *p, int type, unsigned int left,
    unsigned int right, unsigned int *out)
{
        int rc;

        rc = dsh_alloc_node(p, type, out);
        if (rc == DSH_OK) {
                p->nodes[*out].child[DSH_CHILD_LEFT] = left;
                p->nodes[*out].child[DSH_CHILD_RIGHT] = right;
        }
        return rc;
}

static int
dsh_expect_word(struct dsh_parser *p, unsigned int kw)
{
        if (p->pos >= p->ntokens || dsh_record_kw(p->tokens[p->pos]) != kw)
                return dsh_mark_error(p, DSH_E_SYNTAX,
                    dsh_expect_id_kw(kw));
        p->pos++;
        return DSH_OK;
}

static int
dsh_expect_token(struct dsh_parser *p, int type, unsigned int expect)
{
        if (p->pos >= p->ntokens ||
            DSH_RECORD_TYPE(p->tokens[p->pos]) != type)
                return dsh_mark_error(p, DSH_E_SYNTAX, expect);
        p->pos++;
        return DSH_OK;
}

static int
dsh_accept_word(struct dsh_parser *p, unsigned int kw)
{
        if (p->pos < p->ntokens && dsh_record_kw(p->tokens[p->pos]) == kw) {
                p->pos++;
                return 1;
        }
        return 0;
}

/* Consume exactly one token. Source and destination are either the
 * same record or disjoint; no type punning or overlapping field copy. */
static void
dsh_take_arg(struct dsh_parser *p, struct dsh_node *n)
{
        *p->args++ = p->tokens[p->pos++];
        ++n->argc;
}

static int
dsh_parse_simple(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        unsigned int node;
        struct dsh_node *n;
        int rc;

        rc = dsh_alloc_node(p, DSH_N_SIMPLE, &node);
        if (rc != DSH_OK)
                return rc;
        n = &p->nodes[node];
        while (p->pos < p->ntokens && !dsh_at_stop(p, stops)) {
                if (DSH_IS_REDIR(DSH_RECORD_TYPE(p->tokens[p->pos]))) {
                        kword_t *record = p->tokens[p->pos++];
                        unsigned int path = n->child[DSH_NODE_FLAGS] & DSH_REDIR_COUNT;
                        int rtype = DSH_RECORD_TYPE(record);
                        if (DSH_MINIMAL_PROFILE && rtype == DSH_T_HERE)
                                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
                        if (path == DSH_REDIR_MAX)
                                return dsh_mark_error(p, DSH_E_OVERFLOW, DSH_PE_WORD);
                        if (!DSH_IS_DUP(rtype)) {
                                if (p->pos >= p->ntokens ||
                                    (rtype==DSH_T_HERE ?
                                     (DSH_RECORD_TYPE(p->tokens[p->pos])!=DSH_T_HERE || !DSH_RECORD_QUOTED(p->tokens[p->pos])) :
                                     DSH_RECORD_TYPE(p->tokens[p->pos])!=DSH_T_WORD))
                                        return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
                                record = p->tokens[p->pos++];
                                record[0] = (record[0] & ~((kword_t)DSH_T_TYPE_MASK <<
                                    DSH_RECORD_TYPE_SHIFT)) | ((kword_t)rtype << DSH_RECORD_TYPE_SHIFT);
                        }
                        n->redir[path] = record;
                        ++n->child[DSH_NODE_FLAGS];
                        continue;
                }
                if (DSH_RECORD_TYPE(p->tokens[p->pos]) ==
                    DSH_T_DOLLAR_LPAREN) {
                        unsigned int a;
                        unsigned int parts;
                        struct dsh_token command;
                        dsh_record dest;

                        /* One standalone unquoted substitution argument,
                         * containing a bounded simple worker command. */
                        if ((n->child[DSH_NODE_FLAGS] & DSH_SUBST_ARG) != 0U ||
                            n->argc >= DSH_PARSE_MAX_WORDS)
                                return dsh_mark_error(p, DSH_E_SYNTAX,
                                    DSH_PE_WORD);
                        a = n->argc;
                        dsh_token_clear(&command);
                        command.type = DSH_T_WORD;
                        dest = p->tokens[p->pos];
                        n->child[DSH_NODE_FLAGS] |= DSH_SUBST_ARG |
                            (a << DSH_SUBST_SHIFT);
                        ++p->pos;
                        parts = 0U;
                        while (p->pos < p->ntokens &&
                            DSH_RECORD_TYPE(p->tokens[p->pos]) !=
                            DSH_T_RPAREN) {
                                const kword_t *t;

                                t = p->tokens[p->pos];
                                if (DSH_RECORD_TYPE(t) != DSH_T_WORD ||
                                    DSH_RECORD_QUOTED(t))
                                        return dsh_mark_error(p,
                                            DSH_E_SYNTAX, DSH_PE_WORD);
                                if (parts++ != 0U &&
                                    dsh_s6_append(&command.text, ' ') != 0)
                                        return DSH_E_OVERFLOW;
                                if (dsh_s6_append_record(&command.text, t) != 0)
                                        return DSH_E_OVERFLOW;
                                ++p->pos;
                        }
                        if (parts == 0U || p->pos >= p->ntokens)
                                return dsh_mark_error(p, DSH_E_SYNTAX,
                                    DSH_PE_RPAREN);
                        ++p->pos;
                        /* The consumed operator/words/closing delimiter
                         * provide more words than the joined counted text.
                         * No unread token is overwritten. */
                        (void)dsh_record_pack(&command, dest);
                        *p->args++ = dest;
                        ++n->argc;
                        continue;
                }
                if (DSH_RECORD_TYPE(p->tokens[p->pos]) != DSH_T_WORD)
                        break;
                {
                        unsigned int kw = dsh_record_kw(p->tokens[p->pos]);

                        if (kw == DSH_K_AND || kw == DSH_K_OR)
                                break;
                }
                if (n->argc >= DSH_PARSE_MAX_WORDS)
                        return dsh_mark_error(p, DSH_E_OVERFLOW,
                            DSH_PE_WORD);
                dsh_take_arg(p, n);
        }
        if (n->argc == 0U)
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_COMMAND);
        *out = node;
        return DSH_OK;
}

static int
dsh_parse_if(struct dsh_parser *p, unsigned int *out)
{
        unsigned int node;
        unsigned int cond;
        unsigned int then_part;
        unsigned int else_part;
        int rc;

        p->pos++;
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
        rc = dsh_alloc_node(p, DSH_N_IF, &node);
        if (rc != DSH_OK)
                return rc;
        p->nodes[node].child[DSH_CHILD_LEFT] = cond;
        p->nodes[node].child[DSH_CHILD_RIGHT] = then_part;
        p->nodes[node].child[DSH_CHILD_EXTRA] = else_part;
        *out = node;
        return DSH_OK;
}

static int
dsh_parse_for(struct dsh_parser *p, unsigned int *out)
{
        unsigned int node;
        unsigned int body;
        struct dsh_node *n;
        int rc;

        p->pos++;
        if (p->pos >= p->ntokens ||
            DSH_RECORD_TYPE(p->tokens[p->pos]) != DSH_T_WORD)
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
        rc = dsh_alloc_node(p, DSH_N_FOR, &node);
        if (rc != DSH_OK)
                return rc;
        n = &p->nodes[node];
        dsh_take_arg(p, n);
        rc = dsh_expect_word(p, DSH_K_IN);
        if (rc != DSH_OK)
                return rc;
        while (p->pos < p->ntokens && dsh_record_kw(p->tokens[p->pos]) != DSH_K_DO) {
                if (DSH_RECORD_TYPE(p->tokens[p->pos]) != DSH_T_WORD)
                        return dsh_mark_error(p, DSH_E_SYNTAX,
                            DSH_PE_WORD);
                if (n->argc >= DSH_PARSE_MAX_WORDS)
                        return dsh_mark_error(p, DSH_E_OVERFLOW,
                            DSH_PE_WORD);
                dsh_take_arg(p, n);
        }
        rc = dsh_expect_word(p, DSH_K_DO);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_parse_list(p, DSH_STOP_DONE, &body);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_expect_word(p, DSH_K_DONE);
        if (rc != DSH_OK)
                return rc;
        n->child[DSH_CHILD_LEFT] = body;
        *out = node;
        return DSH_OK;
}

static int
dsh_parse_loop(struct dsh_parser *p, unsigned int *out, int type)
{
        unsigned int cond;
        unsigned int body;
        int rc;

        p->pos++;
        rc = dsh_parse_list(p, DSH_STOP_DO, &cond);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_expect_word(p, DSH_K_DO);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_parse_list(p, DSH_STOP_DONE, &body);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_expect_word(p, DSH_K_DONE);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_link_node(p, type, cond, body, out);
        if (rc != DSH_OK)
                return rc;
        return DSH_OK;
}

static int
dsh_parse_def(struct dsh_parser *p, unsigned int *out)
{
        unsigned int node;
        unsigned int body;
        int rc;

        p->pos++;
        if (p->pos >= p->ntokens ||
            DSH_RECORD_TYPE(p->tokens[p->pos]) != DSH_T_WORD)
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
        rc = dsh_alloc_node(p, DSH_N_DEF, &node);
        if (rc != DSH_OK)
                return rc;
        dsh_take_arg(p, &p->nodes[node]);
        rc = dsh_expect_word(p, DSH_K_DO);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_parse_list(p, DSH_STOP_DONE, &body);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_expect_word(p, DSH_K_DONE);
        if (rc != DSH_OK)
                return rc;
        p->nodes[node].child[DSH_CHILD_LEFT] = body;
        *out = node;
        return DSH_OK;
}

static int
dsh_parse_case(struct dsh_parser *p, unsigned int *out)
{
        unsigned int node;
        unsigned int arm;
        unsigned int body;
        unsigned int first_arm;
        unsigned int prev_arm;
        struct dsh_node *a;
        int rc;

        p->pos++;
        if (p->pos >= p->ntokens ||
            DSH_RECORD_TYPE(p->tokens[p->pos]) != DSH_T_WORD)
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
        rc = dsh_alloc_node(p, DSH_N_CASE, &node);
        if (rc != DSH_OK)
                return rc;
        dsh_take_arg(p, &p->nodes[node]);
        rc = dsh_expect_word(p, DSH_K_IN);
        if (rc != DSH_OK)
                return rc;
        first_arm = DSH_NONE;
        prev_arm = DSH_NONE;
        while (p->pos < p->ntokens &&
            dsh_record_kw(p->tokens[p->pos]) != DSH_K_ESAC) {
                if (!dsh_accept_word(p, DSH_K_WHEN))
                        return dsh_mark_error(p, DSH_E_SYNTAX,
                            DSH_PE_WORD);
                rc = dsh_alloc_node(p, DSH_N_CASE_ARM, &arm);
                if (rc != DSH_OK)
                        return rc;
                a = &p->nodes[arm];
                while (p->pos < p->ntokens &&
                    dsh_record_kw(p->tokens[p->pos]) != DSH_K_DO) {
                        if (DSH_RECORD_TYPE(p->tokens[p->pos]) != DSH_T_WORD ||
                            a->argc >= DSH_PARSE_MAX_WORDS)
                                return dsh_mark_error(p, DSH_E_SYNTAX,
                                    DSH_PE_WORD);
                        dsh_take_arg(p, a);
                }
                if (a->argc == 0U)
                        return dsh_mark_error(p, DSH_E_SYNTAX,
                            DSH_PE_WORD);
                rc = dsh_expect_word(p, DSH_K_DO);
                if (rc != DSH_OK)
                        return rc;
                rc = dsh_parse_list(p, DSH_STOP_WHEN | DSH_STOP_ESAC,
                    &body);
                if (rc != DSH_OK)
                        return rc;
                a->child[DSH_CHILD_LEFT] = body;
                if (first_arm == DSH_NONE)
                        first_arm = arm;
                if (prev_arm != DSH_NONE)
                        p->nodes[prev_arm].child[DSH_CHILD_RIGHT] = arm;
                prev_arm = arm;
        }
        if (first_arm == DSH_NONE)
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_WORD);
        rc = dsh_expect_word(p, DSH_K_ESAC);
        if (rc != DSH_OK)
                return rc;
        p->nodes[node].child[DSH_CHILD_LEFT] = first_arm;
        *out = node;
        return DSH_OK;
}

static int
dsh_parse_group(struct dsh_parser *p, unsigned int *out)
{
        unsigned int body;
        int rc;

        p->pos++;
        rc = dsh_parse_list(p, DSH_STOP_END, &body);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_expect_word(p, DSH_K_END);
        if (rc != DSH_OK)
                return rc;
        rc = dsh_link_node(p, DSH_N_GROUP, body, DSH_NONE, out);
        if (rc != DSH_OK)
                return rc;
        return DSH_OK;
}

static int
dsh_parse_paren_group(struct dsh_parser *p, unsigned int *out)
{
        int rc;

        p->pos++;
        rc = dsh_parse_list(p, DSH_STOP_RPAREN, out);
        if (rc != DSH_OK)
                return rc;
        return dsh_expect_token(p, DSH_T_RPAREN, DSH_PE_RPAREN);
}

static int
dsh_parse_command(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        const kword_t *t;

        if (p->pos >= p->ntokens || dsh_at_stop(p, stops))
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_COMMAND);
        t = p->tokens[p->pos];
        switch (dsh_record_kw(t)) {
        case DSH_K_IF: return dsh_parse_if(p, out);
        case DSH_K_FOR: return dsh_parse_for(p, out);
        case DSH_K_WHILE: return dsh_parse_loop(p, out, DSH_N_WHILE);
        case DSH_K_UNTIL: return dsh_parse_loop(p, out, DSH_N_UNTIL);
        case DSH_K_DEF: return dsh_parse_def(p, out);
        case DSH_K_CASE: return dsh_parse_case(p, out);
        case DSH_K_BEGIN: return dsh_parse_group(p, out);
        default: break;
        }
        if (DSH_RECORD_TYPE(t) == DSH_T_LPAREN)
                return dsh_parse_paren_group(p, out);
        return dsh_parse_simple(p, stops, out);
}

static int
dsh_parse_pipeline(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        unsigned int left;
        unsigned int right;
        int rc;

        rc = dsh_parse_command(p, stops, &left);
        if (rc != DSH_OK)
                return rc;
        while (p->pos < p->ntokens &&
            DSH_RECORD_TYPE(p->tokens[p->pos]) == DSH_T_PIPE) {
                p->pos++;
                rc = dsh_parse_command(p, stops, &right);
                if (rc != DSH_OK)
                        return rc;
                rc = dsh_link_node(p, DSH_N_PIPE, left, right, &left);
                if (rc != DSH_OK)
                        return rc;
        }
        *out = left;
        return DSH_OK;
}

static int
dsh_parse_notpipe(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        unsigned int child;
        int rc;

        if (p->pos < p->ntokens && dsh_record_kw(p->tokens[p->pos]) == DSH_K_NOT) {
                p->pos++;
                rc = dsh_parse_pipeline(p, stops, &child);
                if (rc != DSH_OK)
                        return rc;
                rc = dsh_link_node(p, DSH_N_NOT, child, DSH_NONE, out);
                if (rc != DSH_OK)
                        return rc;
                return DSH_OK;
        }
        return dsh_parse_pipeline(p, stops, out);
}

static int
dsh_parse_andor(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        unsigned int left;
        unsigned int right;
        int type;
        int rc;

        rc = dsh_parse_notpipe(p, stops, &left);
        if (rc != DSH_OK)
                return rc;
        while (p->pos < p->ntokens) {
                if (dsh_at_stop(p, stops))
                        break;
                type = (int)dsh_record_kw(p->tokens[p->pos]);
                if (type == DSH_K_AND)
                        type = DSH_N_AND;
                else if (type == DSH_K_OR)
                        type = DSH_N_OR;
                else
                        break;
                p->pos++;
                rc = dsh_parse_notpipe(p, stops, &right);
                if (rc != DSH_OK)
                        return rc;
                rc = dsh_link_node(p, type, left, right, &left);
                if (rc != DSH_OK)
                        return rc;
        }
        *out = left;
        return DSH_OK;
}

static int
dsh_parse_list(struct dsh_parser *p, unsigned int stops, unsigned int *out)
{
        unsigned int result;
        unsigned int current;
        int rc;

        while (p->pos < p->ntokens &&
            (DSH_RECORD_TYPE(p->tokens[p->pos]) == DSH_T_SEMI ||
             DSH_RECORD_TYPE(p->tokens[p->pos]) == DSH_T_BG))
                p->pos++;
        if (p->pos >= p->ntokens || dsh_at_stop(p, stops))
                return dsh_mark_error(p, DSH_E_SYNTAX, DSH_PE_COMMAND);
        rc = dsh_parse_andor(p, stops, &current);
        if (rc != DSH_OK)
                return rc;
        result = DSH_NONE;
        while (p->pos < p->ntokens &&
            (DSH_RECORD_TYPE(p->tokens[p->pos]) == DSH_T_SEMI ||
             DSH_RECORD_TYPE(p->tokens[p->pos]) == DSH_T_BG)) {
                int sep;

                sep = DSH_RECORD_TYPE(p->tokens[p->pos]);
                p->pos++;
                if (sep == DSH_T_BG) {
                        rc = dsh_link_node(p, DSH_N_BG, current, DSH_NONE, &current);
                        if (rc != DSH_OK)
                                return rc;
                }
                if (result == DSH_NONE) {
                        result = current;
                } else {
                        rc = dsh_link_node(p, DSH_N_LIST, result, current, &result);
                        if (rc != DSH_OK)
                                return rc;
                }
                while (p->pos < p->ntokens &&
                    (DSH_RECORD_TYPE(p->tokens[p->pos]) == DSH_T_SEMI ||
                     DSH_RECORD_TYPE(p->tokens[p->pos]) == DSH_T_BG))
                        p->pos++;
                if (p->pos >= p->ntokens || dsh_at_stop(p, stops))
                        break;
                rc = dsh_parse_andor(p, stops, &current);
                if (rc != DSH_OK)
                        return rc;
        }
        if (p->pos >= p->ntokens || dsh_at_stop(p, stops)) {
                if (result == DSH_NONE) {
                        result = current;
                } else if (result != current) {
                        /* A trailing separator already committed current. */
                        if (p->nodes[result].type != DSH_N_LIST ||
                            p->nodes[result].child[DSH_CHILD_RIGHT] != current) {
                                rc = dsh_link_node(p, DSH_N_LIST, result, current, &result);
                                if (rc != DSH_OK)
                                        return rc;
                        }
                }
        }
        *out = result;
        return DSH_OK;
}

int
dsh_parse_tokens_diag(const dsh_record *tokens, unsigned int ntokens, struct dsh_node *nodes, unsigned int max_nodes, dsh_record *args, unsigned int *root, unsigned int *used, unsigned int *arg_used, struct dsh_parse_diag *diag)
{
        struct dsh_parser p;
        int rc;

        if (tokens == 0 || nodes == 0 || args == 0 || root == 0)
                return DSH_E_ARG;
        dsh_parse_diag_clear(diag);
        /* dsh_alloc_node clears each used node exactly once. */
        p.tokens = tokens;
        p.ntokens = ntokens;
        p.pos = 0;
        p.nodes = nodes;
        p.max_nodes = max_nodes;
        p.used = 0;
        p.args = args;
        p.diag = diag;
        if (ntokens == 0U) {
                rc = dsh_alloc_node(&p, DSH_N_EMPTY, root);
        } else
                rc = dsh_parse_list(&p, 0U, root);
        if (rc != DSH_OK)
                return rc;
        if (p.pos != ntokens)
                return dsh_mark_error(&p, DSH_E_SYNTAX, DSH_PE_NONE);
        if (used != 0)
                *used = p.used;
        if (arg_used != 0)
                *arg_used = (unsigned int)(p.args - args);
        return DSH_OK;
}

int
dsh_parse_tokens(const dsh_record *tokens, unsigned int ntokens, struct dsh_node *nodes, unsigned int max_nodes, dsh_record *args, unsigned int *root, unsigned int *used, unsigned int *arg_used)
{
        return dsh_parse_tokens_diag(tokens, ntokens, nodes, max_nodes, args,
            root, used, arg_used, 0);
}
