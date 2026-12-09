/* Stored functions are already in the worker wire representation. */
static int
dsh_pipe_send_functions(struct dsh_pipe_writer *w)
{
        unsigned int i,n;
        for(i=0U;i<DSH_MAX_FUNCS;++i) {
                const struct dsh_function_store *f=&dsh_functions[i];
                if(!f->name) continue;
                if(dsh_pipe_record(w,f->name)) return -1;
                n=PF62_SPAN(f->name[-1]);
                if(dsh_pipe_put(w,n) || dsh_pipe_words(w,f->name-n,n)) return -1;
        }
        return dsh_pipe_put(w,0U);
}

static int
dsh_pipe_load_functions(const kword_t **p,const kword_t *end)
{
        const kword_t *name;
        int n;
        unsigned int slot=0U;
        for(;;) {
                name=dsh_pipe_next(p,end);
                if(!name) return -1;
                if(!name[0]) return 0;
                if(slot>=DSH_MAX_FUNCS || (n=dsh_pipe_count_v239(p,end,PF62_MAX_WORDS))<=0 ||
                    n>end-*p || pf62_validate(*p,(unsigned int)n))
                        return -1;
                if(dsh_store_function_v213(&dsh_functions[slot],
                    *p+(unsigned int)n-1U,name)) return -1;
                ++slot;
                *p+=(unsigned int)n;
        }
}
