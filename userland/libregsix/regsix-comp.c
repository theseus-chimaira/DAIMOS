#include "regsix-internal.h"

/* The lexer decodes only C-SIX punctuation, not its letter case rule.
 * Escape-tagged tokens distinguish BRE metacharacters from literals. */
#define ESC 256
#define END (-1)
#define BAD (-2)
struct parser {
    const kword_t *p;
    unsigned int n, pos;
    int tok, ere;
    unsigned int capture, groups;
};

static int digit(struct parser *p)
{
    int c;
    if (p->pos == p->n) return END;
    c = (int)RX_DIGIT(p->p,p->pos) + 040;
    ++p->pos;
    if (c == '@' && p->pos < p->n) {
        int next=(int)RX_DIGIT(p->p,p->pos)+040;
        if (next=='<') c='{';
        else if (next=='>') c='}';
        else if (next=='!') c='|';
        else if (next!='@') return c;
        ++p->pos;
    }
    return c;
}

static void advance(struct parser *p)
{
    int c;
    c = digit(p);
    if (c == '\\') {
        c = digit(p);
        c = c < 0 ? BAD : c | ESC;
    }
    p->tok = c;
}

static int special(struct parser *p,int c)
{
    return p->tok == (p->ere ? c : c|ESC);
}

/* Emit transactionally with respect to the published used count. */
static int emit(struct regsix *r,kword_t w)
{
    if (r->used >= r->capacity || r->used >= RX_LIMIT)
        return REGSIX_SPACE;
    r->code[r->used++] = w;
    return 0;
}

/* A consuming atom has one instruction, or CLASS plus two masks. */
static int atom_emit(struct regsix *r,const kword_t *a,unsigned int n)
{
    kword_t *dst;
    unsigned int end=r->used+n;
    if (end>r->capacity || end>RX_LIMIT) return REGSIX_SPACE;
    dst=r->code+r->used;
    dst[0]=a[0];
    if (n==3U) { dst[1]=a[1]; dst[2]=a[2]; }
    r->used=end;
    return 0;
}

/* Names are right-aligned SIXBIT, 1-6 nonzero uppercase digits.
 * Compile directly into the same masks used by ordinary ranges. */
static const struct {
    kword_t name, low, high;
} named_classes[] = {
    {04154566555UL, 0700377600000UL, 037777777UL},
    {04154605041UL, 0700000000000UL, 037777777UL},
    {04254415653UL, 01UL, 00UL},
    {04356646254UL, 00UL, 00UL},
    {04451475164UL, 0377600000UL, 00UL},
    {04762416050UL, 0777777777776UL, 01777777777UL},
    {05457674562UL, 00UL, 00UL},
    {06062515664UL, 0777777777777UL, 01777777777UL},
    {06065564364UL, 077400177776UL, 01740000000UL},
    {06360414345UL, 01UL, 00UL},
    {06560604562UL, 0700000000000UL, 037777777UL},
    {0704451475164UL, 0700377600000UL, 07UL},
};

static int named_class(struct parser *p,kword_t *a)
{
    kword_t name;
    int n;
    unsigned int i;
    advance(p); /* colon */
    advance(p);
    n=0; name=0;
    while (p->tok>='A' && p->tok<='Z') {
        if (n==6) return REGSIX_BADPAT;
        name=(name<<6)|(unsigned int)(p->tok-040);
        ++n;
        advance(p);
    }
    if (!n || p->tok!=':') return REGSIX_BADPAT;
    advance(p);
    if (p->tok!=']') return REGSIX_BADPAT;
    advance(p);
    for (i=0;i<sizeof(named_classes)/sizeof(named_classes[0]);++i) {
        if (name==named_classes[i].name) {
            a[1]|=named_classes[i].low;
            a[2]|=named_classes[i].high;
            return 0;
        }
    }
    return REGSIX_BADPAT;
}

/* Within a bracket expression, escaped punctuation is literal.
 * Ranges use the native digit order. A first ] and final - are literal. */
static int class_atom(struct parser *p,kword_t *a)
{
    int neg, lo, hi, c, first, rc;
    unsigned int i;
    a[0]=RX_INS(RX_CLASS,0,0); a[1]=0; a[2]=0;
    advance(p);
    neg=p->tok=='^';
    if (neg) advance(p);
    first=1;
    while (p->tok!=']' || first) {
        if (p->tok<0) return REGSIX_BADPAT;
        /* Collating symbols and equivalence classes are unsupported. */
        if (p->tok=='[' && p->pos<p->n) {
            c=(int)RX_DIGIT(p->p,p->pos)+040;
            if (c=='.' || c=='=') return REGSIX_UNSUPPORTED;
            if (c==':') {
                rc=named_class(p,a);
                if (rc) return rc;
                first=0;
                continue;
            }
        }
        lo=p->tok&255;
        if (lo<040 || lo>0137) return REGSIX_BADPAT;
        advance(p);
        hi=lo;
        if (p->tok=='-') {
            advance(p);
            if (p->tok==']') {
                i='-'-040; a[1+i/36U]|=RX_BIT(i);
            } else {
                if (p->tok<0) return REGSIX_BADPAT;
                if (p->tok=='[' && p->pos<p->n &&
                    RX_DIGIT(p->p,p->pos)+040==':') return REGSIX_BADPAT;
                hi=p->tok&255;
                if (hi<lo || hi>0137) return REGSIX_BADPAT;
                advance(p);
            }
        }
        for (c=lo;c<=hi;++c) {
            i=(unsigned int)(c-040);
            a[1+i/36U]|=RX_BIT(i);
        }
        first=0;
    }
    advance(p);
    if (neg) {
        a[1]^=RX_WORD_MASK;
        a[2]^=(1UL<<28)-1UL;
    }
    return 0;
}

/* Decimal interval limits are bounded by the maximum instruction
 * index before multiplication. No signed or host-word overflow. */
static int number(struct parser *p,unsigned int *n)
{
    unsigned int d;
    *n=0;
    if (p->tok<'0' || p->tok>'9') return REGSIX_BADPAT;
    do {
        d=(unsigned int)(p->tok-'0');
        if (*n>(RX_LIMIT-d)/10U) return REGSIX_SPACE;
        *n=*n*10U+d;
        advance(p);
    } while (p->tok>='0' && p->tok<='9');
    return 0;
}

/* Each copied target is inside the fragment or at its exclusive end.
 * The size check keeps both relocated fields within 15 bits, so adding
 * the delta to B cannot carry into A. Never relocate CLASS payloads. */
static kword_t relocate(kword_t w,unsigned int delta)
{
    if (RX_OP(w)==RX_SPLIT) return w+((kword_t)delta<<15)+delta;
    if (RX_OP(w)==RX_JMP) return w+((kword_t)delta<<15);
    return w;
}

static int copy_fragment(struct regsix *r,unsigned int start,unsigned int n)
{
    unsigned int delta=r->used-start, end=r->used+n;
    const kword_t *src,*limit;
    kword_t *dst,w;
    if (end>r->capacity || end>RX_LIMIT) return REGSIX_SPACE;
    src=r->code+start;
    limit=src+n;
    dst=r->code+r->used;
    while (src<limit) {
        w=*src++;
        *dst++=relocate(w,delta);
        if (RX_OP(w)==RX_CLASS) {
            *dst++=*src++;
            *dst++=*src++;
        }
    }
    r->used=end;
    return 0;
}

/* The first instance is already emitted. Reuse it as the template.
 * For a zero minimum, insert an entry split in place. */
static int repeat(struct regsix *r,unsigned int start,
                  unsigned int lo,unsigned int hi)
{
    unsigned int n,i,step,at,last;
    n=r->used-start;
    if (!hi) { r->used=start; return 0; }
    if (!lo) {
        if (emit(r,0)) return REGSIX_SPACE;
        for (i=n;i>0;--i) r->code[start+i]=r->code[start+i-1U];
        for (i=start+1U;i<r->used;i+=step) {
            step=RX_OP(r->code[i])==RX_CLASS ? 3U : 1U;
            r->code[i]=relocate(r->code[i],1U);
        }
        if (r->used+(hi==RX_LIMIT)>=RX_LIMIT) return REGSIX_SPACE;
        r->code[start]=RX_INS(RX_SPLIT,start+1U,
                              r->used+(hi==RX_LIMIT));
        ++start;
        lo=1;
    }
    last=start;
    for (i=1;i<lo;++i) {
        last=r->used;
        if (copy_fragment(r,start,n)) return REGSIX_SPACE;
    }
    if (hi==RX_LIMIT) {
        at=r->used;
        if (at+1U>=RX_LIMIT ||
            emit(r,RX_INS(RX_SPLIT,last,at+1U))) return REGSIX_SPACE;
    } else {
        for (i=lo;i<hi;++i) {
            at=r->used;
            if (at+n+1U>=RX_LIMIT ||
                emit(r,RX_INS(RX_SPLIT,at+1U,at+n+1U)) ||
                copy_fragment(r,start,n)) return REGSIX_SPACE;
        }
    }
    return 0;
}

/* Bound compiler stack independently of input length. */
#define RX_GROUP_DEPTH 8U

static int compile(struct regsix *r,struct parser *p,unsigned int depth)
{
    unsigned int split, ends, at, n, lo, hi, start, group;
    kword_t a[3];
    int c, rc, first, anchor;
    ends=RX_LIMIT;
    for (;;) {
        split=r->used;
        if (emit(r,0)) return REGSIX_SPACE;
        first=1;
        while (p->tok!=END && !special(p,'|') && !special(p,')')) {
            c=p->tok; n=1; anchor=0; start=r->used;
            if (c==BAD || c=='*' || special(p,'{') ||
                (p->ere && (c=='+' || c=='?')))
                return REGSIX_BADPAT;
            if (special(p,'(')) {
                if (depth==RX_GROUP_DEPTH) return REGSIX_SPACE;
                group=0;
                if (p->capture) {
                    if (p->groups==REGSIX_MAX_CAPTURES)
                        return REGSIX_SPACE;
                    group=++p->groups;
                    if (emit(r,RX_INS(RX_OPEN,0,group)))
                        return REGSIX_SPACE;
                }
                advance(p);
                rc=compile(r,p,depth+1U);
                if (rc) return rc;
                if (group && emit(r,RX_INS(RX_CLOSE,0,group)))
                    return REGSIX_SPACE;
                advance(p);
                n=0;
            } else {
                if (c>=('1'|ESC) && c<=('9'|ESC))
                    return REGSIX_UNSUPPORTED;
                if (c=='[') {
                    rc=class_atom(p,a);
                    if (rc) return rc;
                    n=3;
                } else {
                    advance(p);
                    if (c=='.') a[0]=RX_INS(RX_ANY,0,0);
                    else if (c==('<'|ESC) || c==('>'|ESC)) {
                        a[0]=RX_INS(c==('<'|ESC)?RX_BOW:RX_EOW,0,0);
                        anchor=1;
                    } else if (c=='^' && (first || p->ere)) {
                        a[0]=RX_INS(RX_BOL,0,0); anchor=1;
                    } else if (c=='$' && (p->tok==END || special(p,'|') || special(p,')') || p->ere)) {
                        a[0]=RX_INS(RX_EOL,0,0); anchor=1;
                    } else {
                        if ((c&255)<040 || (c&255)>0137)
                            return REGSIX_BADPAT;
                        a[0]=RX_INS(RX_CHAR,0,(c&255)-040);
                    }
                }
                if (atom_emit(r,a,n)) return REGSIX_SPACE;
            }
            if (p->tok=='*' || (p->ere && (p->tok=='+' || p->tok=='?'))) {
                lo=p->tok=='+';
                hi=p->tok=='?' ? 1U : RX_LIMIT;
                advance(p);
            } else if (special(p,'{')) {
                advance(p);
                rc=number(p,&lo);
                if (rc) return rc;
                if (lo==RX_LIMIT) return REGSIX_SPACE;
                hi=lo;
                if (p->tok==',') {
                    advance(p);
                    if (special(p,'}')) hi=RX_LIMIT;
                    else {
                        rc=number(p,&hi);
                        if (rc) return rc;
                        if (hi==RX_LIMIT) return REGSIX_SPACE;
                    }
                }
                if (!special(p,'}') || hi<lo) return REGSIX_BADPAT;
                advance(p);
            } else {
                first=0;
                continue;
            }
            if (anchor && (lo!=1 || hi!=1)) return REGSIX_BADPAT;
            rc=repeat(r,start,lo,hi);
            if (rc) return rc;
            first=0;
        }
        if (p->tok==END || special(p,')')) {
            if ((p->tok==END) != (depth==0)) return REGSIX_BADPAT;
            r->code[split]=RX_INS(RX_JMP,split+1U,0);
            at=r->used;
            if (!depth && emit(r,RX_INS(RX_MATCH,0,0)))
                return REGSIX_SPACE;
            while (ends!=RX_LIMIT) {
                split=RX_A(r->code[ends]);
                r->code[ends]=RX_INS(RX_JMP,at,0);
                ends=split;
            }
            return 0;
        }
        at=r->used;
        if (emit(r,RX_INS(RX_JMP,ends,0)) || r->used>=RX_LIMIT)
            return REGSIX_SPACE;
        ends=at;
        r->code[split]=RX_INS(RX_SPLIT,split+1U,r->used);
        advance(p);
    }
}

int regsix_comp(struct regsix *r,const kword_t *pat,unsigned int len,int flags)
{
    struct parser p;
    int rc;
    unsigned int i;
    if (!r) return REGSIX_BADPAT;
    r->used=0;
    if (!r->code || (!pat && len) || len>0777777U ||
        (flags&~(REGSIX_ERE|REGSIX_CAPTURE|REGSIX_LITERAL))) return REGSIX_BADPAT;
    if (flags&REGSIX_LITERAL) {
        if (r->capacity<2U || len>r->capacity-2U || len>RX_LIMIT-2U)
            return REGSIX_SPACE;
        r->code[0]=RX_INS(RX_JMP,1,1);
        for (i=0;i<len;++i)
            r->code[i+1U]=RX_INS(RX_CHAR,0,RX_DIGIT(pat,i));
        r->code[len+1U]=RX_INS(RX_MATCH,0,0);
        r->used=len+2U;
        return REGSIX_OK;
    }
    p.p=pat; p.n=len; p.pos=0; p.ere=flags&REGSIX_ERE;
    p.capture=flags&REGSIX_CAPTURE; p.groups=0;
    advance(&p);
    rc=compile(r,&p,0);
    if (rc) r->used=0;
    else if (RX_OP(r->code[0])==RX_JMP && RX_A(r->code[0])==1U) {
        /* Mark a straight literal stream in the unused JMP operand. */
        for (i=1;i+1U<r->used;++i)
            if (RX_OP(r->code[i])!=RX_CHAR) break;
        if (i+1U==r->used && RX_OP(r->code[i])==RX_MATCH)
            r->code[0]=RX_INS(RX_JMP,1,1);
    }
    return rc;
}

unsigned int regsix_groups(const struct regsix *r)
{
    unsigned int i, n, g;
    n=0;
    for (i=0;i<r->used;i+=RX_OP(r->code[i])==RX_CLASS ? 3U : 1U) {
        if (RX_OP(r->code[i])!=RX_OPEN) continue;
        g=RX_B(r->code[i]);
        if (g>n) n=g;
    }
    return n;
}
