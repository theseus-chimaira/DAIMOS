#ifndef DAIMOS_DSH_REGEX_H
#define DAIMOS_DSH_REGEX_H
#include "../libregsix/regsix.h"

/* A search owns its program and workspace only until close. The shell
 * never reserves a resident regex arena. */
struct dsh_regex {
        struct regsix program;
        kword_t *work;
        unsigned int words, groups;
};

int dsh_regex_open(struct dsh_regex *,const kword_t *,unsigned int,int,int);
int dsh_regex_exec(const struct dsh_regex *,const kword_t *,unsigned int,
    struct regsix_match *);
void dsh_regex_close(struct dsh_regex *);
int dsh_regex_command(unsigned int argc,kword_t **argv);
#endif
