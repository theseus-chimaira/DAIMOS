/** @file login.c
 * @brief Terminal login, account lookup, credential transition and configured shell execution.
 */
#include <string.h>
#include "text.h"
#include "logevent.h"

#define LOGIN_LINE_MAX 127U
#define LOGIN_NAME_MAX 31U
#define LOGIN_PASS_MAX 63U

struct login_account {
        unsigned int uid;
        unsigned int gid;
        char password[LOGIN_PASS_MAX + 1U];
        kword_t home[U_PATH_WORDS];
        kword_t shell[U_PATH_WORDS];
};

/** @brief Copy NUL-terminated text into a bounded destination; fail if it cannot fit. */
static int
text_copy(char *dst, unsigned int size, const char *src)
{
        unsigned int i;

        if (size == 0U)
                return -1;
        for (i = 0U; src[i] != 0; ++i) {
                if (i + 1U >= size)
                        return -1;
                dst[i] = src[i];
        }
        dst[i] = 0;
        return 0;
}

/** @brief Parse a nonempty decimal UID/GID field limited to nine bits. */
static int
parse_uint(const char *s, unsigned int *vp)
{
        unsigned int v;
        unsigned int i;

        if (s == 0 || s[0] == 0)
                return -1;
        v = 0U;
        for (i = 0U; s[i] != 0; ++i) {
                if (s[i] < '0' || s[i] > '9')
                        return -1;
                if (v > 077777U)
                        return -1;
                v = v * 10U + (unsigned int)(s[i] - '0');
        }
        if (v > 0777U)
                return -1;
        *vp = v;
        return 0;
}

/** @brief Parse a counted SIXBIT decimal TTY number within the supported logical-terminal range. */
static int
parse_s6_uint(const kword_t *s, unsigned int *vp)
{
        unsigned int i;
        unsigned int n;
        unsigned int wi;
        unsigned int sh;
        unsigned int ch;
        unsigned int v;

        if (s == 0 || vp == 0)
                return -1;
        n = (unsigned int)(s[0] & 0777777UL);
        if (n == 0U || n > 6U)
                return -1;
        v = 0U;
        for (i = 0U; i < n; ++i) {
                wi = 1U + i / 6U;
                sh = 30U - (i % 6U) * 6U;
                ch = (unsigned int)(((s[wi] >> sh) & 077UL) + 040UL);
                if (ch < '0' || ch > '9')
                        return -1;
                v = v * 10U + ch - '0';
                if (v > SYS_TTY_ID_MAX)
                        return -1;
        }
        *vp = v;
        return 0;
}

/** @brief Read printable terminal characters through newline; report input failure or drained overlong line distinctly. */
static int
login_getline(char *buf, unsigned int size)
{
        unsigned int n;
        int ch;

        n = 0U;
        for (;;) {
                ch = dsys_readchar(0);
                if (ch == -2)
                        return -1;
                if (ch < 0)
                        return -1;
                if (ch == '\r' || ch == '\n') {
                        if (n == size)
                                return -2;  /* complete but overlong line */
                        buf[n] = 0;
                        return (int)n;
                }
                if (ch < 040 || ch > 0176)
                        continue;
                if (n + 1U < size)
                        buf[n++] = (char)ch;
                else
                        n = size;
        }
}

/* Return 0 for a valid matching account and -1 otherwise. */
static int
find_account(const char *name, struct login_account *account)
{
        struct u_text_reader r;
        char line[LOGIN_LINE_MAX + 1U];
        char *f[6];
        int n;
        int result;

        r.fd = -1;
        if (u_text_open(&r, "/CONFIG/PASSWD") != 0)
                return -1;
        result = -1;
        for (;;) {
                n = u_text_getline(&r, line, sizeof(line));
                if (n == U_TEXT_EOF)
                        break;
                if (n < 0) {
                        result = -1;
                        break;
                }
                n = u_text_fields(line, f, 6U);
                if (n == 0)
                        continue;
                if (n != 6 || (strcmp(f[0], name) != 0))
                        continue;
                if (parse_uint(f[2], &account->uid) != 0 ||
                    parse_uint(f[3], &account->gid) != 0 ||
                    text_copy(account->password, sizeof(account->password),
                    f[1]) != 0 ||
                    u_s6_pack(account->home, U_PATH_WORDS, f[4]) != 0 ||
                    u_s6_pack(account->shell, U_PATH_WORDS, f[5]) != 0) {
                        result = -1;
                        break;
                }
                result = 0;
                break;
        }
        u_text_close(&r);
        return result;
}

/** @brief Build a bounded counted SIXBIT KEY=VALUE record from ASCII key and packed value. */
static int
env_pack_pair(kword_t *dst, const char *key, const kword_t *value)
{
        unsigned int pos;
        unsigned int i;
        unsigned int wi;
        unsigned int sh;
        unsigned int ch;

        for (i = 0U; i < U_PATH_WORDS; ++i)
                dst[i] = 0UL;
        pos = 0U;
        for (i = 0U; key[i] != 0; ++i) {
                if (pos >= SYS_RUN_ARG_MAX_CHARS)
                        return -1;
                wi = 1U + pos / 6U;
                sh = 30U - (pos % 6U) * 6U;
                dst[wi] |= ((kword_t)(((unsigned int)key[i] - 040U) & 077U)) << sh;
                ++pos;
        }
        if (pos >= SYS_RUN_ARG_MAX_CHARS)
                return -1;
        wi = 1U + pos / 6U;
        sh = 30U - (pos % 6U) * 6U;
        dst[wi] |= ((kword_t)('=' - 040U)) << sh;
        ++pos;
        for (i = 0U; i < (unsigned int)value[0]; ++i) {
                if (pos >= SYS_RUN_ARG_MAX_CHARS)
                        return -1;
                ch = (unsigned int)((value[1U + i / 6U] >>
                    (30U - (i % 6U) * 6U)) & 077UL);
                wi = 1U + pos / 6U;
                sh = 30U - (pos % 6U) * 6U;
                dst[wi] |= (kword_t)ch << sh;
                ++pos;
        }
        dst[0] = (kword_t)pos;
        return 0;
}

/** @brief Pack a text value, then construct the same counted environment record. */
static int
env_pack_text_pair(kword_t *dst, const char *key, const char *value)
{
        kword_t packed[U_PATH_WORDS];

        if (u_s6_pack(packed, U_PATH_WORDS, value) != 0)
                return -1;
        return env_pack_pair(dst, key, packed);
}

/** @brief Return the number of words in a counted SIXBIT record, including its length word. */
static unsigned int
record_words(const kword_t *record)
{
        return 1U + ((unsigned int)record[0] + 5U) / 6U;
}

/** @brief Build an EXEC launch block with path, argv[0] and five environment records for the authenticated shell. */
static int
exec_shell(const kword_t *path, const kword_t *home, const char *name)
{
        kword_t block[SYS_EXEC_FIXED_WORDS + 7U * U_PATH_WORDS];
        kword_t record[U_PATH_WORDS];
        struct sys_exec_args *exec;
        const char *path_env;
        unsigned int path_words;
        unsigned int words;
        unsigned int total;
        unsigned int i;

        path_words = record_words(path);
        if (path_words > U_PATH_WORDS)
                return -1;
        total = SYS_EXEC_FIXED_WORDS;
        for (i = 0U; i < path_words; ++i)
                block[total++] = path[i];
        for (i = 0U; i < path_words; ++i)
                block[total++] = path[i];

#define APPEND_ENV_RECORD() \
        do { \
                words = record_words(record); \
                for (i = 0U; i < words; ++i) \
                        block[total++] = record[i]; \
        } while (0)

        if (env_pack_pair(record, "HOME", home) != 0)
                return -1;
        APPEND_ENV_RECORD();
        path_env = "/SYSTEM/EXEC:/OPTION/BASE/EXEC";
        if (env_pack_text_pair(record, "PATH", path_env) != 0)
                return -1;
        APPEND_ENV_RECORD();
        if (env_pack_text_pair(record, "USER", name) != 0)
                return -1;
        APPEND_ENV_RECORD();
        if (env_pack_text_pair(record, "LOGNAME", name) != 0)
                return -1;
        APPEND_ENV_RECORD();
        if (env_pack_pair(record, "SHELL", path) != 0)
                return -1;
        APPEND_ENV_RECORD();
#undef APPEND_ENV_RECORD

        exec = (struct sys_exec_args *)block;
        exec->version_words = SYS_RUN_HEADER(SYS_EXEC_VERSION, total);
        exec->argc = 1UL;
        exec->envc = 5UL;
        return dsys_exec(exec);
}

/** @brief Create a session, attach the requested TTY, set foreground group and enable cooked input. */
static int
setup_tty(unsigned int tty)
{
        int pgrp;

        if (tty > SYS_TTY_ID_MAX)
                return -1;
        if (dsys_procctl(SYS_PROCCTL_NEWSESSION, 0U) < 0)
                return -1;
        if (dsys_procctl(SYS_PROCCTL_TTY_ATTACH, tty) != (int)tty)
                return -1;
        pgrp = dsys_procctl(SYS_PROCCTL_GETPGRP, 0U);
        if (pgrp < 0 || dsys_procctl(SYS_PROCCTL_TTY_SETFG,
            (unsigned int)pgrp) != pgrp)
                return -1;
        if (dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
            SYS_TTY_MODE_COOKED) != (int)SYS_TTY_MODE_COOKED)
                return -1;
        return 0;
}

/* Offer the DATE utility only to a privileged session with unset UTC.
 * The child inherits the authenticated terminal but cannot replace LOGIN.
 * DATE handles interactive UTC entry before the shell is executed.
 */
static void
login_unset_date(unsigned int uid)
{
        kword_t path[U_PATH_WORDS];
        kword_t block[SYS_RUN_FIXED_WORDS + 2U * U_PATH_WORDS + 3U];
        struct sys_run *run;
        kword_t status;
        unsigned int words;
        unsigned int i;
        unsigned int off;
        int pid;

        if (uid != 0U || dsys_gettime() != 0UL ||
            u_s6_pack(path, U_PATH_WORDS, "/SYSTEM/EXEC/DATE") != 0)
                return;
        words = 1U + ((unsigned int)path[0] + 5U) / 6U;
        off = SYS_RUN_FIXED_WORDS;
        for (i = 0U; i < sizeof(block) / sizeof(block[0]); ++i)
                block[i] = 0UL;
        run = (struct sys_run *)block;
        run->version_words = SYS_RUN_HEADER(SYS_RUN_VERSION,
            off + 2U * words + 3U);
        run->flags = SYS_RUN_PGRP_INHERIT;
        run->fdmap_count = 3UL;
        run->argc = 1UL;
        for (i = 0U; i < words; ++i) {
                block[off + i] = path[i];
                block[off + words + i] = path[i];
        }
        off += 2U * words;
        block[off] = SYS_RUN_FD_MAP(0U, 0U);
        block[off + 1U] = SYS_RUN_FD_MAP(1U, 1U);
        block[off + 2U] = SYS_RUN_FD_MAP(2U, 2U);
        pid = dsys_run(run);
        if (pid >= 0)
                (void)dsys_wait((unsigned int)pid, &status, 0U);
}

/** @brief Authenticate a terminal account, establish credentials and home directory, then replace LOGIN with its shell. */
int
main(int argc, kword_t **argv, kword_t **envp)
{
        struct login_account account;
        char name[LOGIN_NAME_MAX + 1U];
        char password[LOGIN_PASS_MAX + 1U];
        unsigned int tty;
        int auth;

        (void)envp;
        if (argc < 2 || argv == 0 || parse_s6_uint(argv[1], &tty) != 0 ||
            setup_tty(tty) != 0) {
                (void)u_puts(2, "LOGIN: TTY FAILED");
                (void)u_crlf(2);
                (void)dsys_exit(1);
                return 1;
        }
        for (;;) {
                (void)u_puts(1, "LOGIN: ");
                auth = login_getline(name, sizeof(name));
                if (auth == -1)
                        break;
                if (auth >= 0)
                        auth = find_account(name, &account);
                if (auth != 0) {
                        (void)ulog_event(ULOG_SEV_WARNING, ULOG_SRC_LOGIN,
                            ULOG_LOGIN_FAIL, (kword_t)tty);
                        (void)u_puts(1, "LOGIN INCORRECT");
                        (void)u_crlf(1);
                        continue;
                }
                if (account.password[0] != 0) {
                        (void)u_puts(1, "PASSWORD: ");
                        if (dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                            SYS_TTY_MODE_CANONICAL | SYS_TTY_MODE_SIGNALS) < 0)
                                break;
                        auth = login_getline(password, sizeof(password));
                        (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                            SYS_TTY_MODE_COOKED);
                        if (auth == -1)
                                break;
                        (void)u_crlf(1);
                        if (auth < 0 || strcmp(password, account.password) != 0) {
                                (void)ulog_event(ULOG_SEV_WARNING, ULOG_SRC_LOGIN,
                                    ULOG_LOGIN_FAIL, (kword_t)tty);
                                (void)u_puts(1, "LOGIN INCORRECT");
                                (void)u_crlf(1);
                                continue;
                        }
                }
                (void)ulog_event(ULOG_SEV_INFO, ULOG_SRC_LOGIN,
                    ULOG_LOGIN_OK, (kword_t)account.uid);
                if (dsys_procctl(SYS_PROCCTL_SETGID, account.gid) < 0 ||
                    dsys_procctl(SYS_PROCCTL_SETUID, account.uid) < 0 ||
                    dsys_umask(022U) < 0 || dsys_chdir(account.home) != 0) {
                        (void)ulog_event(ULOG_SEV_ERROR, ULOG_SRC_LOGIN,
                            ULOG_LOGIN_SESSION_FAIL, (kword_t)tty);
                        (void)u_puts(2, "LOGIN: SESSION FAILED");
                        (void)u_crlf(2);
                        break;
                }
                login_unset_date(account.uid);
                if (exec_shell(account.shell, account.home, name) != 0) {
                        (void)ulog_event(ULOG_SEV_ERROR, ULOG_SRC_LOGIN,
                            ULOG_LOGIN_EXEC_FAIL, (kword_t)tty);
                        (void)u_puts(2, "LOGIN: EXEC FAILED");
                        (void)u_crlf(2);
                }
                break;
        }
        (void)dsys_exit(1);
        return 1;
}
