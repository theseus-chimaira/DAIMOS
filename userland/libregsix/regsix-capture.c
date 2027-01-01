#include "regsix-internal.h"

/* Queue entries are program counters. Each state has one packed
 * capture vector. First arrival wins, including epsilon cycles. */
static unsigned int enqueue(kword_t *q,kword_t layout,
                    unsigned int n,unsigned int pc,const kword_t *src)
{
    unsigned int i,groups=(unsigned int)(layout&15U);
    unsigned int qw=(unsigned int)(layout>>18);
    unsigned int nw=(unsigned int)((layout>>4)&037777U);
    kword_t bit;
    kword_t *slot;
    bit=RX_BIT(pc);
    slot=q+qw+pc/36U;
    if (*slot&bit) return n;
    *slot|=bit;
    /* Two program counters per word, in native halfwords. */
    if (n&1U) q[n/2U]|=(kword_t)pc;
    else q[n/2U]=(kword_t)pc<<18;
    q+=qw+nw+pc*groups;
    for (i=0;i<groups;++i) q[i]=src[i];
    return n+1U;
}

unsigned int regsix_capture_words(const struct regsix *r, unsigned int groups)
{
    if (!r || !r->used || r->used>RX_LIMIT || groups>REGSIX_MAX_CAPTURES)
        return 0;
    return 2U*(r->used*groups+(r->used+1U)/2U+(r->used+35U)/36U);
}

int regsix_captures(const struct regsix *r,const kword_t *text,
                    unsigned int len,unsigned int first,
                    struct regsix_match *match,unsigned int groups,
                    kword_t *work,unsigned int words)
{
    kword_t *q,*next,*swap,*v,ins,layout;
    unsigned int nw,need,i,j,n,m,pc,op,pos,digit,g,stride,qw;
    int best;
    if (!r || !r->code || !r->used || r->used>r->capacity ||
        r->used>RX_LIMIT || (!text && len) || len>=0777777U ||
        first>len || !match || groups>REGSIX_MAX_CAPTURES)
        return REGSIX_BADPAT;
    nw=(r->used+35U)/36U;
    qw=(r->used+1U)/2U;
    /* Layout: queue words in left half, bitmap words and groups in right. */
    layout=((kword_t)qw<<18)|((kword_t)nw<<4)|groups;
    stride=r->used*groups+qw+nw;
    need=2U*stride;
    if (!work || words<need) return REGSIX_SPACE;
    q=work; next=work+stride;
    do {
        for (i=0;i<nw;++i) q[qw+i]=0;
        /* Seed state zero directly; no temporary capture vector needed. */
        n=1; best=-1;
        q[0]=0; q[qw]=1;
        for (i=0;i<groups;++i) q[qw+nw+i]=RX_WORD_MASK;
        for (pos=first;;++pos) {
            for (i=0;i<nw;++i) next[qw+i]=0;
            m=0; digit=pos<len ? RX_DIGIT(text,pos) : 0;
            for (i=0;i<n;++i) {
                ins=q[i/2U];
                pc=(unsigned int)((i&1U) ? (ins&RX_LIMIT) :
                                  (ins>>18));
                ins=r->code[pc];
                op=RX_OP(ins); v=q+qw+nw+pc*groups;
                if (op==RX_MATCH) {
                    best=(int)pos;
                    /* A match guarantees success for this start position.
                     * Save directly to the caller's result, not the stack. */
                    for (j=0;j<groups;++j) {
                        ins=v[j];
                        match[j+1U].start=(ins&0777777UL)==0777777UL ?
                            -1 : (int)(ins>>18);
                        match[j+1U].end=(ins&0777777UL)==0777777UL ?
                            -1 : (int)(ins&0777777UL);
                    }
                } else if (op==RX_SPLIT || op==RX_JMP) {
                    n=enqueue(q,layout,n,RX_A(ins),v);
                    if (op==RX_SPLIT)
                        n=enqueue(q,layout,n,RX_B(ins),v);
                } else if (op==RX_OPEN || op==RX_CLOSE) {
                    g=RX_B(ins);
                    if (g && g<=groups) {
                        if (op==RX_OPEN)
                            v[g-1U]=((kword_t)pos<<18)|0777777UL;
                        else
                            v[g-1U]=(v[g-1U]& (0777777UL<<18))|pos;
                    }
                    n=enqueue(q,layout,n,pc+1U,v);
                } else if ((op==RX_BOL && pos==0) ||
                           (op==RX_EOL && pos==len) ||
                           RX_BOUNDARY(op,text,pos,len)) {
                    n=enqueue(q,layout,n,pc+1U,v);
                } else if (pos<len && (op==RX_ANY ||
                           (op==RX_CHAR && RX_B(ins)==digit) ||
                           (op==RX_CLASS &&
                            (r->code[pc+1U+digit/36U]&RX_BIT(digit))))) {
                    m=enqueue(next,layout,m,pc+(op==RX_CLASS?3U:1U),
                            v);
                }
            }
            if (!m || pos==len) break;
            swap=q; q=next; next=swap;
            n=m;
        }
        if (best>=0) {
            match[0].start=(int)first; match[0].end=best;
            return REGSIX_OK;
        }
    } while (first++<len);
    return REGSIX_NOMATCH;
}
