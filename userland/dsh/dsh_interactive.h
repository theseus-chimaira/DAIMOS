#ifndef DSH_INTERACTIVE_H
#define DSH_INTERACTIVE_H

#include "dsh.h"

/* Shared packed input, owned by the resident command loop. */
extern struct dsh_line dsh_input_line;

void dsh_put_prompt(struct dsh_state *st, unsigned int more);
int dsh_getline_tty(struct dsh_state *st);
void dsh_interactive_begin(struct dsh_state *st, int login, int interactive);

#endif
