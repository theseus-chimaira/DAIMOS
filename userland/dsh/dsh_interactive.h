#ifndef DSH_INTERACTIVE_H
#define DSH_INTERACTIVE_H

#include "dsh.h"

void dsh_put_prompt(struct dsh_state *st, unsigned int more);
int dsh_getline_tty(struct dsh_state *st);
int dsh_interactive_enter_tty(void);
void dsh_interactive_begin(struct dsh_state *st, int login, int interactive);

#endif
