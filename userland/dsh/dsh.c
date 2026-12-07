#include "dsh.h"
#include "text.h"
#include "dsh_heap.h"
#include "dsh_interactive.h"

#include "dsh_init.h"

struct dsh_line dsh_input_line;
static struct dsh_state dsh_main_state;

static int
dsh_getline_text(struct u_text_reader *reader)
{
        kword_t record[DSH_LINE_MAX_WORDS + 1U];
        unsigned int len;
        unsigned int words;
        unsigned int i;
        int rc;

        rc = u_text_gets6(reader, record, DSH_LINE_MAX_WORDS + 1U);
        if (rc < 0)
                return -1;
        len = (unsigned int)record[0];
        if (len > DSH_LINE_MAX_CHARS)
                return -1;
        dsh_line_clear(&dsh_input_line);
        dsh_input_line.len = len;
        words = (len + DSH_S6_CHARS_PER_WORD - 1U) /
            DSH_S6_CHARS_PER_WORD;
        for (i = 0U; i < words; ++i)
                dsh_input_line.words[i] = record[i + 1U];
        return 0;
}

static int
dsh_run_loop(struct dsh_state *st, int interactive, struct dsh_script *script)
{
        struct u_text_reader reader;
        unsigned int need_more;
        int rc;
        int status;

        reader.fd = -1;
        if (!interactive && u_text_open_fd(&reader, 0) != 0)
                return DSH_ERROR;
        dsh_script_init(script);
        need_more = 0U;
        while (!st->exit_requested) {
                if (interactive)
                        dsh_put_prompt(st, need_more);
                rc = interactive ? dsh_getline_tty(st) :
                    dsh_getline_text(&reader);
                if (rc < 0)
                        break;
                if (rc > 0) {
                        st->status = 1U;
                        dsh_script_init(script);
                        need_more = 0U;
                        continue;
                }
                rc = dsh_script_feed(st, script, &dsh_input_line,
                    &status, &need_more);
                if (rc != DSH_OK) {
                        (void)u_puts(2, "DSH: SYNTAX");
                        (void)u_crlf(2);
                        st->status = DSH_ERROR;
                        dsh_script_init(script);
                        need_more = 0U;
                        continue;
                }
                st->status = (unsigned int)status;
        }
        if (!st->exit_requested && script->ntokens != 0U) {
                rc = dsh_script_finish(st, script, &status);
                st->status = rc == DSH_OK ? (unsigned int)status :
                    DSH_ERROR;
        }
        dsh_script_init(script);
        if (!interactive)
                u_text_close(&reader);
        return st->exit_requested ? (int)st->exit_status : (int)st->status;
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
        if (plan.mode == DSH_START_COMMAND || plan.mode == DSH_START_CAPTURE) {
                if (plan.mode == DSH_START_CAPTURE && u_text_sink_attach(1) != 0)
                        return DSH_ERROR;
                rc = dsh_execute_line(&dsh_main_state,
                    &dsh_input_line, &script_workspace);
                if (plan.mode == DSH_START_CAPTURE && u_text_sink_detach() != 0)
                        return DSH_ERROR;
                return dsh_main_state.exit_requested ?
                    (int)dsh_main_state.exit_status : rc;
        }
        if (plan.mode == DSH_START_FILE) {
                rc = dsh_execute_file(&dsh_main_state, &plan.path);
                return dsh_main_state.exit_requested ?
                    (int)dsh_main_state.exit_status : rc;
        }
        /* The system profile may change HOME. Resolve the user profile
         * afterwards, in the resident continuation, not in DSHINIT. */
        if (plan.login || plan.interactive)
                dsh_interactive_begin(&dsh_main_state, plan.login,
                    plan.interactive);
        rc = dsh_run_loop(&dsh_main_state, plan.interactive, &script_workspace);
        if (plan.interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                    SYS_TTY_MODE_COOKED);
        return rc;
}
