/* Function snapshots own the same bounded number of nodes as DEF. The
 * regular executor lowers/lifts pointer-free postfix; the compact one
 * already stores it. No process-local address is copied into RUN. */
#ifndef DSH_PIPE_COMPACT
#include "dsh_pipe_ir_v140.h"

static int
dsh_pipe_lower(struct dsh_pipe_writer *w,const struct dsh_node *nodes,
    unsigned int idx)
{
        const struct dsh_node *n=&nodes[idx];
        unsigned int i,flags=0U,start=w->count,count=1U;
        int child;
        for(i=0U;i<n->argc;++i)
                if(dsh_pipe_words(w,n->args[i],dsh_record_words(n->args[i]))) return -1;
        if(n->type==DSH_N_SIMPLE) {
                flags=n->child[DSH_NODE_FLAGS];
                flags=(flags&017U)|(DSH_SUBST_INDEX(flags)<<4U);
                for(i=0U;i<(flags&DSH_REDIR_COUNT);++i)
                        if(dsh_pipe_words(w,n->redir[i],dsh_record_words(n->redir[i]))) return -1;
        } else {
                if((n->type==DSH_N_IF && n->child[2]!=DSH_NONE) ||
                    (n->type==DSH_N_CASE_ARM && n->child[1]!=DSH_NONE)) flags=1U;
                for(i=0U;i<(n->type==DSH_N_IF?3U:2U);++i) {
                        if(n->child[i]==DSH_NONE) continue;
                        child=dsh_pipe_lower(w,nodes,n->child[i]);
                        if(child<0) return -1;
                        count+=(unsigned int)child;
                }
        }
        if(dsh_pipe_put(w,(kword_t)n->type|((kword_t)(w->count-start+1U)<<5U)|
            ((kword_t)count<<15U)|((kword_t)n->argc<<20U)|((kword_t)flags<<25U))) return -1;
        return (int)count;
}

/* Same traversal for exact allocation size and materialization. A fully
 * validated tree has strictly decreasing spans and at most eight nodes. */
static unsigned int
dsh_pipe_lift(struct dsh_node *nodes,kword_t *data,unsigned int *used,
    unsigned int *words,const kword_t *root)
{
        unsigned int here=(*used)++,i,type=PF62_TYPE(*root),argc=PF62_ARGC(*root);
        unsigned int flags=PF62_SIMPLE_FLAGS(*root),n;
        struct dsh_node *node=nodes?nodes+here:0;
        const kword_t *p=PF62_START(root),*child;
        if(node) {
                dsh_node_clear(node,(int)type);
                node->argc=argc;
                node->args=(dsh_record *)(data+*words);
        }
        *words+=argc;
        for(i=0U;i<argc;++i) {
                if(node) node->args[i]=data+*words;
                n=dsh_record_copy(p,node?data+*words:0);*words+=n;p+=n;
        }
        if(type==DSH_N_SIMPLE) {
                if(node) node->child[DSH_NODE_FLAGS]=flags;
                for(i=0U;i<(flags&DSH_REDIR_COUNT);++i) {
                        if(node) node->redir[i]=data+*words;
                        n=dsh_record_copy(p,node?data+*words:0);*words+=n;p+=n;
                }
        } else {
                for(i=0U;i<children(*root);++i) {
                        child=pf62_child(root,i);
                        n=dsh_pipe_lift(nodes,data,used,words,child);
                        if(node) node->child[i]=n;
                }
        }
        return here;
}
#endif

static int
dsh_pipe_send_functions(struct dsh_pipe_writer *w)
{
        unsigned int i,n;
        for(i=0U;i<DSH_MAX_FUNCS;++i) {
                const struct dsh_function_store *f=&dsh_functions[i];
                if(!f->name) continue;
                if(dsh_pipe_record(w,f->name)) return -1;
#ifdef DSH_PIPE_COMPACT
                n=PF62_SPAN(f->name[-1]);
                if(dsh_pipe_put(w,n) || dsh_pipe_words(w,f->name-n,n)) return -1;
#else
                {
                        struct dsh_pipe_writer count=*w;
                        count.block=0;
                        if(dsh_pipe_lower(&count,f->nodes,0U)<0) return -1;
                        n=count.count-w->count;
                        if(dsh_pipe_put(w,n) || dsh_pipe_lower(w,f->nodes,0U)<0) return -1;
                }
#endif
        }
        return dsh_pipe_put(w,0U);
}

static int
dsh_pipe_load_functions(const kword_t **p,const kword_t *end)
{
        const kword_t *name,*root;
        kword_t n,*body;
        unsigned int slot=0U,count,nw;
        for(;;) {
                name=dsh_pipe_next(p,end);
                if(!name) return -1;
                if(!name[0]) return 0;
                if(slot>=DSH_MAX_FUNCS || dsh_pipe_get(p,end,&n) || !n ||
                    n>(kword_t)(end-*p) || pf62_validate(*p,(unsigned int)n)) return -1;
                root=*p+(unsigned int)n-1U;count=PF62_COUNT(*root);
                if(dsh_function_nodes_used+count>DSH_FUNC_MAX_NODES) return -1;
                nw=dsh_record_words(name);
#ifdef DSH_PIPE_COMPACT
                body=dsh_heap_alloc((unsigned int)n+nw);
                if(!body) return -1;
                {
                        unsigned int i;
                        for(i=0U;i<(unsigned int)n;++i) body[i]=(*p)[i];
                }
                dsh_functions[slot].name=body+(unsigned int)n;
                (void)dsh_record_copy(name,body+(unsigned int)n);
#else
                {
                        unsigned int used=0U,words=0U,expected;
                        struct dsh_node *nodes;
                        (void)dsh_pipe_lift(0,0,&used,&words,root);
                        expected=words;
                        if(used!=count) return -1;
                        nodes=dsh_ast_alloc(count,words+nw);
                        if(!nodes) return -1;
                        body=(kword_t *)(nodes+count);
                        used=words=0U;
                        (void)dsh_pipe_lift(nodes,body,&used,&words,root);
                        if(used!=count || words!=expected) {
                                dsh_heap_free((kword_t *)nodes);return -1;
                        }
                        (void)dsh_record_copy(name,body+words);
                        dsh_functions[slot].name=body+words;
                        dsh_functions[slot].nodes=nodes;
                        dsh_functions[slot].used_nodes=count;
                }
#endif
                ++slot;dsh_function_nodes_used+=count;*p+=(unsigned int)n;
        }
}
