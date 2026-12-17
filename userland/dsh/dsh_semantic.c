/* Advisory completion for a simple command at the end of the editor line.
 * No executor, expansion, heap, resident index or command-specific hooks.
 * Scan twice with one packed word: locate the final segment, then interpret
 * its completed arguments against one on-demand SIXMD descriptor. */
#include "dsh.h"
#if DSH_ENABLE_COMPLETION
#include "sixmd-bundle.h"
#include "text.h"

#define CT_END 0
#define CT_WORD 1
#define CT_SEP 2
#define CT_REDIR 3
#define CT_DUP 4
#define CT_HERE 5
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
semantic_scan(const struct dsh_line *line,unsigned int *pos,struct dsh_s6 *word,
    unsigned int *special)
{
        unsigned int p=*pos;
        int ch,q,next;
        *special=0U;dsh_s6_clear(word);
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
                        *special|=2U;
                }
                if(!q && (ch=='*'||ch=='?'||ch=='['))*special|=2U;
                if(!q && (ch=='\''||ch=='"')){q=ch;*special|=1U;continue;}
                if(q==ch){q=0;continue;}
                if(ch=='\\' && q!='\''){
                        next=dsh_line_get(line,p);
                        if(!next)return CT_BAD;
                        *special|=1U;
                        if(!q||next=='"'||next=='\\'||next=='$'){ch=next;++p;}
                }
                if(dsh_s6_append(word,ch)!=0)return CT_BAD;
        }
        *pos=p;return CT_WORD;
}

/* Use the basename only; no freshness/identity verification. */
static unsigned int
semantic_load(const struct dsh_s6 *name,unsigned long *desc)
{
        unsigned long key[SCB_NAME_WORDS];
        unsigned int i,start=0U,n;
        int fd;
        for(i=0U;i<name->len;++i)if(dsh_s6_get(name,i)=='/')start=i+1U;
        if(start==name->len||name->len-start>SCB_NAME_CHARS)return 0;
        for(i=0U;i<SCB_NAME_WORDS;++i)key[i]=0UL;
        for(i=start;i<name->len;++i)
                key[(i-start)/6U]|=(unsigned long)(dsh_s6_get(name,i)-040) <<
                    (30U-6U*((i-start)%6U));
        fd=dsh_fd_open(semantic_bundle_path,SYS_O_RDONLY);if(fd<0)return 0;
        n=sixmd_bundle_find(fd,key,desc);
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
        unsigned int i,n=SCD_OPTIONS(desc[0]);
        int found=0,rc,ch;
        for(i=0U;i<=n;++i){
                if(i==n){if(!(desc[0]&SCD_ENDOPT))break;ch='-';}
                else ch=(int)(sixmd_desc_option(desc,i)>>6)+040;
                dsh_s6_clear(&candidate);(void)dsh_s6_append(&candidate,'-');
                (void)dsh_s6_append(&candidate,ch);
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
        struct sys_procinfo p;
        struct sys_meminfo m;
        struct dsh_s6 candidate;
        unsigned int slots=SYS_PROC_SLOTS,i,used=SYS_PROC_SLOTS;
        unsigned long v,d;
        int found=0,rc;
        if(dsys_meminfo(&m)==0 && m.process_slots_total<=slots){
                slots=(unsigned int)m.process_slots_total;
                if(m.process_slots_used<=slots)used=(unsigned int)m.process_slots_used;
        }
        for(i=0U;i<slots&&used;++i){
                if(dsys_procinfo(i,&p)!=0)continue;
                --used;if(!p.pid)continue;
                dsh_s6_clear(&candidate);v=p.pid;d=1UL;
                while(v/d>=10UL)d*=10UL;
                while(d){(void)dsh_s6_append(&candidate,'0'+(int)(v/d));v%=d;d/=10UL;}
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
        unsigned int i;
        int fd,n,ch,found=0,rc;
        fd=dsh_fd_open(passwd_path,SYS_O_RDONLY);if(fd<0)return 0;
        while((n=u_text_getpacked_fd(fd,record,43U))>=0){
                dsh_s6_clear(&candidate);
                for(i=0U;i<(unsigned int)n;++i){
                        ch=(int)((record[i/6U]>>(30U-6U*(i%6U)))&077UL)+040;
                        if(ch==':')break;
                        if(ch==' '||ch=='#'||dsh_s6_append(&candidate,ch)!=0)break;
                }
                if(i==(unsigned int)n||ch!=':'||!candidate.len)continue;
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

/*
 * Scan the final command segment, track redirections, options and operands,
 * and select descriptor-driven completion.
 */
int
dsh_complete_line(const struct dsh_line *line,struct dsh_s6 *word,
    struct dsh_s6 *match)
{
        unsigned long desc[SCD_MAX_WORDS];
        unsigned int pos=0U,segment=0U,active=0U,before,special,kind=0U,
            count=0U,op=0U,n=0U,i,a,cell,allow=0U;
        int t,have=0,redir=0,here=0;
        if(!line||!word||line->len>DSH_LINE_MAX_CHARS)return 0;
        /* Locate the final segment without opening descriptors of earlier
         * commands. Explicitly decline incomplete here-doc delimiters. */
        for(;;){
                before=pos;t=semantic_scan(line,&pos,word,&special);
                if(t==CT_BAD)return 0;
                if(t==CT_END){active=pos;break;}
                if(t==CT_WORD&&pos==line->len){
                        if(special&2U)return 0;
                        active=before;break;
                }
                if(t==CT_SEP){segment=pos;have=redir=here=0;}
                else if(t==CT_REDIR||t==CT_HERE){redir=1;here=t==CT_HERE;}
                else if(t==CT_WORD){if(redir){redir=here=0;}else have=1;}
        }
        if(here)return 0;
        if(redir)return complete_kind(SCD_PATH,word,match);
        if(!have)return complete_kind(SCD_COMMAND,word,match);
        /* Parse only completed words, preserving the active prefix for the
         * final scan. Unrecognized or missing metadata is path fallback. */
        pos=segment;have=redir=0;
        while(pos<active){
                t=semantic_scan(line,&pos,word,&special);
                if(t<0)return 0;
                if(t==CT_REDIR||t==CT_HERE){redir=1;continue;}
                if(t!=CT_WORD)continue;
                if(redir){redir=0;continue;}
                if(!have){n=(special&2U)?0U:semantic_load(word,desc);have=1;allow=n!=0U && (SCD_OPTIONS(desc[0]) || (desc[0]&SCD_ENDOPT));continue;}
                if(special&2U)n=0U;
                if(!n)continue;
                if(kind){kind=0U;continue;}
                if(allow&&word->len==2U&&dsh_s6_get(word,0U)=='-'){
                        int ch=dsh_s6_get(word,1U);
                        if(ch=='-'&&(desc[0]&SCD_ENDOPT)){allow=0U;continue;}
                        for(i=0U;i<SCD_OPTIONS(desc[0]);++i){
                                cell=sixmd_desc_option(desc,i);
                                if((int)(cell>>6)+040==ch){kind=cell&017U;break;}
                        }
                        if(i<SCD_OPTIONS(desc[0])){
                                if(desc[0]&SCD_ONCE)allow=0U;
                                continue;
                        }
                }
                if(!(desc[0]&SCD_ANYWHERE))allow=0U;
                a=SCD_OPERANDS(desc[0]);
                if(count<a&&!(sixmd_desc_operand(desc,count)&SCD_REPEAT))++count;
                else if(count>=a)op=1U;
        }
        pos=active;t=semantic_scan(line,&pos,word,&special);
        if(t!=CT_WORD&&t!=CT_END)return 0;
        if(!n)return word->len?complete_kind(SCD_PATH,word,match):0;
        if(kind)return complete_kind(kind,word,match);
        if(allow&&word->len&&dsh_s6_get(word,0U)=='-')return semantic_options(desc,word,match);
        if(op||count>=SCD_OPERANDS(desc[0]))return 0;
        return complete_kind(sixmd_desc_operand(desc,count)&017U,word,match);
}
#endif
