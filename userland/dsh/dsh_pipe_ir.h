#ifndef DSH_PIPE_IR_H
#define DSH_PIPE_IR_H
/* Pointer-free function wire format, shared with the compact executor. */
#include "dsh_postfix.h"

static const unsigned int shape[] = {
        16,20,18,18,18,18,17,19,21,18,18,17,0,29,29,22,17
};

static unsigned int
children(kword_t h)
{
        unsigned int type=PF62_TYPE(h);
        unsigned int n=shape[type]&3U;
        if ((type==DSH_N_IF || type==DSH_N_CASE_ARM) &&
            !(PF62_FLAGS(h)&1U))
                --n;
        return n;
}

static const kword_t *
pf62_child(const kword_t *root,unsigned int slot)
{
        unsigned int n=children(*root);
        if(slot>=n)
                return 0;
        --root;
        while(--n>slot)
                root-=PF62_SPAN(*root);
        return root;
}

/* Check the exact operand extent. The admitted header specifies the
 * trailing redirect count and the optional substitution operand. Count
 * backwards so no independent argument index is live across calls. */
static int
check_records(const kword_t *r,int left,int argc,int flags)
{
        int len,redir=flags&DSH_REDIR_COUNT;
        int sub=(flags&DSH_SUBST_ARG) ? argc-(flags>>4) : 0;
        while(argc) {
                if(!left || DSH_RECORD_LEN(r)>DSH_S6_MAX_CHARS ||
                    (r[0]>>DSH_RECORD_MASK_SHIFT)>017UL) return -1;
                if(argc>redir) {
                        if(DSH_RECORD_TYPE(r)!=DSH_T_WORD ||
                            (argc==sub && (DSH_RECORD_QUOTED(r) ||
                            (r[0]>>DSH_RECORD_MASK_SHIFT)))) return -1;
                } else if(!DSH_IS_REDIR(DSH_RECORD_TYPE(r)) ||
                    (DSH_IS_DUP(DSH_RECORD_TYPE(r)) &&
                     (DSH_RECORD_LEN(r) || (r[0]>>DSH_RECORD_MASK_SHIFT)))) return -1;
                len=dsh_record_words(r);
                if(len>left) return -1;
#if DSH_MINIMAL_PROFILE
                if (DSH_RECORD_TYPE(r)==DSH_T_HERE) return -1;
#else
                if (DSH_RECORD_TYPE(r)==DSH_T_HERE && !dsh_here_valid(r)) return -1;
#endif
                left-=len;
                r+=len;
                --argc;
        }
        return left ? -1 : 0;
}

/* Verify this node's partition before visiting its children. The
 * claimed count must equal one plus the immediate child counts; each
 * child is independently checked, so a valid child has a strictly
 * smaller positive count. The top-level count bounds the whole tree
 * (including recursion on malformed input); the shared record budget
 * is charged once per admitted node. Return a child traversal mask:
 * one sentinel bit above one contextual arm bit per child, in reverse
 * postfix order. */
static int
check_node(const kword_t *root,int arm,
    unsigned int *budget)
{
        kword_t h;
        int type,argc,flags,n,layout,left,len,count;

        h=*root;
        count=(int)PF62_COUNT(h)-1;
        if(count<0) return -1;
        type=PF62_TYPE(h);argc=PF62_ARGC(h);flags=PF62_FLAGS(h);
        if(type>=(int)(sizeof(shape)/sizeof(shape[0])) ||
            !(layout=shape[type]) || h>>34U ||
            argc>(int)DSH_MAX_ARGS ||
            ((type==DSH_N_CASE_ARM)!=(arm!=0U)) ||
            ((layout&4U)? !argc : argc!=0U) ||
            ((layout&8U) && argc!=1U))
                return -1;
        if(type==DSH_N_SIMPLE) {
                if((flags&4U) || ((flags&DSH_SUBST_ARG)?
                     (flags>>4)>=argc : (flags>>4U)!=0U)) return -1;
                argc+=flags&DSH_REDIR_COUNT;
        } else if((unsigned int)flags>((type==DSH_N_IF || type==DSH_N_CASE_ARM)?1U:0U))
                return -1;
        if((unsigned int)argc>*budget) return -1;
        *budget-=(unsigned int)argc;
        left=(int)PF62_SPAN(h)-1;
        n=layout&3U;
        if((type==DSH_N_IF || type==DSH_N_CASE_ARM) && !(flags&1U)) --n;
        layout=(1U<<n) | (type==DSH_N_CASE ? (1U<<n)-1U :
            (type==DSH_N_CASE_ARM && n==2U));
        while(n) {
                --n;
                if(!left)
                        return -1;
                len=PF62_SPAN(root[-1]);
                if(!len || len>left)
                        return -1;
                left-=len;
                count-=(int)PF62_COUNT(root[-1]);
                if(count<0) return -1;
                root-=len;
        }
        if(count)
                return -1;
        if(check_records(root-left,left,argc,type==DSH_N_SIMPLE?flags:0))
                return -1;
        return layout;
}

/* Follow the validated partition. The last child replaces the current
 * traversal frame; only a sibling yet to visit requires recursion. */
static int
check(const kword_t *root,int arm,unsigned int *budget)
{
        int todo;
        for(;;) {
                todo=check_node(root,arm,budget);
                if(todo<=1) return todo==1 ? 0 : -1;
                for(;;) {
                        --root;
                        arm=todo&1;
                        todo>>=1;
                        if(todo==1) break;
                        if(check(root,arm,budget)) return -1;
                        root-=PF62_SPAN(*root)-1;
                }
        }
}

static int
pf62_validate(const kword_t *body,unsigned int words)
{
        unsigned int budget=DSH_SCRIPT_MAX_TOKENS;
        if(!body || !words || words>PF62_MAX_WORDS)
                return -1;
        body+=words-1U;
        if(PF62_SPAN(*body)!=words || PF62_COUNT(*body)>DSH_PARSE_MAX_NODES)
                return -1;
        return check(body,0,&budget);
}


#endif
