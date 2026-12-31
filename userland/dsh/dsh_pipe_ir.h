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

/* The bounded node and record budgets occupy the right and left
 * halfwords of a single shared word. Check each half before decrementing
 * so neither subtraction can borrow from the other half. */
#define DSH_IR_NODE_MASK 0777777U
#define DSH_IR_RECORD_SHIFT 18U
#define DSH_IR_RECORD_UNIT (1U<<DSH_IR_RECORD_SHIFT)

/* Return zero only after verifying the claimed span, node count,
 * contextual arm type, all operand extents, and exact partition.
 * The caller admits the root span before entry. Walk the child roots
 * backwards within that interval; each recursive call has an already
 * bounded, strictly smaller span. The remaining distance after the
 * children locates the first operand without retaining a second pointer.
 * The shared node budget also bounds recursion depth. */
static int
check(const kword_t *root,int arm,
    unsigned int *budget)
{
        kword_t h;
        int type,argc,flags,n,layout,left,len,i,count;
        const kword_t *r;

        if(!(*budget&DSH_IR_NODE_MASK))
                return -1;
        --*budget;
        count=(int)(*budget&DSH_IR_NODE_MASK);
        h=*root;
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
        left=(int)PF62_SPAN(h)-1;
        n=children(h);
        while(n) {
                --n;
                if(!left)
                        return -1;
                len=PF62_SPAN(root[-1]);
                if(!len || len>left)
                        return -1;
                left-=len;
                if(check(root-1,type==DSH_N_CASE ||
                    (type==DSH_N_CASE_ARM && n==1U),budget))
                        return -1;
                root-=len;
        }
        if((int)PF62_COUNT(h)!=count-(int)(*budget&DSH_IR_NODE_MASK)+1)
                return -1;
        r=root-left;
        for(i=0;i<argc;++i) {
                if(!left || !(*budget>>DSH_IR_RECORD_SHIFT))
                        return -1;
                *budget-=DSH_IR_RECORD_UNIT;
                if(DSH_RECORD_LEN(r)>DSH_S6_MAX_CHARS ||
                    (i<(int)PF62_ARGC(h) ? DSH_RECORD_TYPE(r)!=DSH_T_WORD :
                        (!DSH_IS_REDIR(DSH_RECORD_TYPE(r)) ||
                         (DSH_IS_DUP(DSH_RECORD_TYPE(r)) &&
                          (DSH_RECORD_LEN(r) || (r[0]>>DSH_RECORD_MASK_SHIFT))))) ||
                    (r[0]>>DSH_RECORD_MASK_SHIFT)>017UL)
                        return -1;
                if(type==DSH_N_SIMPLE && (flags&DSH_SUBST_ARG) &&
                    i==(flags>>4) &&
                    (DSH_RECORD_QUOTED(r) ||
                     (r[0]>>DSH_RECORD_MASK_SHIFT)!=0UL))
                        return -1;
                len=dsh_record_words(r);
                if(len>left)
                        return -1;
#if DSH_MINIMAL_PROFILE
                if (DSH_RECORD_TYPE(r)==DSH_T_HERE) return -1;
#else
                if (DSH_RECORD_TYPE(r)==DSH_T_HERE && !dsh_here_valid(r)) return -1;
#endif
                left-=len;
                r+=len;
        }
        return left? -1:0;
}

static int
pf62_validate(const kword_t *body,unsigned int words)
{
        unsigned int budget=(DSH_SCRIPT_MAX_TOKENS<<DSH_IR_RECORD_SHIFT)|DSH_PARSE_MAX_NODES;
        if(!body || !words || words>PF62_MAX_WORDS)
                return -1;
        body+=words-1U;
        if(PF62_SPAN(*body)!=words) return -1;
        return check(body,0,&budget);
}


#endif
