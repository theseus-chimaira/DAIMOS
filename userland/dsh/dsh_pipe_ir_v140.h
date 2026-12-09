#ifndef DSH_PIPE_IR_V140_H
#define DSH_PIPE_IR_V140_H
/* Pointer-free function wire format, shared with the compact executor. */
#define PF62_MAX_WORDS (DSH_SCRIPT_MAX_TOKENS*16U+DSH_PARSE_MAX_NODES)
#define PF62_TYPE(h) ((unsigned int)((h)&037UL))
#define PF62_SPAN(h) ((unsigned int)(((h)>>5U)&01777UL))
#define PF62_COUNT(h) ((unsigned int)(((h)>>15U)&037UL))
#define PF62_ARGC(h) ((unsigned int)(((h)>>20U)&037UL))
#define PF62_FLAGS(h) ((unsigned int)(((h)>>25U)&0777UL))
#define PF62_START(p) ((p)+1U-PF62_SPAN(*(p)))
#define PF62_SIMPLE_FLAGS(h) ((PF62_FLAGS(h)&017U)|((PF62_FLAGS(h)&0760U)<<4U))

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

/* Return zero only after verifying the claimed span, node count,
 * contextual arm type, all operand extents, and exact partition.
 * Signed internal counters are bounded by the initial unsigned guard
 * and masked header fields. Each recursive call is to a strictly
 * smaller, disjoint interval.
 * A decreasing shared budget also bounds depth before recursion.
 */
static int
check(const kword_t *body,int words,int arm,
    int *budget,int *records)
{
        kword_t h;
        int type,argc,flags,n,layout,left,len,i,count;
        const kword_t *r;

        if(!words || !*budget)
                return -1;
        --*budget;
        count=*budget;
        h=body[words-1];
        type=PF62_TYPE(h);argc=PF62_ARGC(h);flags=PF62_FLAGS(h);
        if(type>=(int)(sizeof(shape)/sizeof(shape[0])) ||
            !(layout=shape[type]) || h>>34U ||
            (int)PF62_SPAN(h)!=words || argc>(int)DSH_MAX_ARGS ||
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
        left=words-1;
        n=children(h);
        while(n) {
                --n;
                if(!left)
                        return -1;
                len=PF62_SPAN(body[left-1]);
                if(!len || len>left)
                        return -1;
                left-=len;
                if(check(body+left,len,type==DSH_N_CASE ||
                    (type==DSH_N_CASE_ARM && n==1U),budget,records))
                        return -1;
        }
        if((int)PF62_COUNT(h)!=count-*budget+1)
                return -1;
        r=body;
        for(i=0;i<argc;++i) {
                if(!left || !*records)
                        return -1;
                --*records;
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
                if (DSH_RECORD_TYPE(r)==DSH_T_HERE && !dsh_here_valid(r)) return -1;
                left-=len;
                r+=len;
        }
        return left? -1:0;
}

static int
pf62_validate(const kword_t *body,unsigned int words)
{
        int budget=DSH_PARSE_MAX_NODES, records=DSH_SCRIPT_MAX_TOKENS;
        if(!body || !words || words>PF62_MAX_WORDS)
                return -1;
        return check(body,(int)words,0,&budget,&records);
}


#endif
