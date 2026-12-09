/* Advisory completion for a simple command at the end of the editor line.
 * No executor, expansion, heap, resident index or command-specific hooks.
 * Scan twice with one packed word: locate the final segment, then interpret
 * its completed arguments against one on-demand SIXMD descriptor. */
#include "dsh.h"
#if DSH_ENABLE_COMPLETION
#include "../libhelp/sixmd-bundle-v192.h"
#include "text.h"

#define CT_END_V193 0
#define CT_WORD_V193 1
#define CT_SEP_V193 2
#define CT_REDIR_V193 3
#define CT_DUP_V193 4
#define CT_HERE_V193 5
#define CT_BAD_V193 (-1)

/* Native counted paths, shared packed-only libc needs no character packer. */
static kword_t bundle_path_v193[] = { 28U, 0176371636445UL, 0551755415665UL, 0415417435755UL, 0605445644516UL, 0662131230000UL };
static kword_t passwd_path_v193[] = { 14U, 0174357564651UL, 0471760416363UL, 0674400000000UL };


/* The line contains native SIXBIT, so space is the only stored whitespace.
 * Decode literal quotes/escapes. An open quote at EOL is a valid prefix;
 * append only safe literal suffix characters, leaving quotes as entered.
 * Expansion in completed arguments makes semantic placement uncertain. */
static int
scan_v193(const struct dsh_line *line,unsigned int *pos,struct dsh_s6 *word,
    unsigned int *special)
{
        unsigned int p=*pos;
        int ch,q,next;
        *special=0U;dsh_s6_clear(word);
        while(dsh_line_get(line,p)==' ')++p;
        ch=dsh_line_get(line,p);
        if(!ch){*pos=p;return CT_END_V193;}
        if(ch=='#')return CT_BAD_V193;
        if(ch=='$' && dsh_line_get(line,p+1U)=='(')return CT_BAD_V193;
        if(ch==';'||ch=='!'||ch=='&'||ch=='('||ch==')'){
                *pos=p+1U;return CT_SEP_V193;
        }
        if((ch=='1'||ch=='2') && dsh_line_get(line,p+1U)=='>'){
                if(dsh_line_get(line,p+2U)=='&' &&
                    dsh_line_get(line,p+3U)==(ch=='1'?'2':'1')){
                        *pos=p+4U;return CT_DUP_V193;
                }
                if(ch=='2'){++p;ch='>';}
        }
        if(ch=='<'||ch=='>'){
                next=dsh_line_get(line,p+1U);*pos=p+1U;
                if(next==ch){++*pos;if(ch=='<')return CT_HERE_V193;}
                return CT_REDIR_V193;
        }
        q=0;
        while((ch=dsh_line_get(line,p))!=0){
                if(!q && (ch==' '||ch==';'||ch=='!'||ch=='&'||ch=='('||
                    ch==')'||ch=='<'||ch=='>'))break;
                ++p;
                if(ch=='$' && q!='\''){
                        if(dsh_line_get(line,p)=='(')return CT_BAD_V193;
                        *special|=2U;
                }
                if(!q && (ch=='*'||ch=='?'||ch=='['))*special|=2U;
                if(!q && (ch=='\''||ch=='"')){q=ch;*special|=1U;continue;}
                if(q==ch){q=0;continue;}
                if(ch=='\\' && q!='\''){
                        next=dsh_line_get(line,p);
                        if(!next)return CT_BAD_V193;
                        *special|=1U;
                        if(!q||next=='"'||next=='\\'||next=='$'){ch=next;++p;}
                }
                if(dsh_s6_append(word,ch)!=0)return CT_BAD_V193;
        }
        *pos=p;return CT_WORD_V193;
}

/* Use the basename only; no freshness/identity verification. */
static unsigned int
load_v193(const struct dsh_s6 *name,unsigned long *desc)
{
        unsigned long key[SCB_NAME_WORDS_V192];
        unsigned int i,start=0U,n;
        int fd;
        for(i=0U;i<name->len;++i)if(dsh_s6_get(name,i)=='/')start=i+1U;
        if(start==name->len||name->len-start>SCB_NAME_CHARS_V192)return 0;
        for(i=0U;i<SCB_NAME_WORDS_V192;++i)key[i]=0UL;
        for(i=start;i<name->len;++i)
                key[(i-start)/6U]|=(unsigned long)(dsh_s6_get(name,i)-040) <<
                    (30U-6U*((i-start)%6U));
        fd=dsh_fd_open(bundle_path_v193,SYS_O_RDONLY);if(fd<0)return 0;
        n=sixmd_bundle_find_v192(fd,key,desc);
        return dsh_fd_close(fd)==0?n:0U;
}

static int
options_v193(const unsigned long *desc,const struct dsh_s6 *word,
    struct dsh_s6 *match)
{
        struct dsh_s6 candidate;
        unsigned int i,n=SCD_OPTIONS_V189(desc[0]);
        int found=0,rc,ch;
        for(i=0U;i<=n;++i){
                if(i==n){if(!(desc[0]&SCD_ENDOPT_V189))break;ch='-';}
                else ch=(int)(sixmd_desc_option_v189(desc,i)>>6)+040;
                dsh_s6_clear(&candidate);(void)dsh_s6_append(&candidate,'-');
                (void)dsh_s6_append(&candidate,ch);
                rc=dsh_candidate_v193(word,&candidate,match,0U,found,0);
                if(rc<0)return 0;
                found|=rc;
        }
        return found;
}

static int
processes_v193(const struct dsh_s6 *word,struct dsh_s6 *match)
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
                rc=dsh_candidate_v193(word,&candidate,match,0U,found,0);
                if(rc<0)return 0;
                found|=rc;
        }
        return found;
}

/* Respect normal file permissions. No password service or privilege change.
 * Only the first field is exposed, and the record scratch is automatic. */
static int
users_v193(const struct dsh_s6 *word,struct dsh_s6 *match)
{
        kword_t record[43];
        struct dsh_s6 candidate;
        unsigned int i;
        int fd,n,ch,found=0,rc;
        fd=dsh_fd_open(passwd_path_v193,SYS_O_RDONLY);if(fd<0)return 0;
        while((n=u_text_getpacked_fd(fd,record,43U))>=0){
                dsh_s6_clear(&candidate);
                for(i=0U;i<(unsigned int)n;++i){
                        ch=(int)((record[i/6U]>>(30U-6U*(i%6U)))&077UL)+040;
                        if(ch==':')break;
                        if(ch==' '||ch=='#'||dsh_s6_append(&candidate,ch)!=0)break;
                }
                if(i==(unsigned int)n||ch!=':'||!candidate.len)continue;
                rc=dsh_candidate_v193(word,&candidate,match,0U,found,0);
                if(rc<0){found=0;break;}found|=rc;
        }
        return dsh_fd_close(fd)==0&&n==U_TEXT_EOF&&found;
}

static int
complete_kind_v193(unsigned int kind,const struct dsh_s6 *word,struct dsh_s6 *match)
{
        if(kind==SCD_COMMAND_V189){
                unsigned int i;
                for(i=0U;i<word->len;++i)if(dsh_s6_get(word,i)=='/')
                        return dsh_complete_path_v193(SCD_FILE_V189,word,match);
                return dsh_complete_command_v193(word,match);
        }
        if(kind==SCD_FILE_V189||kind==SCD_DIR_V189||kind==SCD_PATH_V189||kind==SCD_DEVICE_V189)
                return dsh_complete_path_v193(kind,word,match);
        if(kind==SCD_PROCESS_V189)return processes_v193(word,match);
        if(kind==SCD_USER_V189)return users_v193(word,match);
        return 0;
}

int
dsh_complete_line_v193(const struct dsh_line *line,struct dsh_s6 *word,
    struct dsh_s6 *match)
{
        unsigned long desc[SCD_MAX_WORDS_V189];
        unsigned int pos=0U,segment=0U,active=0U,before,special,kind=0U,
            count=0U,op=0U,n=0U,i,a,cell,allow=0U;
        int t,have=0,redir=0,here=0;
        if(!line||!word||line->len>DSH_LINE_MAX_CHARS)return 0;
        /* Locate the final segment without opening descriptors of earlier
         * commands. Explicitly decline incomplete here-doc delimiters. */
        for(;;){
                before=pos;t=scan_v193(line,&pos,word,&special);
                if(t==CT_BAD_V193)return 0;
                if(t==CT_END_V193){active=pos;break;}
                if(t==CT_WORD_V193&&pos==line->len){
                        if(special&2U)return 0;
                        active=before;break;
                }
                if(t==CT_SEP_V193){segment=pos;have=redir=here=0;}
                else if(t==CT_REDIR_V193||t==CT_HERE_V193){redir=1;here=t==CT_HERE_V193;}
                else if(t==CT_WORD_V193){if(redir){redir=here=0;}else have=1;}
        }
        if(here)return 0;
        if(redir)return complete_kind_v193(SCD_PATH_V189,word,match);
        if(!have)return complete_kind_v193(SCD_COMMAND_V189,word,match);
        /* Parse only completed words, preserving the active prefix for the
         * final scan. Unrecognized or missing metadata is path fallback. */
        pos=segment;have=redir=0;
        while(pos<active){
                t=scan_v193(line,&pos,word,&special);
                if(t<0)return 0;
                if(t==CT_REDIR_V193||t==CT_HERE_V193){redir=1;continue;}
                if(t!=CT_WORD_V193)continue;
                if(redir){redir=0;continue;}
                if(!have){n=(special&2U)?0U:load_v193(word,desc);have=1;allow=n!=0U && (SCD_OPTIONS_V189(desc[0]) || (desc[0]&SCD_ENDOPT_V189));continue;}
                if(special&2U)n=0U;
                if(!n)continue;
                if(kind){kind=0U;continue;}
                if(allow&&word->len==2U&&dsh_s6_get(word,0U)=='-'){
                        int ch=dsh_s6_get(word,1U);
                        if(ch=='-'&&(desc[0]&SCD_ENDOPT_V189)){allow=0U;continue;}
                        for(i=0U;i<SCD_OPTIONS_V189(desc[0]);++i){
                                cell=sixmd_desc_option_v189(desc,i);
                                if((int)(cell>>6)+040==ch){kind=cell&017U;break;}
                        }
                        if(i<SCD_OPTIONS_V189(desc[0])){
                                if(desc[0]&SCD_ONCE_V193)allow=0U;
                                continue;
                        }
                }
                if(!(desc[0]&SCD_ANYWHERE_V193))allow=0U;
                a=SCD_OPERANDS_V189(desc[0]);
                if(count<a&&!(sixmd_desc_operand_v189(desc,count)&SCD_REPEAT_V189))++count;
                else if(count>=a)op=1U;
        }
        pos=active;t=scan_v193(line,&pos,word,&special);
        if(t!=CT_WORD_V193&&t!=CT_END_V193)return 0;
        if(!n)return word->len?complete_kind_v193(SCD_PATH_V189,word,match):0;
        if(kind)return complete_kind_v193(kind,word,match);
        if(allow&&word->len&&dsh_s6_get(word,0U)=='-')return options_v193(desc,word,match);
        if(op||count>=SCD_OPERANDS_V189(desc[0]))return 0;
        return complete_kind_v193(sixmd_desc_operand_v189(desc,count)&017U,word,match);
}
#endif
