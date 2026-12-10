#include "dsh.h"
#include "text.h"
#include "dsh_heap.h"
#include "dsh_interactive.h"

#include "dsh_init.h"

union dsh_transient_v43 dsh_transient_v43;
static struct dsh_state dsh_main_state;

/* Both noninteractive stdin and SOURCE use the same transient input.
 * Preserve EOF and I/O error, with zero denoting a complete line. */
int
dsh_read_line(struct u_text_reader *reader)
{
        int n;

        /* NULL selects shared stdin: no unread records are borrowed. */
        n = reader ? u_text_getpacked(reader, dsh_input_line.words,
            DSH_LINE_MAX_WORDS) : u_text_getpacked_fd(0,
            dsh_input_line.words, DSH_LINE_MAX_WORDS);
        if (n < 0)
                return n;
        dsh_input_line.len = (unsigned int)n;
        return 0;
}

static int
dsh_run_loop(struct dsh_state *st,int interactive,struct dsh_script *script)
{
        int rc,status,read_rc;
        dsh_script_init(script);
        while(!st->exit_requested) {
                (void)dsh_trap_poll(st);
                if(st->exit_requested) break;
                if(interactive) dsh_put_prompt(st,0);
                rc=interactive?dsh_getline_tty(st):dsh_read_line(0);
                read_rc=rc;
                if(!rc) {
                        rc=dsh_script_pull_v217(st,script,&dsh_input_line,
                            0,interactive,&status,&read_rc);
                        if(!rc) {st->status=status;continue;}
                        if(!read_rc) {
                                dsh_diag_line_v235("DSH: SYNTAX");
                                st->status=DSH_ERROR;
                                dsh_script_init(script);
                                continue;
                        }
                        st->status=DSH_ERROR;
                }
                if(read_rc<0) {
                        if(!dsh_trap_collect()) break;
                        st->status=DSH_ERROR;
                        dsh_script_init(script);
                        if(interactive) (void)u_crlf(1);
                        (void)dsh_trap_poll(st);
                } else {
                        st->status=1U;
                        dsh_script_init(script);
                }
        }
        dsh_script_init(script);
        return st->exit_requested?(int)st->exit_status:(int)st->status;
}

int
main(int argc, kword_t **argv, kword_t **envp)
{
        struct dsh_script script_workspace = DSH_SCRIPT_INIT;
        struct dsh_start_plan plan;
        int rc;

        dsh_script_workspace_set(&script_workspace);
        rc = dsh_start_prepare(&dsh_main_state, &dsh_input_line,
            &plan, argc, argv, envp);
        if (rc != 0)
                return rc;
        /* Overlay boundary: only caller-owned data crosses this point.
         * Parsing/execution must never return into an evicted initializer. */
        if (plan.mode == DSH_START_IR62) {
                rc=dsh_ir_worker_v62(&dsh_main_state);
                return dsh_trap_finish(&dsh_main_state,rc);
        }
        if (plan.mode == DSH_START_PIPE140)
                return dsh_pipeline_worker_v140(&dsh_main_state,argc,argv);
        if (plan.mode == DSH_START_COMMAND || plan.mode == DSH_START_CAPTURE) {
                if (plan.mode == DSH_START_CAPTURE && u_text_sink_attach(1) != 0)
                        return DSH_ERROR;
                rc = dsh_execute_line(&dsh_main_state,
                    &dsh_input_line, &script_workspace);
                rc = dsh_trap_finish(&dsh_main_state, rc);
                if (plan.mode == DSH_START_CAPTURE && u_text_sink_detach() != 0)
                        return DSH_ERROR;
                return rc;
        }
        if (plan.mode == DSH_START_FILE) {
                rc = dsh_execute_file(&dsh_main_state, &dsh_main_state.identity);
                return dsh_trap_finish(&dsh_main_state, rc);
        }
        /* The system profile may change HOME. Resolve the user profile
         * afterwards, in the resident continuation, not in DSHINIT. */
        if (plan.interactive && dsh_interactive_enter_tty() != 0)
                return 1;
        if (plan.login || plan.interactive)
                dsh_interactive_begin(&dsh_main_state, plan.login,
                    plan.interactive);
        rc = dsh_run_loop(&dsh_main_state, plan.interactive, &script_workspace);
        rc = dsh_trap_finish(&dsh_main_state, rc);
        if (!plan.interactive) (void)dsys_close(0);
        if (plan.interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                    SYS_TTY_MODE_COOKED);
        return rc;
}
