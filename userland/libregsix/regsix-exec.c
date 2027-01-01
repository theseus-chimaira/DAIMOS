#include "regsix-internal.h"

extern int u_s6_find(const kword_t *, unsigned int, unsigned int, unsigned int);

static void clear(kword_t *s,unsigned int n)
{
    while (n--) *s++=0;
}

/* Return whether the state was newly added. Epsilon cycles terminate
 * because a state enters a closure at most once per text position. */
static int add(kword_t *s,unsigned int pc)
{
    kword_t bit;
    bit=RX_BIT(pc);
    s+=pc/36U;
    if (*s&bit) return 0;
    *s|=bit;
    return 1;
}

/* Skip empty bitmap words; inline class masks never become active.
 * Repeat only until all reachable epsilon successors are present. */
static int closure(const struct regsix *r,kword_t *s,
                   const kword_t *text,unsigned int pos,unsigned int len)
{
    unsigned int pc,op;
    kword_t ins,bit;
    const kword_t *word;
    int changed,matched;
    matched=0;
    do {
        changed=0;
        word=s; bit=1;
        for (pc=0;pc<r->used;++pc) {
            if (bit==1 && !*word) {
                pc+=35U; ++word; continue;
            }
            if (*word&bit) {
                ins=r->code[pc]; op=RX_OP(ins);
                if (op==RX_SPLIT) {
                    changed|=add(s,RX_A(ins));
                    changed|=add(s,RX_B(ins));
                } else if (op==RX_JMP) changed|=add(s,RX_A(ins));
                else if (op==RX_OPEN || op==RX_CLOSE)
                    changed|=add(s,pc+1U);
                else if ((op==RX_BOL && pos==0) ||
                         (op==RX_EOL && pos==len) ||
                         RX_BOUNDARY(op,text,pos,len))
                    changed|=add(s,pc+1U);
                else if (op==RX_MATCH) matched=1;
            }
            bit=(bit<<1)&RX_WORD_MASK;
            if (!bit) { ++word; bit=1; }
        }
    } while (changed);
    return matched;
}

/* Test one complete start position; retain the longest accepting
 * endpoint even if a shorter alternative accepts first. */
static int at(const struct regsix *r,const kword_t *text,unsigned int len,
              unsigned int pos,kword_t *s,unsigned int nw)
{
    kword_t *t,*swap,ins,bit;
    const kword_t *word;
    unsigned int pc,op,digit;
    int best,any;
    t=s+nw; clear(s,nw); add(s,0);
    best=-1;
    for (;;) {
        if (closure(r,s,text,pos,len)) best=(int)pos;
        if (pos==len) break;
        digit=RX_DIGIT(text,pos);
        clear(t,nw); any=0;
        word=s; bit=1;
        for (pc=0;pc<r->used;++pc) {
            if (bit==1 && !*word) {
                pc+=35U; ++word; continue;
            }
            if (!(*word&bit)) {
                bit=(bit<<1)&RX_WORD_MASK;
                if (!bit) { ++word; bit=1; }
                continue;
            }
            bit=(bit<<1)&RX_WORD_MASK;
            if (!bit) { ++word; bit=1; }
            ins=r->code[pc]; op=RX_OP(ins);
            if (op==RX_ANY || (op==RX_CHAR && RX_B(ins)==digit) ||
                (op==RX_CLASS &&
                 (r->code[pc+1U+digit/36U]&RX_BIT(digit)))) {
                add(t,pc+(op==RX_CLASS ? 3U : 1U)); any=1;
            }
        }
        if (!any) break;
        swap=s; s=t; t=swap; ++pos;
    }
    return best;
}

/* Compiler-marked literal stream: skip the initial JMP. */
static int literal(const struct regsix *r,const kword_t *text,
                   unsigned int len,unsigned int first,
                   struct regsix_match *match)
{
    unsigned int n,i,pos;
    int hit;
    n=r->used-2U;
    if (n>len-first) return REGSIX_NOMATCH;
    for (pos=first;pos<=len-n;++pos) {
        if (n) {
            hit=u_s6_find(text,len-n+1U,pos,RX_B(r->code[1]));
            if (hit<0) break;
            pos=(unsigned int)hit;
        }
        for (i=n?1U:0U;i<n;++i)
            if (RX_B(r->code[i+1U])!=RX_DIGIT(text,pos+i)) break;
        if (i==n) {
            if (match) {
                match->start=(int)pos;
                match->end=(int)(pos+n);
            }
            return REGSIX_OK;
        }
    }
    return REGSIX_NOMATCH;
}

int regsix_exec(const struct regsix *r,const kword_t *text,unsigned int len,
                unsigned int first,struct regsix_match *match,
                kword_t *work,unsigned int words)
{
    unsigned int nw;
    int best, prefix;
    if (!r || !r->code || !r->used || r->used>r->capacity ||
        r->used>RX_LIMIT || (!text && len) || len>0777777U || first>len)
        return REGSIX_BADPAT;
    nw=(r->used+35U)/36U;
    if (!work || words<2U*nw) return REGSIX_SPACE;
    if (r->code[0]==RX_INS(RX_JMP,1,1))
        return literal(r,text,len,first,match);
    /* Only a direct entry into CHAR proves a mandatory prefix. */
    prefix=-1;
    if (r->used>2U && r->code[0]==RX_INS(RX_JMP,1,0) &&
        RX_OP(r->code[1])==RX_CHAR)
        prefix=(int)RX_B(r->code[1]);
    do {
        if (prefix>=0) {
            best=u_s6_find(text,len,first,(unsigned int)prefix);
            if (best<0) break;
            first=(unsigned int)best;
        }
        best=at(r,text,len,first,work,nw);
        if (best>=0) {
            if (match) { match->start=(int)first; match->end=best; }
            return REGSIX_OK;
        }
    } while (first++<len);
    return REGSIX_NOMATCH;
}
