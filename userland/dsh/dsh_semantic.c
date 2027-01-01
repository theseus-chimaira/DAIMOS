/* Advisory completion for a simple command at the end of the editor line.
 * No executor, expansion, heap, resident index or command-specific hooks.
 * Scan twice with one packed word: locate the final segment, then interpret
 * its completed arguments against one on-demand SIXMD descriptor. */
#include "dsh.h"
#if DSH_ENABLE_COMPLETION
#include "sixmd-bundle.h"
#include "text.h"
#include "pdp10-sixbit.h"

#define CT_END 0
#define CT_WORD 1
#define CT_SEP 2
#define CT_REDIR 3
#define CT_DUP 4
#define CT_HERE 5
#define CT_EXPANSION 6
#define CT_BAD (-1)

/* Native counted paths, shared packed-only libc needs no character packer. */
/* Counted SIXBIT pathname: /SYSTEM/MANUAL/COMPLETE. */
static kword_t semantic_bundle_path[] = { 23U, 0176371636445UL, 0551755415665UL, 0415417435755UL, 0605445644500UL };
static kword_t passwd_path[] = { 14U, 0174357564651UL, 0471760416363UL, 0674400000000UL };


/* The line contains native SIXBIT, so space is the only stored whitespace.
 * Decode literal quotes/escapes. An open quote at EOL is a valid prefix;
 * append only safe literal suffix characters, leaving quotes as entered.
 * Expansion in completed arguments makes semantic placement uncertain. */
static int
semantic_scan(const struct dsh_line *line,unsigned int *pos,struct dsh_s6 *word)
{
        unsigned int p=*pos;
        int ch,q,next,type=CT_WORD;
        dsh_s6_clear(word);
        while(dsh_line_get(line,p)==' ')++p;
        ch=dsh_line_get(line,p);
        if(!ch){*pos=p;return CT_END;}
        if(ch=='#')return CT_BAD;
        if(ch=='$' && dsh_line_get(line,p+1U)=='(')return CT_BAD;
        if(ch==';'||ch=='!'||ch=='&'||ch=='('||ch==')'){
                *pos=p+1U;return CT_SEP;
        }
        if((ch=='1'||ch=='2') && dsh_line_get(line,p+1U)=='>'){
                if(dsh_line_get(line,p+2U)=='&' &&
                    dsh_line_get(line,p+3U)==(ch=='1'?'2':'1')){
                        *pos=p+4U;return CT_DUP;
                }
                if(ch=='2'){++p;ch='>';}
        }
        if(ch=='<'||ch=='>'){
                next=dsh_line_get(line,p+1U);*pos=p+1U;
                if(next==ch){++*pos;if(ch=='<')return CT_HERE;}
                return CT_REDIR;
        }
        q=0;
        while((ch=dsh_line_get(line,p))!=0){
                if(!q && (ch==' '||ch==';'||ch=='!'||ch=='&'||ch=='('||
                    ch==')'||ch=='<'||ch=='>'))break;
                ++p;
                if(ch=='$' && q!='\''){
                        if(dsh_line_get(line,p)=='(')return CT_BAD;
                        type=CT_EXPANSION;
                }
                if(!q && (ch=='*'||ch=='?'||ch=='['))type=CT_EXPANSION;
                if(!q && (ch=='\''||ch=='"')){q=ch;continue;}
                if(q==ch){q=0;continue;}
                if(ch=='\\' && q!='\''){
                        next=dsh_line_get(line,p);
                        if(!next)return CT_BAD;
                        if(!q||next=='"'||next=='\\'||next=='$'){ch=next;++p;}
                }
                if(dsh_s6_append(word,ch)!=0)return CT_BAD;
        }
        *pos=p;return type;
}

/* Use the basename only; no freshness/identity verification. */
/* Reuse the descriptor buffer for the search key, which is dead on a hit. */
static unsigned int
semantic_load(const struct dsh_s6 *name,unsigned long *desc)
{
        int i, start = 0, len = (int)name->len;
        unsigned int n;
        int fd;

        while ((i = u_s6_find(name->words, len, start, PDP10_SIXCHAR('/'))) >= 0)
                start = i + 1;
        if (start == len || len - start > (int)SCB_NAME_CHARS)
                return 0;
        for (i = 0; i < (int)SCB_NAME_WORDS; ++i)
                desc[i] = 0UL;
        u_s6_slice(desc, name->words, start, len - start);
        fd=dsh_fd_open(semantic_bundle_path,SYS_O_RDONLY);if(fd<0)return 0;
        n=sixmd_bundle_find(fd,desc,desc);
        return dsh_fd_close(fd)==0?n:0U;
}

/*
 * Match short option spellings from the command descriptor, including the
 * end-of-options marker when declared.
 */
static int
semantic_options(const unsigned long *desc,const struct dsh_s6 *word,
    struct dsh_s6 *match)
{
        struct dsh_s6 candidate;
        int i,n=(int)SCD_OPTIONS(desc[0]);
        int found=0,rc,ch;
        dsh_s6_clear(&candidate);
        candidate.len=2U;
        for(i=0;i<=n;++i){
                if(i==n){if(!(desc[0]&SCD_ENDOPT))break;ch='-';}
                else ch=(int)(sixmd_desc_option(desc,i)>>6)+040;
                candidate.words[0]=PDP10_SIX6('-',ch,' ',' ',' ',' ');
                rc=dsh_candidate(word,&candidate,match,0U,found,0);
                if(rc<0)return 0;
                found|=rc;
        }
        return found;
}

/*
 * Enumerate occupied process slots and match decimal process IDs within
 * reported slot limits.
 */
static int
semantic_processes(const struct dsh_s6 *word,struct dsh_s6 *match)
{
        /* The slot limits are consumed before querying any process. */
        union {
                struct sys_procinfo proc;
                struct sys_meminfo mem;
        } info;
        struct dsh_s6 candidate;
        int slots=SYS_PROC_SLOTS,i,used=SYS_PROC_SLOTS;
        int found=0,rc;
        if(dsys_meminfo(&info.mem)==0 && info.mem.process_slots_total<=SYS_PROC_SLOTS){
                slots=(int)info.mem.process_slots_total;
                if(info.mem.process_slots_used<=(unsigned int)slots)used=(int)info.mem.process_slots_used;
        }
        for(i=0U;i<slots&&used;++i){
                if(dsys_procinfo(i,&info.proc)!=0)continue;
                --used;if(!info.proc.pid)continue;
                dsh_s6_clear(&candidate);
                if(dsh_append_uint(&candidate,(unsigned int)info.proc.pid)!=0)continue;
                rc=dsh_candidate(word,&candidate,match,0U,found,0);
                if(rc<0)return 0;
                found|=rc;
        }
        return found;
}

/* Respect normal file permissions. No password service or privilege change.
 * Only the first field is exposed, and the record scratch is automatic. */
static int
semantic_users(const struct dsh_s6 *word,struct dsh_s6 *match)
{
        kword_t record[43];
        struct dsh_s6 candidate;
        int fd,n,found=0,rc;
        fd=dsh_fd_open(passwd_path,SYS_O_RDONLY);if(fd<0)return 0;
        while((n=u_text_getpacked_fd(fd,record,43U))>=0){
                int i,shift;
                const kword_t *p=record;
                /* Scan at most one name and its colon, six characters per word. */
                if(n>(int)DSH_S6_MAX_CHARS+1)n=DSH_S6_MAX_CHARS+1;
                for(i=0,shift=30;i<n;++i){
                        int ch=(int)((*p>>shift)&077UL);
                        if(ch==':'-040)goto name;
                        if(!ch||ch=='#'-040)break;
                        shift-=6;
                        if(shift<0){shift=30;++p;}
                }
                continue;
name:
                if(!i)continue;
                dsh_s6_clear(&candidate);
                if(dsh_s6_append_words(&candidate,i,record)!=0)continue;
                rc=dsh_candidate(word,&candidate,match,0U,found,0);
                if(rc<0){found=0;break;}found|=rc;
        }
        return dsh_fd_close(fd)==0&&n==U_TEXT_EOF&&found;
}

/* Dispatch the completion kind to command, path, process or user lookup. */
static int
complete_kind(unsigned int kind,const struct dsh_s6 *word,struct dsh_s6 *match)
{
        if(kind==SCD_COMMAND){
                unsigned int i;
                for(i=0U;i<word->len;++i)if(dsh_s6_get(word,i)=='/')
                        return dsh_complete_path(SCD_FILE,word,match);
                return dsh_complete_command(word,match);
        }
        if(kind==SCD_FILE||kind==SCD_DIR||kind==SCD_PATH||kind==SCD_DEVICE)
                return dsh_complete_path(kind,word,match);
        if(kind==SCD_PROCESS)return semantic_processes(word,match);
        if(kind==SCD_USER)return semantic_users(word,match);
        return 0;
}

/* Pending option kind and option admission occupy the left half;
 * the right half is the bounded descriptor operand index. */
#define DSH_COMPLETE_COUNT 0777777U
#define DSH_COMPLETE_KIND (017U<<18U)
#define DSH_COMPLETE_ALLOW (020U<<18U)

/*
 * Scan the final command segment, track redirections, options and operands,
 * and select descriptor-driven completion.
 */
int
dsh_complete_line(const struct dsh_line *line,struct dsh_s6 *word,
    struct dsh_s6 *match)
{
        unsigned long desc[SCD_MAX_WORDS];
        unsigned int pos=0U,command,active,before,state;
        int t,redir=0;

        if(!line||!word||line->len>DSH_LINE_MAX_CHARS)return 0;
        /* Remember the command itself, skipping leading redirections.
         * No completed command can start at the end of the line. */
        command=line->len;
        for(;;){
                before=pos;
                t=semantic_scan(line,&pos,word);
                if(t==CT_BAD)return 0;
                if(t==CT_END){active=pos;break;}
                if((t==CT_WORD||t==CT_EXPANSION)&&pos==line->len){
                        if(t==CT_EXPANSION)return 0;
                        active=before;break;
                }
                if(t==CT_SEP){command=line->len;redir=0;}
                else if(t==CT_REDIR||t==CT_HERE)redir=t;
                else if(t==CT_WORD||t==CT_EXPANSION){
                        if(!redir&&command==line->len)command=before;
                        redir=0;
                }
        }
        if(redir==CT_HERE)return 0;
        if(redir)return complete_kind(SCD_PATH,word,match);
        if(command==line->len)return complete_kind(SCD_COMMAND,word,match);

        /* The first pass has already checked the complete segment.
         * Unknown syntax can go directly to the active prefix. */
        pos=command;
        if(semantic_scan(line,&pos,word)!=CT_WORD||!semantic_load(word,desc))goto fallback;
        state=(SCD_OPTIONS(desc[0]) || (desc[0]&SCD_ENDOPT))?DSH_COMPLETE_ALLOW:0U;
        while(pos<active){
                t=semantic_scan(line,&pos,word);
                if(t==CT_REDIR||t==CT_HERE){
                        /* Skip the redirection target, including intervening
                         * operators, without consuming an option argument. */
                        do {
                                t=semantic_scan(line,&pos,word);
                        } while(pos<active && t!=CT_WORD && t!=CT_EXPANSION);
                        continue;
                }
                if(t==CT_EXPANSION)goto fallback;
                if(t!=CT_WORD)continue;
                if(state&DSH_COMPLETE_KIND){state&=~DSH_COMPLETE_KIND;continue;}
                if((state&DSH_COMPLETE_ALLOW) && word->len==2U &&
                    (word->words[0]>>30)==PDP10_SIXCHAR('-')){
                        int ch=(int)((word->words[0]>>24)&077UL);
                        int i;
                        if(ch==PDP10_SIXCHAR('-') && (desc[0]&SCD_ENDOPT)){
                                state&=~DSH_COMPLETE_ALLOW;
                                continue;
                        }
                        for(i=0;i<(int)SCD_OPTIONS(desc[0]);++i){
                                unsigned int cell=sixmd_desc_option(desc,i);
                                if((int)(cell>>6)==ch){
                                        state|=(cell&017U)<<18U;
                                        if(desc[0]&SCD_ONCE)state&=~DSH_COMPLETE_ALLOW;
                                        goto next_word;
                                }
                        }
                }
                if(!(desc[0]&SCD_ANYWHERE))state&=~DSH_COMPLETE_ALLOW;
                if((state&DSH_COMPLETE_COUNT)<SCD_OPERANDS(desc[0])&&
                    !(sixmd_desc_operand(desc,state&DSH_COMPLETE_COUNT)&SCD_REPEAT))++state;
next_word:
                ;
        }
        pos=active;t=semantic_scan(line,&pos,word);
        if(t!=CT_WORD&&t!=CT_END)return 0;
        if(state&DSH_COMPLETE_KIND)return complete_kind((state>>18U)&017U,word,match);
        if((state&DSH_COMPLETE_ALLOW)&&word->len&&(word->words[0]>>30)==PDP10_SIXCHAR('-'))
                return semantic_options(desc,word,match);
        if((state&DSH_COMPLETE_COUNT)>=SCD_OPERANDS(desc[0]))return 0;
        return complete_kind(sixmd_desc_operand(desc,state&DSH_COMPLETE_COUNT)&017U,word,match);

fallback:
        pos=active;
        if(semantic_scan(line,&pos,word)!=CT_WORD||!word->len)return 0;
        return complete_kind(SCD_PATH,word,match);
}
#endif
