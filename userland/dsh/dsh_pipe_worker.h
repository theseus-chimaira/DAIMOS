/* Private, versioned RUN snapshot. Included after the executor so the
 * worker shares its existing builtin dispatcher and function store.
 * Every transport record contains 1..17 complete native words, expressed
 * as counted SIXBIT (no encoding loss, no pointer values). RUN copies the
 * entire packet atomically before a child can execute. No control pipe,
 * temporary file, separate kernel operation or partial parent transfer. */
#define DSH_PIPE_CHUNK 17U
#define DSH_PIPE_MAGIC 0446350606160UL /* DSH P1, private snapshot V140 */


static int
dsh_pipe_put(struct dsh_pipe_writer *w, kword_t value)
{
        int n=w->left,p=w->used;
        if(!n) ++p;
        if(p>=w->limit) return -1;
        if(!n) {
                ++w->chunks;
                n=DSH_PIPE_CHUNK;
        }
        if(w->block && p<w->capacity) {
                w->block[p+n-(DSH_PIPE_CHUNK+1)]=dsh_mul6(DSH_PIPE_CHUNK+1-n);
                w->block[p]=value;
        }
        w->used=p+1;
        w->left=n-1;
        return 0;
}

/* Emit a bounded span of native words. Return the next source word,
 * or null on admission failure. The empty span leaves p unchanged. */
static const kword_t *
dsh_pipe_words(struct dsh_pipe_writer *w,const kword_t *p,int n)
{
        while(--n>=0) if(dsh_pipe_put(w,*p++)) return 0;
        return p;
}

static int
dsh_pipe_record(struct dsh_pipe_writer *w,const kword_t *p)
{
        if(p[0]>DSH_S6_MAX_CHARS) return -1;
        return dsh_pipe_words(w,p,1U+dsh_q6((unsigned int)p[0]+5U)) ? 0 : -1;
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
dsh_snapshot_sections(int builtin)
{
#if DSH_MINIMAL_PROFILE
        if(builtin>=0 && builtin<24)
                return (unsigned int)((dsh_builtin_meta[builtin][1]>>4)&15UL);
#else
        (void)builtin;
#endif
        return DSH_SNAP_ALL;
}

/* Serialize only the shell state. The caller retains its payload view
 * and appends the argument records after this frame has returned.
 * Standard workers always receive every state section. */
#if DSH_MINIMAL_PROFILE
static int
dsh_pipe_snapshot(struct dsh_pipe_writer *w,struct dsh_state *st,
    unsigned int sections)
#else
static int
dsh_pipe_snapshot(struct dsh_pipe_writer *w,struct dsh_state *st)
#endif
{
        int i,positions;
#if !DSH_MINIMAL_PROFILE
        const unsigned int sections=DSH_SNAP_ALL;
#endif
        positions=(sections&DSH_SNAP_POS)?st->argc:0U;
        if(st->argc>DSH_MAX_ARGS ||
            dsh_pipe_put(w,DSH_PIPE_MAGIC) || dsh_pipe_put(w,st->status) ||
            dsh_pipe_put(w,dsh_pipe_mask&7U) || dsh_pipe_put(w,dsh_opt_offset) ||
#ifdef DSH_PACKED_STATE
            (st->identity ? dsh_pipe_record(w,st->identity) : dsh_pipe_put(w,0)) ||
#else
            dsh_pipe_record(w,(const kword_t *)&st->identity) ||
#endif
            dsh_pipe_put(w,positions)) return -1;
        {
                kword_t **posargs=st->counted_args;
                while(positions--) if(dsh_pipe_record(w,*posargs++)) return -1;
        }
        /* A zero kind terminates each bounded list. Export and local
         * visibility are captured, but restoration frames are not shared. */
        if(sections&DSH_SNAP_VAR) for(i=0;i<(int)DSH_MAX_VARS;) {
                const struct dsh_var *var=dsh_var_at(st,i++);
                kword_t meta=var?var->meta:0;
                const kword_t *p;
                unsigned int length;
                /* The payload is canonical packed name then value.
                 * The returned cursor is the value start: no separate
                 * name word count is live across encoder calls. */
                if(!meta || (meta&DSH_VAR_HIDDEN)) continue;
                length=(unsigned int)((meta>>DSH_VAR_NAME_SHIFT)&DSH_VAR_LENGTH_MASK);
                if(dsh_pipe_put(w,(meta&DSH_VAR_EXPORTED)?2U:1U) ||
                    dsh_pipe_put(w,length)) return -1;
                p=dsh_pipe_words(w,DSH_VAR_PAYLOAD(var),dsh_q6(length+5U));
                length=(unsigned int)((meta>>DSH_VAR_VALUE_SHIFT)&DSH_VAR_LENGTH_MASK);
                if(!p || dsh_pipe_put(w,length) ||
                    !dsh_pipe_words(w,p,dsh_q6(length+5U)))
                        return -1;
        }
        if(dsh_pipe_put(w,0U)) return -1;
        if(sections&DSH_SNAP_ALIAS) for(i=0;i<(int)DSH_MAX_ALIASES;++i) {
                if(!st->aliases[i]) continue;
                if(dsh_pipe_record(w,st->aliases[i]) ||
                    dsh_pipe_record(w,dsh_alias_value(st->aliases[i]))) return -1;
        }
        return dsh_pipe_put(w,0U) ||
            ((sections&DSH_SNAP_FUNC)?dsh_pipe_send_functions(w):dsh_pipe_put(w,0U));
}

/* Finish the existing wire format with counted arguments (or the
 * standard profile's postfix body form). No state frame remains live. */
static int
dsh_pipe_payload(struct dsh_pipe_writer *w,unsigned int argc,kword_t **argv,
    const kword_t *body,unsigned int body_words)
{
#if DSH_MINIMAL_PROFILE
        (void)body;(void)body_words;
        if(!argc) return -1;
#else
        if(!argc && (!body || !body_words)) return -1;
#endif
        if(argc>DSH_MAX_ARGS || dsh_pipe_put(w,argc)) return -1;
#if !DSH_MINIMAL_PROFILE
        if(!argc) return dsh_pipe_put(w,body_words) ||
            !dsh_pipe_words(w,body,body_words);
#endif
        while(argc--) if(dsh_pipe_record(w,*argv++)) return -1;
        return 0;
}

#if DSH_MINIMAL_PROFILE
static int
dsh_launch_pipeline_worker_minimal(struct dsh_state *st,unsigned int argc,
    kword_t **argv,unsigned int mode,unsigned int pgrp,int *pidp,int builtin)
#else
static int
dsh_launch_pipeline_worker(struct dsh_state *st,unsigned int argc,
    kword_t **argv,unsigned int mode,unsigned int pgrp,int *pidp,int builtin,
    const kword_t *body,unsigned int body_words)
#endif
{
        /* Minimal profile does not launch a subtree by -P140. */
#if !DSH_MINIMAL_PROFILE
        (void)body; (void)body_words;
#endif
        return dsh_launch_request(st,0,argc,argv,0,1,mode,pgrp,pidp,
            dsh_snapshot_sections(builtin));
}

static int
dsh_pipe_count(const kword_t **p,const kword_t *end,
    unsigned int limit)
{
        kword_t value;
        if(*p>=end) return -1;
        value=*(*p)++;
        if(value>limit) return -1;
        return (int)value;
}

static const kword_t *
dsh_pipe_next(const kword_t **p,const kword_t *end)
{
        const kword_t *r=*p;
        unsigned int words;
        if(r>=end || r[0]>DSH_S6_MAX_CHARS) return 0;
        words=1U+dsh_q6((unsigned int)r[0]+5U);
        if(words>(unsigned int)(end-r)) return 0;
        *p=r+words;
        return r;
}

/* The vector points into the owned, bounded receive block. */
static int
dsh_pipe_vector(const kword_t **p,const kword_t *end,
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
dsh_pipe_unpack(int argc,kword_t **argv)
{
        kword_t *src,*dst;
        kword_t v;
        int words=0;
        int i,n;
        if(argc<3 || argc>(int)SYS_RUN_ARG_MAX || !argv[2]) return 0;
        src=argv[2];
        /* All but the final chunk have exactly 17 payload words. */
        for(i=2;i<argc-1;++i) {
                if(argv[i]!=src || *src!=6U*DSH_PIPE_CHUNK) return 0;
                words+=(int)DSH_PIPE_CHUNK;
                if(words>(int)DSH_RUN_WORDS) return 0;
                src+=DSH_PIPE_CHUNK+1;
        }
        if(argv[i]!=src || !(v=*src) || v>6U*DSH_PIPE_CHUNK) return 0;
        n=(int)dsh_q6((unsigned int)v);
        if(dsh_mul6((unsigned int)n)!=v || words+n>(int)DSH_RUN_WORDS) return 0;
        words+=n;
        /* Admission is complete. The total word count bounds the
         * final chunk; no header needs to be decoded a second time. */
        dst=src=argv[2];
        i=words;
        while(i) {
                n=i<(int)DSH_PIPE_CHUNK?i:(int)DSH_PIPE_CHUNK;
                i-=n;
                ++src;
                while(n--) *dst++=*src++;
        }
        return words;
}

/* Decode all state before running any command. The only borrowed data
 * are counted positional/command arguments in this worker's own block.
 * Even malformed manually-invoked worker records cannot create pointers. */
static int
dsh_pipe_receive(struct dsh_state *st,int argc,kword_t **argv,
    kword_t **posargs,kword_t **cmdargs)
{
        kword_t *block;
        const kword_t *p,*end,*r,*name,*value;
        int v;
        unsigned int words,i,cmdc;
        words=dsh_pipe_unpack(argc,argv);
        if(!words) return 0;
        block=argv[2];
        end=block+words;
        /* The fixed four-word prefix is admitted before reading any field. */
        if(words<4U || block[0]!=DSH_PIPE_MAGIC || block[1]>0777777UL ||
            block[2]>7U || (block[3]>DSH_S6_MAX_CHARS &&
            block[3]!=S6OPT_END_OFFSET)) goto done;
        st->status=(unsigned int)block[1];
        dsh_pipe_mask=(unsigned int)block[2];
        dsh_opt_offset=(unsigned int)block[3];
        p=block+4U;
        r=dsh_pipe_next(&p,end);
#ifdef DSH_PACKED_STATE
        if(!r) goto done;
        st->identity=r;
        if((v=dsh_pipe_count(&p,end,DSH_MAX_ARGS))<0) goto done;
#else
        if(!r || dsh_s6_from_counted(&st->identity,r) ||
            (v=dsh_pipe_count(&p,end,DSH_MAX_ARGS))<0) goto done;
#endif
        st->argc=(unsigned int)v;
        if(dsh_pipe_vector(&p,end,posargs,st->argc)) goto done;
        st->counted_args=posargs;
        i=0U;
        for(;;) {
                if((v=dsh_pipe_count(&p,end,2U))<0) goto done;
                if(!v) break;
                if(++i>DSH_MAX_VARS ||
                    !(name=dsh_pipe_next(&p,end)) || !name[0] ||
                    !(value=dsh_pipe_next(&p,end)) ||
                    dsh_var_set_counted(st,name,value,v==2U)) goto done;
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
                dsh_alias_store(st->aliases[i],name,value);
                ++i;
        }
        if(dsh_pipe_load_functions(&p,end) || (v=dsh_pipe_count(&p,end,DSH_MAX_ARGS))<0) goto done;
        cmdc=(unsigned int)v;
        if(!cmdc || dsh_pipe_vector(&p,end,cmdargs,cmdc) || p!=end)
                goto done;
        return (int)cmdc;
done:
        st->counted_args=0;st->argc=0;
        return 0;
}

/* The resident wrapper owns the positional and command vectors for
 * the complete execution. Decoder frames have already unwound. */
int
dsh_pipeline_worker(struct dsh_state *st,int argc,kword_t **argv)
{
        kword_t *posargs[DSH_MAX_ARGS],*cmdargs[DSH_MAX_ARGS];
        int cmdc=dsh_pipe_receive(st,argc,argv,posargs,cmdargs);
        int rc;
        if(!cmdc) return DSH_ERROR;
        dsh_pipeline_worker_active=1U;
        rc=dsh_exec_simple_expanded(st,(unsigned int)cmdc,cmdargs,1UL,0UL,0,0,0U);
        rc=dsh_trap_finish(st,rc);
        st->counted_args=0;st->argc=0;
        return rc;
}
