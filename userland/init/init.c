/** @file init.c
 * @brief PID-1 boot policy, configured terminal launch and child supervision.
 */
#ifdef minimal
#include "u.h"
#else
#include "config_s6.h"
#endif

/* Compile-time SIXBIT; all arguments are native ASCII character constants. */
#define S6W(a,b,c,d,e,f) \
        (((kword_t)((a)-040)<<30) | ((kword_t)((b)-040)<<24) | \
        ((kword_t)((c)-040)<<18) | ((kword_t)((d)-040)<<12) | \
        ((kword_t)((e)-040)<<6) | (kword_t)((f)-040))

#ifndef minimal
#include "logevent.h"
#define INIT_LOG(sev, code, value) \
        ((void)ulog_event((sev), ULOG_SRC_INIT, (code), (kword_t)(value)))
#define INIT_ERROR(msg) init_message(2, (msg))
#else
#define INIT_LOG(sev, code, value) ((void)0)
/* No Logstore dependency or diagnostic strings in the small profile. */
#define INIT_ERROR(msg) ((void)dsys_writechar(2, '!'))
#endif

#define INIT_MAX_ENTRIES 8U
#define INIT_LINE_MAX 127U
#define INIT_RESPWN 1U
#define INIT_ONCE 2U
/* One shared retry interval, not a resident timer per service. */
#define INIT_RETRY_TICKS 300U

#ifdef minimal
/* Static configuration and mutable PID/retirement state are disjoint.
 * 0 means pending, positive means running, -1 means retired/absent. */
struct init_static_entry {
        unsigned int tty;
        unsigned int action;
        unsigned int output_sink;
        const kword_t *path;
};
#include "inittab-generated.h"
static int init_pids[INIT_STATIC_COUNT];
#define init_count INIT_STATIC_COUNT
#define ENTRY_PID(i) init_pids[(i)]
#define ENTRY_PENDING(i) (ENTRY_PID(i) == 0)
#define ENTRY_TTY(i) init_config[(i)].tty
#define ENTRY_SINK(i) init_config[(i)].output_sink
#define ENTRY_PATH(i) init_config[(i)].path
#define ENTRY_FINISH(i) (ENTRY_PID(i) = \
    init_config[(i)].action == INIT_ONCE ? -1 : 0)
#else
struct init_entry {
        /* 21 bits in one native word: TTY 0..20, sink 0..077,
         * action 0..2, process slot 0..255. */
        unsigned int tty : 5;
        unsigned int output_sink : 6;
        unsigned int action : 2;
        unsigned int pid : 8;
        kword_t path[U_PATH_WORDS];
};

static struct init_entry init_entries[INIT_MAX_ENTRIES];
static unsigned int init_count;
#define ENTRY_PID(i) init_entries[(i)].pid
#define ENTRY_PENDING(i) (init_entries[(i)].action != 0U && ENTRY_PID(i) == 0U)
#define ENTRY_TTY(i) init_entries[(i)].tty
#define ENTRY_SINK(i) init_entries[(i)].output_sink
#define ENTRY_PATH(i) init_entries[(i)].path
#define ENTRY_FINISH(i) do { \
        ENTRY_PID(i) = 0U; \
        if (init_entries[(i)].action == INIT_ONCE) \
                init_entries[(i)].action = 0U; \
} while (0)
static const kword_t inittab_path[] = { 15U,
        S6W('/', 'C', 'O', 'N', 'F', 'I'),
        S6W('G', '/', 'I', 'N', 'I', 'T'),
        S6W('T', 'A', 'B', ' ', ' ', ' ') }; /* /CONFIG/INITTAB */
#endif
static const kword_t cty_path[] = { 9U,
        S6W('/', 'D', 'E', 'V', '/', 'C'),
        S6W('T', 'Y', '0', ' ', ' ', ' ') }; /* /DEV/CTY0 */
static const kword_t dcs_path[] = { 9U,
        S6W('/', 'D', 'E', 'V', '/', 'D'),
        S6W('C', 'S', '0', ' ', ' ', ' ') }; /* /DEV/DCS0 */
static const kword_t ge_path[] = { 8U,
        S6W('/', 'D', 'E', 'V', '/', 'G'),
        S6W('E', '0', ' ', ' ', ' ', ' ') }; /* /DEV/GE0 */
static const kword_t mountall_path[] = { 21U,
        S6W('/', 'S', 'Y', 'S', 'T', 'E'),
        S6W('M', '/', 'E', 'X', 'E', 'C'),
        S6W('/', 'M', 'O', 'U', 'N', 'T'),
        S6W('A', 'L', 'L', ' ', ' ', ' ') }; /* /SYSTEM/EXEC/MOUNTALL */

#define INIT_LINE_WORDS ((INIT_LINE_MAX + 5U) / 6U)

static const kword_t msg_banner[] = { 7U,
        S6W('I', 'N', 'I', 'T', ' ', 'V'),
        S6W('1', ' ', ' ', ' ', ' ', ' ') }; /* INIT V1 */
static void
init_message(int fd, const kword_t *msg)
{
        (void)u_put_s6(fd, msg);
        (void)u_crlf(fd);
}

#ifndef minimal
static const kword_t msg_many[] = { 22U,
        S6W('I', 'N', 'I', 'T', ':', ' '),
        S6W('T', 'O', 'O', ' ', 'M', 'A'),
        S6W('N', 'Y', ' ', 'E', 'N', 'T'),
        S6W('R', 'I', 'E', 'S', ' ', ' ') }; /* INIT: TOO MANY ENTRIES */
static const kword_t msg_tab[] = { 17U,
        S6W('I', 'N', 'I', 'T', ':', ' '),
        S6W('B', 'A', 'D', ' ', 'I', 'N'),
        S6W('I', 'T', 'T', 'A', 'B', ' ') }; /* INIT: BAD INITTAB */
static const kword_t msg_run[] = { 16U,
        S6W('I', 'N', 'I', 'T', ':', ' '),
        S6W('R', 'U', 'N', ' ', 'F', 'A'),
        S6W('I', 'L', 'E', 'D', ' ', ' ') }; /* INIT: RUN FAILED */
static const kword_t msg_pid[] = { 15U,
        S6W('I', 'N', 'I', 'T', ':', ' '),
        S6W('N', 'O', 'T', ' ', 'P', 'I'),
        S6W('D', ' ', '1', ' ', ' ', ' ') }; /* INIT: NOT PID 1 */
static const kword_t msg_policy[] = { 23U,
        S6W('I', 'N', 'I', 'T', ':', ' '),
        S6W('B', 'A', 'D', ' ', 'S', 'Y'),
        S6W('S', 'T', 'E', 'M', ' ', 'P'),
        S6W('O', 'L', 'I', 'C', 'Y', ' ') }; /* INIT: BAD SYSTEM POLICY */
static const kword_t msg_mount[] = { 21U,
        S6W('I', 'N', 'I', 'T', ':', ' '),
        S6W('M', 'O', 'U', 'N', 'T', 'A'),
        S6W('L', 'L', ' ', 'F', 'A', 'I'),
        S6W('L', 'E', 'D', ' ', ' ', ' ') }; /* INIT: MOUNTALL FAILED */
static const kword_t msg_missing[] = { 16U,
        S6W('I', 'N', 'I', 'T', ':', ' '),
        S6W('N', 'O', ' ', 'I', 'N', 'I'),
        S6W('T', 'T', 'A', 'B', ' ', ' ') }; /* INIT: NO INITTAB */
#endif
#ifndef minimal
static const kword_t system_path[] = { 14U,
        S6W('/', 'C', 'O', 'N', 'F', 'I'),
        S6W('G', '/', 'S', 'Y', 'S', 'T'),
        S6W('E', 'M', ' ', ' ', ' ', ' ') }; /* /CONFIG/SYSTEM */

static int
load_system_policy(void)
{
        kword_t line[INIT_LINE_WORDS];
        struct u_s6_field field[2];
        unsigned int active, seen, bit;
        kword_t key, value;
        int fd, n;

        active = SYS_STORAGECTL_SWAP | SYS_STORAGECTL_LOGSTORE;
        seen = 0U;
        fd = u_config_open_s6(system_path);
        if (fd < 0)
                goto activate;
        for (;;) {
                n = u_text_getpacked_fd(fd, line, INIT_LINE_WORDS);
                if (n == U_TEXT_EOF)
                        break;
                if (n < 0 || (unsigned int)n > INIT_LINE_MAX)
                        goto bad;
                n = u_config_fields_s6(line, n, '=' - 040,
                    field, 2U);
                if (n == 0)
                        continue;
                if (n != 2)
                        goto bad;
                key = u_config_word_s6(line, &field[0]);
                value = u_config_word_s6(line, &field[1]);
                if (key == S6W('S', 'W', 'A', 'P', ' ', ' '))
                        bit = SYS_STORAGECTL_SWAP;
                else if (key == S6W('L', 'O', 'G', ' ', ' ', ' '))
                        bit = SYS_STORAGECTL_LOGSTORE;
                else
                        goto bad;
                if (seen & bit)
                        goto bad;
                seen |= bit;
                if (value == S6W('O', 'F', 'F', ' ', ' ', ' '))
                        active &= ~bit;
                else if (value != S6W('A', 'U', 'T', 'O', ' ', ' '))
                        goto bad;
        }
        (void)dsys_close(fd);
activate:
        (void)dsys_storagectl(active);
        return 0;
bad:
        (void)dsys_close(fd);
        return -1;
}
#endif

/** @brief Check the hardware-family input device for a valid logical TTY and require a character node. */
static int
init_tty_input_present(unsigned int tty)
{
        const kword_t *path;
        struct vfs_stat st;

        if (tty == 0U)
                path = cty_path;
        else if (tty <= 16U)
                path = dcs_path;
        else if (tty <= SYS_TTY_ID_MAX)
                path = ge_path;
        else
                return 0;
        return dsys_stat((kword_t *)path, &st) == 0 && st.type == VFS_TYPE_CHAR;
}

#ifndef minimal
/** @brief Parse a counted SIXBIT INITTAB entry with action, TTY, executable path and optional output sink. */
static int
parse_entry(const kword_t *line, unsigned int len, struct init_entry *e)
{
        struct u_s6_field field[4];
        int n, tty;
        kword_t token;

        n = u_config_fields_s6(line, len, ':' - 040, field, 4U);
        if (n == 0)
                return 1;
        if (n != 3 && n != 4)
                return -1;
        tty = u_s6_uint(line, field[0].first + field[0].len,
            field[0].first, 10U, SYS_TTY_ID_MAX);
        if (tty < 0 || field[2].len == 0U ||
            field[2].len > SYS_RUN_PATH_MAX_CHARS)
                return -1;
        e->tty = (unsigned int)tty;
        e->path[0] = field[2].len;
        u_s6_slice(e->path + 1U, line, field[2].first, field[2].len);
        e->output_sink = SYS_TTY_SINK_NATIVE;
        if (n == 4) {
                token = u_config_word_s6(line, &field[3]);
                if (token == S6W('D', 'P', 'Y', ' ', ' ', ' '))
                        e->output_sink = SYS_TTY_SINK_DPY;
                else if (token != S6W('N', 'A', 'T', 'I', 'V', 'E'))
                        return -1;
        }
        token = u_config_word_s6(line, &field[1]);
        if (token == S6W('R', 'E', 'S', 'P', 'W', 'N'))
                e->action = INIT_RESPWN;
        else if (token == S6W('O', 'N', 'C', 'E', ' ', ' '))
                e->action = INIT_ONCE;
        else
                return -1;
        e->pid = 0U;
        return 0;
}

/** @brief Read packed INITTAB records, retaining valid entries with present terminal inputs. */
static int
load_inittab(void)
{
        kword_t line[INIT_LINE_WORDS];
        int fd, n, rc;

        init_count = 0U;
        fd = u_config_open_s6(inittab_path);
        if (fd < 0)
                return -1;
        for (;;) {
                n = u_text_getpacked_fd(fd, line, INIT_LINE_WORDS);
                if (n == U_TEXT_EOF)
                        break;
                if (n < 0 || (unsigned int)n > INIT_LINE_MAX) {
                        (void)dsys_close(fd);
                        return -1;
                }
                if (init_count >= INIT_MAX_ENTRIES) {
                        INIT_ERROR(msg_many);
                        continue;
                }
                rc = parse_entry(line, n, &init_entries[init_count]);
                if (rc < 0)
                        INIT_ERROR(msg_tab);
                else if (rc == 0 &&
                    init_tty_input_present(init_entries[init_count].tty))
                        ++init_count;
        }
        (void)dsys_close(fd);
        return init_count == 0U ? -1 : 0;
}

#else
/** @brief Check the static minimal INIT entries against published terminal input devices. */
/* MINIT owns hardware discovery. Preserve the existing provider check. */
static int
load_inittab(void)
{
        unsigned int i, active = 0U;

        for (i = 0U; i < init_count; ++i) {
                if (init_tty_input_present(ENTRY_TTY(i)))
                        ++active;
                else
                        ENTRY_PID(i) = -1;
        }
        return active == 0U ? -1 : 0;
}
#endif

/** @brief Construct a packed RUN request for a configured executable and TTY, inheriting standard descriptors. */
static int
spawn_entry(const kword_t *path, unsigned int tty, unsigned int sink)
{
        kword_t block[SYS_RUN_FIXED_WORDS + 2U * U_PATH_WORDS + 5U];
        struct sys_run *run;
        unsigned int path_words, arg0_off, arg1_off, map_off, i;

        if (sink != SYS_TTY_SINK_NATIVE &&
            dsys_ttyctl(SYS_TTYCTL_SETOUT, tty, sink) < 0)
                return -1;

        path_words = 1U + ((unsigned int)path[0] + 5U) / 6U;
        if (path_words > U_PATH_WORDS)
                return -1;
        arg0_off = SYS_RUN_FIXED_WORDS + path_words;
        arg1_off = arg0_off + path_words;
        map_off = arg1_off + 2U; /* TTY 0..20: exactly one payload word. */
        run = (struct sys_run *)block;
        run->version_words = SYS_RUN_HEADER(SYS_RUN_VERSION, map_off + 3U);
        run->flags = SYS_RUN_PGRP_INHERIT;
        run->pgrp = 0UL;
        run->fdmap_count = 3UL;
        run->argc = 2UL;
        run->envc = 0UL;
        for (i = 0U; i < path_words; ++i) {
                block[SYS_RUN_FIXED_WORDS + i] = path[i];
                block[arg0_off + i] = path[i];
        }
        /* The shared converter writes three words; the unused third word
         * is immediately replaced by the first descriptor mapping. */
        u_uint_s6(block + arg1_off, tty);
        block[map_off] = SYS_RUN_FD_MAP(0U, 0U);
        block[map_off + 1U] = SYS_RUN_FD_MAP(1U, 1U);
        block[map_off + 2U] = SYS_RUN_FD_MAP(2U, 2U);
        return dsys_run(run);
}

/** @brief Launch MOUNTALL on the native terminal and return its terminal WAIT status. */
static int
run_mountall(void)
{
        kword_t status;
        int pid;

        pid = spawn_entry(mountall_path, 0U, SYS_TTY_SINK_NATIVE);
        if (pid < 0 || dsys_wait((unsigned int)pid, &status, 0U) != pid ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED)
                return -1;
        return (int)SYS_WAIT_STATUS_VALUE(status);
}

/* A failed RUN remains pending; an ONCE entry is retired only after
 * a successful launch and terminal WAIT report. */
static void
init_start_pending(void)
{
        unsigned int i;
        int pid;

        for (i = 0U; i < init_count; ++i) {
                if (!ENTRY_PENDING(i))
                        continue;
                pid = spawn_entry(ENTRY_PATH(i), ENTRY_TTY(i), ENTRY_SINK(i));
                if (pid > 0)
                        ENTRY_PID(i) = pid;
                else {
                        INIT_LOG(ULOG_SEV_ERROR, ULOG_INIT_RUN_FAIL, i);
                        INIT_ERROR(msg_run);
                }
        }
}

/** @brief Collect child exits and retry pending launches with bounded sleeps instead of busy waiting. */
static void
init_supervise(void)
{
        kword_t status;
        unsigned int i;
        unsigned int pending;
        int pid;

        for (;;) {
                pending = 0U;
                for (i = 0U; i < init_count; ++i) {
                        if (ENTRY_PENDING(i)) {
                                pending = SYS_WAIT_NOHANG;
                                break;
                        }
                }
                pid = dsys_wait(0U, &status, pending);
                if (pid <= 0) {
                        /* WAIT returns -1 when there are no children.
                         * Pending RUNs must also make progress while another
                         * child stays alive. Never spin in either case. */
                        (void)dsys_sleep(INIT_RETRY_TICKS);
                        if (pending != 0U)
                                init_start_pending();
                        continue;
                }
                if (SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED)
                        continue;
                for (i = 0U; i < init_count; ++i) {
                        if ((int)ENTRY_PID(i) != pid)
                                continue;
                        ENTRY_FINISH(i);
                        break;
                }
        }
}

/** @brief Require PID 1; apply boot policy, mount configured filesystems, start terminal jobs and supervise them. */
int
main(void)
{
        if (dsys_getpid() != 1) {
                INIT_ERROR(msg_pid);
                return 1;
        }
        /* Retain the established boot marker for existing boot diagnostics. */
        init_message(1, msg_banner);
#ifndef minimal
        if (load_system_policy() != 0)
                INIT_ERROR(msg_policy);
#endif
        if (run_mountall() != 0)
                INIT_ERROR(msg_mount);
        if (load_inittab() != 0) {
                INIT_ERROR(msg_missing);
                return 1;
        }
        init_start_pending();
        INIT_LOG(ULOG_SEV_INFO, ULOG_INIT_READY, init_count);
        init_supervise();
        return 0;
}
