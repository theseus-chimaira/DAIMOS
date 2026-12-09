/* Private, versioned RUN snapshot. Included after the executor so the
 * worker shares its existing builtin dispatcher and function store.
 * Every transport record contains 1..17 complete native words, expressed
 * as counted SIXBIT (no encoding loss, no pointer values). RUN copies the
 * entire packet atomically before a child can execute. No control pipe,
 * temporary file, separate kernel operation or partial parent transfer. */
#define DSH_PIPE_CHUNK 17U
#define DSH_PIPE_MAGIC 0446350606160UL /* DSH P1, private snapshot V140 */
struct dsh_pipe_writer {
        kword_t *block;
        unsigned int base, count, limit;
};

static int
dsh_pipe_put(struct dsh_pipe_writer *w, kword_t value)
{
        unsigned int h, n, p;
#ifndef DSH_PIPE_COMPACT
        if (!w->base) {
                if (w->count>=w->limit) return -1;
                if (w->block) w->block[w->count]=value;
                ++w->count;
                return 0;
        }
#endif
        n = w->count % DSH_PIPE_CHUNK;
        h = w->base + w->count - n + w->count / DSH_PIPE_CHUNK;
        p = h + n + 1U;
        if (p >= w->limit) return -1;
        if (w->block) {
                w->block[h] = (n+1U)*6U;
                w->block[p] = value;
        }
        ++w->count;
        return 0;
}

static int
dsh_pipe_words(struct dsh_pipe_writer *w,const kword_t *p,unsigned int n)
{
        while(n--) if(dsh_pipe_put(w,*p++)) return -1;
        return 0;
}

static int
dsh_pipe_record(struct dsh_pipe_writer *w,const kword_t *p)
{
        if(p[0]>DSH_S6_MAX_CHARS) return -1;
        return dsh_pipe_words(w,p,1U+((unsigned int)p[0]+5U)/6U);
}

/* Variant-specific functions use the same validated pointer-free postfix
 * representation. Parent-side definitions never travel as native pointers. */
static int dsh_pipe_send_functions(struct dsh_pipe_writer *w);
static int dsh_pipe_load_functions(const kword_t **p,const kword_t *end);
#ifndef DSH_PIPE_COMPACT
#include "dsh_pipe_ir_v140.h"
static int dsh_group_run_records(struct dsh_state *,const kword_t *);
#endif

static int
dsh_pipe_snapshot(struct dsh_pipe_writer *w,struct dsh_state *st,
    unsigned int argc,kword_t **argv,const kword_t *body,unsigned int body_words)
{
        struct dsh_s6 name,value;
        struct s6opt_word word;
        unsigned int i;
        int kind;
        if(argc>DSH_MAX_ARGS || (!argc && (!body || !body_words)) ||
            st->argc>DSH_MAX_ARGS ||
            dsh_pipe_put(w,DSH_PIPE_MAGIC) || dsh_pipe_put(w,st->status) ||
            dsh_pipe_put(w,dsh_pipe_mask&7U) || dsh_pipe_put(w,dsh_opt_offset) ||
            dsh_pipe_record(w,(const kword_t *)&st->identity) ||
            dsh_pipe_put(w,st->argc)) return -1;
        for(i=0U;i<st->argc;++i) {
                if(!dsh_opt_word(st,st->counted_args,st->argc,i,&word) ||
                    dsh_pipe_put(w,word.len) ||
                    dsh_pipe_words(w,word.words,(word.len+5U)/6U)) return -1;
        }
        /* A zero kind terminates each bounded list. Export and local
         * visibility are captured, but restoration frames are not shared. */
        for(i=0U;i<DSH_MAX_VARS;++i) {
                kind=dsh_var_at(st,i,&name,&value);
                if(kind && (dsh_pipe_put(w,(kword_t)kind) ||
                    dsh_pipe_record(w,(const kword_t *)&name) ||
                    dsh_pipe_record(w,(const kword_t *)&value))) return -1;
        }
        if(dsh_pipe_put(w,0U)) return -1;
        for(i=0U;i<DSH_MAX_ALIASES;++i) {
                if(!st->aliases[i]) continue;
#ifdef DSH_PIPE_COMPACT
                if(dsh_pipe_record(w,(const kword_t *)st->aliases[i]) ||
                    dsh_pipe_record(w,dsh_alias_value((kword_t *)st->aliases[i]))) return -1;
#else
                if(dsh_pipe_record(w,(const kword_t *)&st->aliases[i]->name) ||
                    dsh_pipe_record(w,(const kword_t *)&st->aliases[i]->value)) return -1;
#endif
        }
        if(dsh_pipe_put(w,0U) || dsh_pipe_send_functions(w) ||
            dsh_pipe_put(w,argc)) return -1;
        if(!argc) return dsh_pipe_put(w,body_words) ||
            dsh_pipe_words(w,body,body_words);
        for(i=0U;i<argc;++i) if(dsh_pipe_record(w,argv[i])) return -1;
        return 0;
}

static int
dsh_launch_pipeline_worker(struct dsh_state *st,unsigned int argc,
    kword_t **argv,unsigned int mode,unsigned int pgrp,int *pidp,
    const kword_t *body,unsigned int body_words)
{
        /* Path plus two counted arguments, DSH and -P140. The remaining
         * arguments are opaque full-word transport records. */
        static const kword_t prefix[]={020UL,0176371636445UL,0551745704543UL,
                0174463500000UL,3UL,0446350000000UL,5UL,0156021242000UL};
        struct dsh_pipe_writer w;
        struct sys_run_v2 *run;
        unsigned int used,words,chunks,fdmask=0U,i;
        int pid;
        kword_t *block;
        for(i=0U;i<3U;++i) if(dsys_dup2((int)i,(int)i)>=0) fdmask|=1U<<i;
        w.block=0; w.base=SYS_RUN_V2_FIXED_WORDS+sizeof(prefix)/sizeof(prefix[0]);
        w.limit=DSH_RUN_WORDS-3U; w.count=0U;
        if(dsh_pipe_snapshot(&w,st,argc,argv,body,body_words)) return DSH_ERROR;
        chunks=(w.count+DSH_PIPE_CHUNK-1U)/DSH_PIPE_CHUNK;
        used=w.base+w.count+chunks;
        words=used+(fdmask&1U)+((fdmask>>1U)&1U)+((fdmask>>2U)&1U);
        if(words>DSH_RUN_WORDS || chunks+2U>SYS_RUN_ARG_MAX) return DSH_ERROR;
        block=words<=DSH_RUN_LOCAL_WORDS?dsh_run_block:dsh_heap_alloc(words);
        if(!block) return DSH_ERROR;
        for(i=0U;i<sizeof(prefix)/sizeof(prefix[0]);++i)
                block[SYS_RUN_V2_FIXED_WORDS+i]=prefix[i];
        w.block=block;w.count=0U;w.limit=used;
        if(dsh_pipe_snapshot(&w,st,argc,argv,body,body_words) ||
            w.base+w.count+(w.count+DSH_PIPE_CHUNK-1U)/DSH_PIPE_CHUNK!=used) {
                if(block!=dsh_run_block) dsh_heap_free(block);
                return DSH_ERROR;
        }
        for(i=0U;i<3U;++i) if(fdmask&(1U<<i)) block[used++]=SYS_RUN_FD_MAP(i,i);
        run=(struct sys_run_v2 *)block;
        run->version_words=SYS_RUN_HEADER(SYS_RUN_VERSION_2,used);
        run->flags=mode;run->pgrp=pgrp;
        run->fdmap_count=(fdmask&1U)+((fdmask>>1U)&1U)+((fdmask>>2U)&1U);
        run->argc=chunks+2U;run->envc=0U;
        pid=dsys_run(run);
        if(block!=dsh_run_block) dsh_heap_free(block);
        if(pid<0) return DSH_ERROR;
        *pidp=pid;
        return 0;
}

static int
dsh_pipe_get(const kword_t **p,const kword_t *end,kword_t *value)
{
        if(*p>=end) return -1;
        *value=*(*p)++;
        return 0;
}

static const kword_t *
dsh_pipe_next(const kword_t **p,const kword_t *end)
{
        const kword_t *r=*p;
        unsigned int words;
        if(r>=end || r[0]>DSH_S6_MAX_CHARS) return 0;
        words=1U+((unsigned int)r[0]+5U)/6U;
        if(words>(unsigned int)(end-r)) return 0;
        *p=r+words;
        return r;
}

static int
dsh_pipe_s6(const kword_t **p,const kword_t *end,struct dsh_s6 *v)
{
        const kword_t *r=dsh_pipe_next(p,end);
        return !r || dsh_s6_from_counted(v,r);
}

/* Decode all state before running any command. The only borrowed data
 * are counted positional/command arguments in this worker's own block.
 * Even malformed manually-invoked worker records cannot create pointers. */
int
dsh_pipeline_worker_v140(struct dsh_state *st,int argc,kword_t **argv)
{
        struct dsh_s6 name,value;
        kword_t *block,*posargs[DSH_MAX_ARGS],*cmdargs[DSH_MAX_ARGS];
        const kword_t *p,*end,*r;
        kword_t v;
        unsigned int words=0U,i,j,n,cmdc;
        int rc=DSH_ERROR;
        if(argc<3 || argc>(int)SYS_RUN_ARG_MAX) return DSH_ERROR;
        for(i=2U;i<(unsigned int)argc;++i) {
                v=argv[i][0];
                if(!v || v>6U*DSH_PIPE_CHUNK || v%6U ||
                    (i+1U<(unsigned int)argc && v!=6U*DSH_PIPE_CHUNK)) return DSH_ERROR;
                words+=(unsigned int)v/6U;
                if(words>DSH_RUN_WORDS) return DSH_ERROR;
        }
        block=dsh_heap_alloc(words);
        if(!block) return DSH_ERROR;
        n=0U;
        for(i=2U;i<(unsigned int)argc;++i)
                for(j=0U;j<(unsigned int)argv[i][0]/6U;++j) block[n++]=argv[i][j+1U];
        p=block;end=block+words;
        if(dsh_pipe_get(&p,end,&v) || v!=DSH_PIPE_MAGIC ||
            dsh_pipe_get(&p,end,&v) || v>0777777UL) goto done;
        st->status=(unsigned int)v;
        if(dsh_pipe_get(&p,end,&v) || v>7U) goto done;
        dsh_pipe_mask=(unsigned int)v;
        if(dsh_pipe_get(&p,end,&v) || (v>DSH_S6_MAX_CHARS && v!=S6OPT_END_OFFSET)) goto done;
        dsh_opt_offset=(unsigned int)v;
        if(dsh_pipe_s6(&p,end,&st->identity) || dsh_pipe_get(&p,end,&v) ||
            v>DSH_MAX_ARGS) goto done;
        st->argc=(unsigned int)v;
#ifndef DSH_PIPE_COMPACT
        st->arg0=&st->identity;st->args=0;
#endif
        for(i=0U;i<st->argc;++i) {
                r=dsh_pipe_next(&p,end);if(!r) goto done;
                posargs[i]=(kword_t *)r;
        }
        st->counted_args=posargs;
        i=0U;
        for(;;) {
                if(dsh_pipe_get(&p,end,&v)) goto done;
                if(!v) break;
                if(++i>DSH_MAX_VARS || v>2U || dsh_pipe_s6(&p,end,&name) ||
                    !name.len || dsh_pipe_s6(&p,end,&value) ||
                    dsh_var_set(st,&name,&value,v==2U)) goto done;
        }
        i=0U;
        for(;;) {
                if(dsh_pipe_s6(&p,end,&name)) goto done;
                if(!name.len) break;
                if(i>=DSH_MAX_ALIASES || dsh_pipe_s6(&p,end,&value)) goto done;
                if(name.len+value.len>DSH_S6_MAX_CHARS-1U) goto done;
#ifdef DSH_PIPE_COMPACT
                st->aliases[i]=(struct dsh_alias *)dsh_heap_alloc(DSH_ALIAS_PAIR_WORDS);
                if(!st->aliases[i]) goto done;
                {
                        kword_t *pair=(kword_t *)st->aliases[i];
                        unsigned int size=dsh_record_copy((const kword_t *)&name,pair);
                        (void)dsh_record_copy((const kword_t *)&value,pair+size);
                }
#else
                st->aliases[i]=(struct dsh_alias *)dsh_heap_alloc(sizeof(struct dsh_alias)/sizeof(kword_t));
                if(!st->aliases[i]) goto done;
                st->aliases[i]->name=name;st->aliases[i]->value=value;
#endif
                ++i;
        }
        if(dsh_pipe_load_functions(&p,end) || dsh_pipe_get(&p,end,&v) ||
            v>DSH_MAX_ARGS) goto done;
        cmdc=(unsigned int)v;
        if(!cmdc) {
                if(dsh_pipe_get(&p,end,&v) || v!=(kword_t)(end-p) ||
                    pf62_validate(p,(unsigned int)v)) goto done;
                dsh_pipeline_worker_active=1U;
#ifdef DSH_PIPE_COMPACT
                rc=ir60_run_records(st,end-1U);
#else
                rc=dsh_group_run_records(st,end-1U);
#endif
                rc=dsh_trap_finish(st,rc);
                goto done;
        }
        for(i=0U;i<cmdc;++i) {
                r=dsh_pipe_next(&p,end);if(!r) goto done;
                cmdargs[i]=(kword_t *)r;
        }
        if(p!=end) goto done;
        dsh_pipeline_worker_active=1U;
#ifdef DSH_PIPE_COMPACT
        rc=dsh_exec_simple_expanded(st,0U,0,cmdc,cmdargs,0,1,0,0U,0U,0);
#else
        {
                struct dsh_node node;
                dsh_node_clear(&node,DSH_N_SIMPLE);
                rc=dsh_exec_simple_expanded(st,&node,cmdc,cmdargs,0,1,0,0U,0U,0);
        }
#endif
        rc=dsh_trap_finish(st,rc);
done:
        dsh_heap_free(block);
        st->counted_args=0;st->argc=0;
        return rc;
}
