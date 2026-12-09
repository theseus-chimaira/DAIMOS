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
        /* All indices are bounded by DSH_RUN_WORDS. Count past the
         * writable prefix but never past the admission bound. */
        int used,limit,capacity,chunks,left;
};

static int
dsh_pipe_put(struct dsh_pipe_writer *w, kword_t value)
{
        int n,p=w->used;
        if(!w->left) {
                if(p+1>=w->limit) return -1;
                ++p;
                ++w->chunks;
                w->left=DSH_PIPE_CHUNK;
        } else if(p>=w->limit) return -1;
        n=(int)DSH_PIPE_CHUNK+1-w->left;
        if(w->block && p<w->capacity) {
                w->block[p-n]=n*6;
                w->block[p]=value;
        }
        w->used=p+1;
        --w->left;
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
        return dsh_pipe_words(w,p,1U+(unsigned int)(((int)p[0]+5)/6));
}

/* Variant-specific functions use the same validated pointer-free postfix
 * representation. Parent-side definitions never travel as native pointers. */
static int dsh_pipe_send_functions(struct dsh_pipe_writer *w);
static int dsh_pipe_load_functions(const kword_t **p,const kword_t *end);
static int dsh_group_run_records(struct dsh_state *,const kword_t *);

/* V195: already-expanded simple builtins need only their own state.
 * Unknown/dynamic commands retain the complete V140 snapshot. Empty
 * sections use the existing wire terminators; no new RUN format. */
#define DSH_SNAP_POS 1U
#define DSH_SNAP_VAR 2U
#define DSH_SNAP_ALIAS 4U
#define DSH_SNAP_FUNC 8U
#define DSH_SNAP_ALL 15U

static unsigned int
dsh_snapshot_sections_v195(int builtin)
{
#if DSH_MINIMAL_PROFILE
        switch (builtin) {
        case DSH_BI_EXIT:
        case DSH_BI_CD:
        case DSH_BI_UMASK:
                return 0U;
        case DSH_BI_UNSET:
        case DSH_BI_EXPORT:
        case DSH_BI_READ:
                return DSH_SNAP_VAR;
        case DSH_BI_SHIFT:
                return DSH_SNAP_POS;
        case DSH_BI_GETOPTS:
                return DSH_SNAP_VAR | DSH_SNAP_POS;
        case DSH_BI_ALIAS:
        case DSH_BI_UNALIAS:
                return DSH_SNAP_ALIAS;
        default:
                break;
        }
#else
        (void)builtin;
#endif
        return DSH_SNAP_ALL;
}

static int
dsh_pipe_snapshot(struct dsh_pipe_writer *w,struct dsh_state *st,
    unsigned int argc,kword_t **argv,unsigned int sections,
    const kword_t *body,unsigned int body_words)
{
        unsigned int i,positions;

#if DSH_MINIMAL_PROFILE
        (void)body; (void)body_words;
        if (!argc) return -1;
#endif
        positions=(sections&DSH_SNAP_POS)?st->argc:0U;
        if(argc>DSH_MAX_ARGS || (!argc && (!body || !body_words)) ||
            st->argc>DSH_MAX_ARGS ||
            dsh_pipe_put(w,DSH_PIPE_MAGIC) || dsh_pipe_put(w,st->status) ||
            dsh_pipe_put(w,dsh_pipe_mask&7U) || dsh_pipe_put(w,dsh_opt_offset) ||
            dsh_pipe_record(w,(const kword_t *)&st->identity) ||
            dsh_pipe_put(w,positions)) return -1;
        for(i=0U;i<positions;++i) {
                if(dsh_pipe_record(w,st->counted_args[i])) return -1;
        }
        /* A zero kind terminates each bounded list. Export and local
         * visibility are captured, but restoration frames are not shared. */
        if(sections&DSH_SNAP_VAR) for(i=0U;i<DSH_MAX_VARS;++i) {
                const struct dsh_var *var=&st->vars[i];
                kword_t meta=var->meta;
                const kword_t *p;
                unsigned int nl,vl,nw;
                /* The payload is canonical packed name then value.
                 * Borrow it only until the synchronous encoder returns. */
                if(!meta || (meta&DSH_VAR_HIDDEN)) continue;
                nl=(unsigned int)((meta>>DSH_VAR_NAME_SHIFT)&DSH_VAR_LENGTH_MASK);
                vl=(unsigned int)((meta>>DSH_VAR_VALUE_SHIFT)&DSH_VAR_LENGTH_MASK);
                p=DSH_VAR_PAYLOAD(var);
                nw=(unsigned int)(((int)nl+5)/6);
                if(dsh_pipe_put(w,(meta&DSH_VAR_EXPORTED)?2U:1U) ||
                    dsh_pipe_put(w,nl) || dsh_pipe_words(w,p,nw) ||
                    dsh_pipe_put(w,vl) ||
                    dsh_pipe_words(w,p+nw,(unsigned int)(((int)vl+5)/6)))
                        return -1;
        }
        if(dsh_pipe_put(w,0U)) return -1;
        if(sections&DSH_SNAP_ALIAS) for(i=0U;i<DSH_MAX_ALIASES;++i) {
                if(!st->aliases[i]) continue;
                if(dsh_pipe_record(w,st->aliases[i]) ||
                    dsh_pipe_record(w,dsh_alias_value_v200(st->aliases[i]))) return -1;
        }
        if(dsh_pipe_put(w,0U) ||
            ((sections&DSH_SNAP_FUNC)?dsh_pipe_send_functions(w):dsh_pipe_put(w,0U)) ||
            dsh_pipe_put(w,argc)) return -1;
#if !DSH_MINIMAL_PROFILE
        if(!argc) return dsh_pipe_put(w,body_words) ||
            dsh_pipe_words(w,body,body_words);
#endif
        for(i=0U;i<argc;++i) if(dsh_pipe_record(w,argv[i])) return -1;
        return 0;
}

static int
dsh_launch_pipeline_worker(struct dsh_state *st,unsigned int argc,
    kword_t **argv,unsigned int mode,unsigned int pgrp,int *pidp,int builtin,
    const kword_t *body,unsigned int body_words)
{
        /* Path plus two counted arguments, DSH and -P140. The remaining
         * arguments are opaque full-word transport records. */
        static const kword_t prefix[]={020UL,0176371636445UL,0551745704543UL,
                0174463500000UL,3UL,0446350000000UL,5UL,0156021242000UL};
        struct dsh_pipe_writer w;
        unsigned int used,words,chunks,fdmask,i;
        unsigned int sections=dsh_snapshot_sections_v195(builtin);
        int pid;
        kword_t *block;
        fdmask=dsh_run_fdmask_v202(0,1);
        /* Ordinary short RUN and worker RUN use the same scratch policy:
         * fill once while counting, then allocate exactly and replay only
         * if the complete packet exceeds the resident scratch. */
        block=dsh_run_block;
        w.block=block;
        w.used=SYS_RUN_V2_FIXED_WORDS+sizeof(prefix)/sizeof(prefix[0]);
        w.limit=DSH_RUN_WORDS-3U;
        w.capacity=DSH_RUN_LOCAL_WORDS;
        w.chunks=w.left=0;
        if(dsh_pipe_snapshot(&w,st,argc,argv,sections,body,body_words)) return DSH_ERROR;
        chunks=(unsigned int)w.chunks;
        used=(unsigned int)w.used;
        words=used+dsh_run_map_count_v202(fdmask);
        if(words>DSH_RUN_WORDS || chunks+2U>SYS_RUN_ARG_MAX) return DSH_ERROR;
        if(words>DSH_RUN_LOCAL_WORDS) {
                block=dsh_heap_alloc(words);
                if(!block) return DSH_ERROR;
                w.block=block;
                w.used=SYS_RUN_V2_FIXED_WORDS+sizeof(prefix)/sizeof(prefix[0]);
                w.limit=w.capacity=(int)used;
                w.chunks=w.left=0;
                if(dsh_pipe_snapshot(&w,st,argc,argv,sections,body,body_words) ||
                    w.used!=(int)used || w.chunks!=(int)chunks) {
                        dsh_heap_free(block);
                        return DSH_ERROR;
                }
        }
        for(i=0U;i<sizeof(prefix)/sizeof(prefix[0]);++i)
                block[SYS_RUN_V2_FIXED_WORDS+i]=prefix[i];
        if(dsh_run_finish_v202(block,words,used,chunks+2U,0U,
            0,1,fdmask,mode,pgrp)!=(int)words) pid=-1;
        else pid=dsys_run((struct sys_run_v2 *)block);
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
        words=1U+(unsigned int)(((int)r[0]+5)/6);
        if(words>(unsigned int)(end-r)) return 0;
        *p=r+words;
        return r;
}

/* The vector points into the owned, bounded receive block. */
static int
dsh_pipe_vector_v213(const kword_t **p,const kword_t *end,
    kword_t **args,unsigned int count)
{
        while(count--) {
                const kword_t *r=dsh_pipe_next(p,end);
                if(!r) return -1;
                *args++=(kword_t *)r;
        }
        return 0;
}

/* Native RUN/EXEC startup owns a contiguous writable sequence of
 * counted records below the initial stack pointer (vm_space_startup).
 * Validate every chunk and its extent before compacting forward.
 * No pointer outside that sequence is retained or modified. */
static unsigned int
dsh_pipe_unpack_v214(int argc,kword_t **argv)
{
        kword_t *src,*dst;
        unsigned int words=0;
        int i,n,j;
        if(argc<3 || argc>(int)SYS_RUN_ARG_MAX || !argv[2]) return 0;
        src=argv[2];
        for(i=2;i<argc;++i) {
                kword_t v;
                if(argv[i]!=src) return 0;
                v=*src;
                if(!v || v>6U*DSH_PIPE_CHUNK ||
                    (i+1<argc && v!=6U*DSH_PIPE_CHUNK)) return 0;
                n=(int)v/6;
                if(n*6!=(int)v) return 0;
                words+=(unsigned int)n;
                if(words>DSH_RUN_WORDS) return 0;
                src+=n+1;
        }
        dst=argv[2];
        for(i=2;i<argc;++i) {
                src=argv[i];
                n=(int)*src++/6;
                for(j=0;j<n;++j) *dst++=*src++;
        }
        return words;
}

/* Decode all state before running any command. The only borrowed data
 * are counted positional/command arguments in this worker's own block.
 * Even malformed manually-invoked worker records cannot create pointers. */
int
dsh_pipeline_worker_v140(struct dsh_state *st,int argc,kword_t **argv)
{
        kword_t *block,*posargs[DSH_MAX_ARGS],*cmdargs[DSH_MAX_ARGS];
        const kword_t *p,*end,*r,*name,*value;
        kword_t v;
        unsigned int words,i,cmdc;
        int rc=DSH_ERROR;
        words=dsh_pipe_unpack_v214(argc,argv);
        if(!words) return DSH_ERROR;
        block=argv[2];
        p=block;end=block+words;
        if(dsh_pipe_get(&p,end,&v) || v!=DSH_PIPE_MAGIC ||
            dsh_pipe_get(&p,end,&v) || v>0777777UL) goto done;
        st->status=(unsigned int)v;
        if(dsh_pipe_get(&p,end,&v) || v>7U) goto done;
        dsh_pipe_mask=(unsigned int)v;
        if(dsh_pipe_get(&p,end,&v) || (v>DSH_S6_MAX_CHARS && v!=S6OPT_END_OFFSET)) goto done;
        dsh_opt_offset=(unsigned int)v;
        r=dsh_pipe_next(&p,end);
        if(!r || dsh_s6_from_counted(&st->identity,r) ||
            dsh_pipe_get(&p,end,&v) || v>DSH_MAX_ARGS) goto done;
        st->argc=(unsigned int)v;
        st->arg0=&st->identity;
        if(dsh_pipe_vector_v213(&p,end,posargs,st->argc)) goto done;
        st->counted_args=posargs;
        i=0U;
        for(;;) {
                if(dsh_pipe_get(&p,end,&v)) goto done;
                if(!v) break;
                if(++i>DSH_MAX_VARS || v>2U ||
                    !(name=dsh_pipe_next(&p,end)) || !name[0] ||
                    !(value=dsh_pipe_next(&p,end)) ||
                    dsh_var_set_counted_v213(st,name,value,v==2U)) goto done;
        }
        i=0U;
        for(;;) {
                name=dsh_pipe_next(&p,end);
                if(!name) goto done;
                if(!name[0]) break;
                if(i>=DSH_MAX_ALIASES || !(value=dsh_pipe_next(&p,end)))
                        goto done;
                if(name[0]+value[0]>DSH_S6_MAX_CHARS-1U) goto done;
                st->aliases[i]=dsh_heap_alloc(DSH_ALIAS_PAIR_WORDS);
                if(!st->aliases[i]) goto done;
                dsh_alias_store_v213(st->aliases[i],name,value);
                ++i;
        }
        if(dsh_pipe_load_functions(&p,end) || dsh_pipe_get(&p,end,&v) ||
            v>DSH_MAX_ARGS) goto done;
        cmdc=(unsigned int)v;
        if(!cmdc) {
#if DSH_MINIMAL_PROFILE
                goto done;
#else
                if(dsh_pipe_get(&p,end,&v) || v!=(kword_t)(end-p) ||
                    pf62_validate(p,(unsigned int)v)) goto done;
                dsh_pipeline_worker_active=1U;
                rc=dsh_group_run_records(st,end-1U);
                rc=dsh_trap_finish(st,rc);
                goto done;
#endif
        }
        if(dsh_pipe_vector_v213(&p,end,cmdargs,cmdc) || p!=end) goto done;
        dsh_pipeline_worker_active=1U;
        rc=dsh_exec_simple_expanded(st,0U,0,cmdc,cmdargs,0,1,0U,0U,0);
        rc=dsh_trap_finish(st,rc);
done:
        st->counted_args=0;st->argc=0;
        return rc;
}
