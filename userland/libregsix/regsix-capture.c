#include "regsix-internal.h"

/* Queue entries are program counters. Each state has one packed
 * capture vector. First arrival wins, including epsilon cycles. */
static void enqueue(kword_t *q,kword_t *seen,kword_t *tags,
                    unsigned int *n,unsigned int pc,
                    const kword_t *src,unsigned int groups)
{
    unsigned int i;
    kword_t bit;
    bit=RX_BIT(pc);
    if (seen[pc/36U]&bit) return;
    seen[pc/36U]|=bit;
    q[(*n)++]=pc;
    tags+=pc*groups;
    for (i=0;i<groups;++i) tags[i]=src[i];
}

int regsix_captures(const struct regsix *r,const kword_t *text,
                    unsigned int len,unsigned int first,
                    struct regsix_match *match,unsigned int groups,
                    kword_t *work,unsigned int words)
{
    kword_t *q,*next,*seen,*ns,*tags,*nt,*swap,*v,ins;
    kword_t initial[REGSIX_MAX_CAPTURES], saved[REGSIX_MAX_CAPTURES];
    unsigned int nw,need,i,j,n,m,pc,op,pos,digit,g,stride;
    int best;
    if (!r || !r->code || !r->used || r->used>r->capacity ||
        r->used>RX_LIMIT || (!text && len) || len>=0777777U ||
        first>len || !match || groups>REGSIX_MAX_CAPTURES)
        return REGSIX_BADPAT;
    nw=(r->used+35U)/36U;
    stride=r->used*(groups+1U)+nw;
    need=2U*stride;
    if (!work || words<need) return REGSIX_SPACE;
    q=work; seen=q+r->used; tags=seen+nw;
    next=work+stride; ns=next+r->used; nt=ns+nw;
    for (i=0;i<groups;++i) initial[i]=RX_WORD_MASK;
    do {
        for (i=0;i<nw;++i) seen[i]=0;
        n=0; best=-1;
        enqueue(q,seen,tags,&n,0,initial,groups);
        for (pos=first;;++pos) {
            for (i=0;i<nw;++i) ns[i]=0;
            m=0; digit=pos<len ? RX_DIGIT(text,pos) : 0;
            for (i=0;i<n;++i) {
                pc=(unsigned int)q[i]; ins=r->code[pc];
                op=RX_OP(ins); v=tags+pc*groups;
                if (op==RX_MATCH) {
                    best=(int)pos;
                    for (j=0;j<groups;++j) saved[j]=v[j];
                } else if (op==RX_SPLIT || op==RX_JMP) {
                    enqueue(q,seen,tags,&n,RX_A(ins),v,groups);
                    if (op==RX_SPLIT)
                        enqueue(q,seen,tags,&n,RX_B(ins),v,groups);
                } else if (op==RX_OPEN || op==RX_CLOSE) {
                    g=RX_B(ins);
                    if (g && g<=groups) {
                        if (op==RX_OPEN)
                            v[g-1U]=((kword_t)pos<<18)|0777777UL;
                        else
                            v[g-1U]=(v[g-1U]& (0777777UL<<18))|pos;
                    }
                    enqueue(q,seen,tags,&n,pc+1U,v,groups);
                } else if ((op==RX_BOL && pos==0) ||
                           (op==RX_EOL && pos==len)) {
                    enqueue(q,seen,tags,&n,pc+1U,v,groups);
                } else if (pos<len && (op==RX_ANY ||
                           (op==RX_CHAR && RX_B(ins)==digit) ||
                           (op==RX_CLASS &&
                            (r->code[pc+1U+digit/36U]&RX_BIT(digit))))) {
                    enqueue(next,ns,nt,&m,pc+(op==RX_CLASS?3U:1U),
                            v,groups);
                }
            }
            if (!m || pos==len) break;
            swap=q; q=next; next=swap;
            swap=seen; seen=ns; ns=swap;
            swap=tags; tags=nt; nt=swap;
            n=m;
        }
        if (best>=0) {
            match[0].start=(int)first; match[0].end=best;
            for (j=0;j<groups;++j) {
                ins=saved[j];
                match[j+1U].start=(ins&0777777UL)==0777777UL ?
                    -1 : (int)(ins>>18);
                match[j+1U].end=(ins&0777777UL)==0777777UL ?
                    -1 : (int)(ins&0777777UL);
            }
            return REGSIX_OK;
        }
    } while (first++<len);
    return REGSIX_NOMATCH;
}
