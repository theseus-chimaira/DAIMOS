/** @file commands.c
 * @brief Implement separately linked native commands using counted SIXBIT arguments and explicit I/O descriptors.
 */
#include "cmd.h"

#ifndef DAIMOS_CMD_PROGRAM
#define DAIMOS_CMD_PROGRAM 0
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT
static int cmd_mounts(int argc, kword_t **argv, struct u_io *io);
#endif
#include "text.h"
#include "dtfs_media.h"
#include "dtfs_intent.h"
#include "volume_id.h"

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MKFS_DTFS
/* Map a literal physical drive path to its unit; formatting is restricted
 * to the eight direct DECtape endpoints, never an arbitrary pathname. */
static int
cmd_dtfs_device_unit(const kword_t *path)
{
        static const char *const names[8] = {
                "/DEV/DTC0", "/DEV/DTC1", "/DEV/DTC2", "/DEV/DTC3",
                "/DEV/DTC4", "/DEV/DTC5", "/DEV/DTC6", "/DEV/DTC7"
        };
        unsigned int unit;

        for (unit = 0U; unit < 8U; ++unit)
                if (u_s6_eq(path, names[unit]))
                        return (int)unit;
        return -1;
}
#endif

/** @brief Print the command diagnostic and optional path to the error descriptor, returning failure. */
static int
cmd_err(struct u_io *io, const char *name, kword_t *path)
{
        if (u_puts(io->err_fd, name) != 0 ||
            u_puts(io->err_fd, ": ") != 0)
                return 1;
        if (path != 0 && u_put_s6(io->err_fd, path) != 0)
                return 1;
        (void)u_crlf(io->err_fd);
        return 1;
}

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_ECHO
/** @brief Write arguments separated by spaces and terminate the output line. */
static int
cmd_echo(int argc, kword_t **argv, struct u_io *io)
{
        int i;
        for (i = 1; i < argc; ++i) {
                if (i != 1 && u_putc(io->out_fd, ' ') != 0) return 1;
                if (u_put_s6(io->out_fd, argv[i]) != 0) return 1;
        }
        return u_crlf(io->out_fd);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CAT
#include "cat_stream.h"
/* Private mode bit above the six option bits returned by u_s6_getflags. */
#define U_CAT_TTY 64U
#include "s6-getflags.h"

/** @brief Route CAT diagnostics through the text sink when appropriate without altering its data stream. */
static int
cat_err(struct u_io *io, const char *name, kword_t *path)
{
        int sink;
        /* Only diagnostics need the ordinary short-record sink. CAT's
         * data stream must never be routed through it. */
        sink = dsys_isatty(io->err_fd) < 0 &&
            u_text_sink_attach(io->err_fd) == 0;
        (void)cmd_err(io, name, path);
        if (sink)
                (void)u_text_sink_detach();
        return 1;
}

/** @brief Parse CAT options and copy word or formatted text streams according to input and output types. */
static int
cmd_cat(int argc, kword_t **argv, struct u_io *io)
{
        struct u_text_reader r;
        struct u_cat_state state;
        /* Alphabet order matches the U_CAT_* bit definitions. */
        static const kword_t options = PDP10_SIX6('B','E','N','S','6','R');
        kword_t *path, *standard_input;
        int i, rc, next, fd, own;

        state.number = 0UL;
        state.blank = 0;
        i = u_s6_getflags(argc, argv, options, &state.flags);
        if (i < 0)
                return cat_err(io, "CAT: INVALID OPTION", 0);
        if (dsys_isatty(io->out_fd) >= 0)
                state.flags |= U_CAT_TEXT | U_CAT_TTY;
        /* Normalize explicit raw mode to the default word copy. */
        if (state.flags & U_CAT_RAW) {
                if (state.flags != U_CAT_RAW)
                        return cat_err(io, "CAT: RAW MODE CONFLICT", 0);
                state.flags = 0U;
        }

        /* No operands means one borrowed stdin. A literal '-' also
         * borrows stdin; never close it between operands. */
        argv += i;
        argc -= i;
        if (!argc) {
                standard_input = 0;
                argv = &standard_input;
        }
        rc = 0;
        do {
                path = *argv++;
                own = path && !U_S6_IS_DASH(path);
                fd = own ?
                    dsys_open(path, SYS_O_RDONLY) : io->in_fd;
                if (fd < 0) {
                        rc = cat_err(io, "CAT: OPEN FAILED", argv[-1]);
                        continue;
                }
                if (!state.flags)
                        next = u_copy_words(fd, io->out_fd, r.words,
                            U_TEXT_READ_WORDS);
                else {
                        U_TEXT_READER_INIT(&r, fd);
                        do {
                                next = (state.flags & U_CAT_FORMAT) ?
                                    u_cat_format(&r, io->out_fd,
                                        state.flags & U_CAT_TTY, &state) :
                                    u_cat_plain(&r, io->out_fd,
                                        state.flags & U_CAT_TTY);
                        } while (next == 1);
                }
                if (own && dsys_close(fd) != 0)
                        rc = cat_err(io, "CAT: CLOSE FAILED", argv[-1]);
                if (next == U_CAT_WRITE_ERROR)
                        return cat_err(io, "CAT: OUTPUT FAILED", 0);
                if (next != U_TEXT_EOF) {
                        rc = cat_err(io, "CAT: INPUT FAILED", argv[-1]);
                        /* A partial S6REC output cannot safely be followed
                         * by another header. Raw I/O may continue. */
                        if (state.flags)
                                return rc;
                }
        } while (--argc > 0);
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_LS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DEVS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MODS
static int
cmd_ls_one(kword_t *path, struct u_io *io)
{
        struct vfs_stat st;
        struct vfs_dirent ent;
        kword_t name[U_ARG_WORDS];
        int fd;
        int r;
        if (dsys_stat(path, &st) != 0) return cmd_err(io, "LS", path);
        if (st.type != VFS_TYPE_DIR) {
                if (u_put_s6(io->out_fd, path) != 0 || u_crlf(io->out_fd) != 0) return 1;
                return 0;
        }
        fd = dsys_open(path, SYS_O_RDONLY);
        if (fd < 0) return cmd_err(io, "LS", path);
        for (;;) {
                r = dsys_dirread(fd, &ent);
                if (r == 0) break;
                if (r < 0) { (void)dsys_close(fd); return 1; }
                if (u_s6_from_dirent(name, U_ARG_WORDS, &ent) != 0) return 1;
                if (ent.type == VFS_TYPE_DIR) {
                        if (u_putc(io->out_fd, 'D') != 0) return 1;
                } else if (ent.type == VFS_TYPE_MOUNTSRC) {
                        if (u_putc(io->out_fd, 'M') != 0) return 1;
                } else if (ent.type == VFS_TYPE_BLOCK) {
                        if (u_putc(io->out_fd, 'B') != 0) return 1;
                } else if (ent.type == VFS_TYPE_CHAR) {
                        if (u_putc(io->out_fd, 'C') != 0) return 1;
                } else if (u_putc(io->out_fd, 'F') != 0) return 1;
                if (u_putc(io->out_fd, ' ') != 0 || u_put_s6(io->out_fd, name) != 0 || u_crlf(io->out_fd) != 0) return 1;
        }
        return dsys_close(fd) != 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_LS
/** @brief List operand directories or the current directory using a bounded line-oriented output sink. */
static int
cmd_ls(int argc, kword_t **argv, struct u_io *io)
{
        static kword_t dot[2] = { 1UL, PDP10_SIX6('.',' ',' ',' ',' ',' ') };
        int i;
        int own_sink;
        int rc;

        /* Directory listings are naturally line-oriented S6REC text.  On a
         * terminal, batching each completed line through the existing text
         * sink avoids one WRITECHAR trap per output character.  If DSH has
         * already attached the sink for redirection, simply use that sink and
         * leave its lifetime to the caller. */
        own_sink = u_text_sink_attach(io->out_fd) == 0;
        rc = 0;
        if (argc < 2) {
                rc = cmd_ls_one(dot, io);
        } else {
                for (i = 1; i < argc; ++i)
                        if (cmd_ls_one(argv[i], io) != 0)
                                rc = 1;
        }
        if (own_sink && u_text_sink_detach() != 0)
                rc = 1;
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MKDIR
/** @brief Create each requested directory, reporting failures and unsupported operations independently. */
static int
cmd_mkdir(int argc, kword_t **argv, struct u_io *io)
{
        int i, r, rc = 0;
        if (argc < 2) return cmd_err(io, "MKDIR", 0);
        for (i = 1; i < argc; ++i) {
                r = dsys_mkdir(argv[i]);
                if (r == SYS_ERR_UNSUPPORTED) {
                        if (u_puts(io->err_fd, "MKDIR: ") != 0 ||
                            u_put_s6(io->err_fd, argv[i]) != 0 ||
                            u_puts(io->err_fd, ": UNSUPPORTED") != 0 ||
                            u_crlf(io->err_fd) != 0)
                                return 1;
                        rc = 1;
                } else if (r != 0) {
                        rc = cmd_err(io, "MKDIR", argv[i]);
                }
        }
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_RM
#define RM_MAX_DEPTH 16U

/* Refuse directory aliases that could escape the requested subtree. */
static int
rm_safe_path(const kword_t *path)
{
        unsigned int count, i, shift, ch, part, dots;

        count = (unsigned int)path[0];
        if (count == 0U || count > (U_PATH_WORDS - 1U) * 6U)
                return 0;
        part = 0U;
        dots = 0U;
        for (i = 0U; i <= count; ++i) {
                if (i == count)
                        ch = '/';
                else {
                        shift = 30U - (i % 6U) * 6U;
                        ch = (unsigned int)((path[1U + i / 6U] >> shift)
                            & 077U) + 040U;
                }
                if (ch == '/') {
                        if (part == 1U && dots == 1U)
                                return 0;
                        if (part == 2U && dots == 2U)
                                return 0;
                        part = 0U;
                        dots = 0U;
                } else {
                        ++part;
                        if (ch == '.' && dots + 1U == part)
                                ++dots;
                }
        }
        /* Slash alone, or repeated slashes alone, refers to root. */
        for (i = 0U; i < count; ++i) {
                shift = 30U - (i % 6U) * 6U;
                if (((path[1U + i / 6U] >> shift) & 077U) != 017U)
                        return 1;
        }
        return 0;
}

/* STAT follows symbolic links. Inspect the last entry in its parent
 * directory instead, so RM -R LINK removes the link, not its target. */
static int
rm_entry_type(const kword_t *path, unsigned int *type)
{
        char full[U_PATH_WORDS * 6U];
        char leaf[U_PATH_WORDS * 6U];
        kword_t parent[U_PATH_WORDS];
        kword_t entry[U_ARG_WORDS];
        struct vfs_dirent ent;
        unsigned int i, count, slash, end, n;
        int fd, r;

        count = (unsigned int)path[0];
        if (count == 0U || count + 1U >= sizeof(full))
                return -1;
        for (i = 0U; i < count; ++i)
                full[i] = (char)(((path[1U + i / 6U] >>
                    (30U - (i % 6U) * 6U)) & 077U) + 040U);
        full[count] = 0;
        end = count;
        while (end > 1U && full[end - 1U] == '/')
                --end;
        slash = end;
        while (slash > 0U && full[slash - 1U] != '/')
                --slash;
        n = end - slash;
        if (n == 0U || n >= sizeof(leaf))
                return -1;
        for (i = 0U; i < n; ++i)
                leaf[i] = full[slash + i];
        leaf[n] = 0;
        if (slash == 0U) {
                if (u_s6_pack(parent, U_PATH_WORDS, ".") != 0)
                        return -1;
        } else {
                /* Retain '/' as the parent when the operand is at root. */
                full[slash == 1U ? 1U : slash - 1U] = 0;
                if (u_s6_pack(parent, U_PATH_WORDS, full) != 0)
                        return -1;
        }
        fd = dsys_open(parent, SYS_O_RDONLY);
        if (fd < 0)
                return -1;
        while ((r = dsys_dirread(fd, &ent)) > 0) {
                if (u_s6_from_dirent(entry, U_ARG_WORDS, &ent) != 0) {
                        r = -1;
                        break;
                }
                if (u_s6_eq(entry, leaf)) {
                        *type = ent.type;
                        break;
                }
        }
        if (dsys_close(fd) != 0 || r <= 0)
                return -1;
        return 0;
}

/* Convert a counted SIXBIT path, adding a single directory entry. */
static int
rm_join(kword_t *dst, const kword_t *parent, const struct vfs_dirent *ent)
{
        char name[U_PATH_WORDS * 6U];
        unsigned int i, n, count, word, shift;

        count = (unsigned int)parent[0];
        n = ent->name.chars;
        if (count == 0U || n == 0U || n > VFS_NAME_MAX_CHARS ||
            count + n + 2U >= sizeof(name))
                return -1;
        for (i = 0U; i < count; ++i) {
                word = 1U + i / 6U;
                shift = 30U - (i % 6U) * 6U;
                name[i] = (char)(((parent[word] >> shift) & 077U) + 040U);
        }
        if (name[count - 1U] != '/')
                name[count++] = '/';
        for (i = 0U; i < n; ++i) {
                shift = 30U - (i % 6U) * 6U;
                name[count++] = (char)(((ent->name.words[i / 6U] >> shift)
                    & 077U) + 040U);
        }
        name[count] = 0;
        return u_s6_pack(dst, U_PATH_WORDS, name);
}

/* Reopen the directory after deleting an entry: directory indexes can shift
 * on unlink. Never descend through links or mount-source nodes. */
static int
rm_tree(kword_t *path, unsigned int depth)
{
        struct vfs_stat st;
        struct vfs_dirent ent;
        kword_t child[U_PATH_WORDS];
        kword_t entry[U_ARG_WORDS];
        int fd, r;

        if (depth >= RM_MAX_DEPTH || dsys_stat(path, &st) != 0)
                return -1;
        if (st.type != VFS_TYPE_DIR)
                return dsys_unlink(path);
        for (;;) {
                fd = dsys_open(path, SYS_O_RDONLY);
                if (fd < 0)
                        return -1;
                for (;;) {
                        r = dsys_dirread(fd, &ent);
                        if (r <= 0)
                                break;
                        if (u_s6_from_dirent(entry, U_ARG_WORDS, &ent) != 0) {
                                r = -1;
                                break;
                        }
                        if (!u_s6_eq(entry, ".") && !u_s6_eq(entry, ".."))
                                break;
                }
                if (dsys_close(fd) != 0 || r < 0)
                        return -1;
                if (r == 0)
                        return dsys_rmdir(path);
                if (ent.type == VFS_TYPE_MOUNTSRC ||
                    rm_join(child, path, &ent) != 0)
                        return -1;
                if (ent.type == VFS_TYPE_DIR)
                        r = rm_tree(child, depth + 1U);
                else
                        r = dsys_unlink(child);
                if (r != 0)
                        return -1;
        }
}

/** @brief Parse recursive and force options and remove the selected paths. */
static int
cmd_rm(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int recursive, force;
        int i, rc, first;

        recursive = 0U;
        force = 0U;
        first = 1;
        while (first < argc) {
                if (u_s6_eq(argv[first], "-R") ||
                    u_s6_eq(argv[first], "-r"))
                        recursive = 1U;
                else if (u_s6_eq(argv[first], "-F") ||
                    u_s6_eq(argv[first], "-f"))
                        force = 1U;
                else if (u_s6_eq(argv[first], "--")) {
                        ++first;
                        break;
                } else
                        break;
                ++first;
        }
        if (first == argc)
                return force ? 0 : cmd_err(io, "RM", 0);
        rc = 0;
        for (i = first; i < argc; ++i) {
                unsigned int type;
                int result;

                /* Never permit recursive deletion of the directory anchors. */
                if (recursive && !rm_safe_path(argv[i])) {
                        rc = cmd_err(io, "RM", argv[i]);
                        continue;
                }
                if (!recursive) {
                        result = dsys_unlink(argv[i]);
                        if (result != 0 && !force)
                                rc = cmd_err(io, "RM", argv[i]);
                        continue;
                }
                result = rm_entry_type(argv[i], &type);
                if (result != 0 && force)
                        continue;
                if (result == 0 && type == VFS_TYPE_DIR)
                        result = rm_tree(argv[i], 0U);
                else if (result == 0)
                        result = dsys_unlink(argv[i]);
                else
                        result = -1;
                if (result != 0)
                        rc = cmd_err(io, "RM", argv[i]);
        }
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_PWD
/** @brief Fetch and print the current working directory as a counted path. */
static int
cmd_pwd(int argc, kword_t **argv, struct u_io *io)
{
        kword_t path[U_PATH_WORDS];
        (void)argc; (void)argv;
        if (dsys_getcwd(path, U_PATH_WORDS) != 0) return cmd_err(io, "PWD", 0);
        return u_put_s6(io->out_fd, path) != 0 || u_crlf(io->out_fd) != 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_READLINK
/* Print a stored link target or the resolved absolute SIXBIT path. */
static int
cmd_readlink(int argc, kword_t **argv, struct u_io *io)
{
        kword_t path[U_PATH_WORDS];
        int canonical = 0, first = 1, rc;

        if (argc > 1 && u_s6_eq(argv[1], "-F")) {
                canonical = 1;
                ++first;
        }
        if (argc > first && u_s6_eq(argv[first], "--")) ++first;
        if (argc != first + 1) return cmd_err(io, "READLINK", 0);
        if (canonical)
                rc = dsys_realpath(argv[first], path, U_PATH_WORDS);
        else
                rc = dsys_readlink(argv[first], path, U_PATH_WORDS);
        if (rc < 0) return cmd_err(io, "READLINK", argv[first]);
        return u_put_s6(io->out_fd, path) != 0 || u_crlf(io->out_fd) != 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_REALPATH
/* Print the canonical path of an existing native object. */
static int
cmd_realpath(int argc, kword_t **argv, struct u_io *io)
{
        kword_t path[U_PATH_WORDS];
        int quiet = 0, first = 1;

        if (argc > 1 && u_s6_eq(argv[1], "-Q")) {
                quiet = 1;
                ++first;
        }
        if (argc > first && u_s6_eq(argv[first], "--")) ++first;
        if (argc != first + 1) return cmd_err(io, "REALPATH", 0);
        if (dsys_realpath(argv[first], path, U_PATH_WORDS) < 0)
                return quiet ? 1 : cmd_err(io, "REALPATH", argv[first]);
        return u_put_s6(io->out_fd, path) != 0 || u_crlf(io->out_fd) != 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_STAT
/** @brief Print VFS type, word length, permissions, ownership and timestamp for each operand. */
static int
cmd_stat(int argc, kword_t **argv, struct u_io *io)
{
        struct vfs_stat st;
        int i, rc = 0;
        if (argc < 2) return cmd_err(io, "STAT", 0);
        for (i = 1; i < argc; ++i) {
                if (dsys_stat(argv[i], &st) != 0) { rc = cmd_err(io, "STAT", argv[i]); continue; }
                if (u_put_s6(io->out_fd, argv[i]) != 0 || u_puts(io->out_fd, " TYPE ") != 0 ||
                    u_put_uint(io->out_fd, st.type) != 0 || u_puts(io->out_fd, " WORDS ") != 0 ||
                    u_put_uint(io->out_fd, st.size_words) != 0 || u_puts(io->out_fd, " MODE ") != 0 ||
                    u_put_octal(io->out_fd, st.mode, 4U) != 0 || u_puts(io->out_fd, " UID ") != 0 ||
                    u_put_uint(io->out_fd, st.uid) != 0 || u_puts(io->out_fd, " GID ") != 0 ||
                    u_put_uint(io->out_fd, st.gid) != 0 || u_puts(io->out_fd, " MTIME ") != 0 ||
                    u_put_octal(io->out_fd, st.mtime, 12U) != 0 || u_crlf(io->out_fd) != 0) return 1;
        }
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_TOUCH
/** @brief Create missing files and set each operand's modification time to the current kernel timestamp. */
static int
cmd_touch(int argc, kword_t **argv, struct u_io *io)
{
        kword_t now;
        int i, fd, rc;

        if (argc < 2) return cmd_err(io, "TOUCH", 0);
        now = dsys_gettime();
        if (now == 0UL) return cmd_err(io, "TOUCH", 0);
        rc = 0;
        for (i = 1; i < argc; ++i) {
                fd = dsys_open(argv[i], SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND);
                if (fd < 0) { rc = cmd_err(io, "TOUCH", argv[i]); continue; }
                if (dsys_close(fd) != 0 || dsys_utime(argv[i], now) != 0)
                        rc = cmd_err(io, "TOUCH", argv[i]);
        }
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CP
/** @brief Copy a regular file as a bounded stream of native words to a created or truncated destination. */
static int
cmd_cp(int argc, kword_t **argv, struct u_io *io)
{
        struct vfs_stat st;
        kword_t buf[127];
        int in, out, n, rc;

        if (argc != 3) return cmd_err(io, "CP", 0);
        if (dsys_stat(argv[1], &st) != 0 || st.type != VFS_TYPE_REG)
                return cmd_err(io, "CP", argv[1]);
        in = dsys_open(argv[1], SYS_O_RDONLY);
        if (in < 0) return cmd_err(io, "CP", argv[1]);
        out = dsys_open(argv[2], SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC);
        if (out < 0) { (void)dsys_close(in); return cmd_err(io, "CP", argv[2]); }
        rc = 0;
        for (;;) {
                n = dsys_read_words(in, buf, 127U);
                if (n == 0) break;
                if (n < 0) { rc = 1; break; }
                if (u_write_words_all(out, buf, (unsigned int)n) != 0) {
                        rc = 1;
                        break;
                }
        }
        if (dsys_close(in) != 0 || dsys_close(out) != 0) rc = 1;
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CHMOD || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_INSTALL
static int
cmd_octal_mode(const kword_t *arg, unsigned int *modep)
{
        unsigned int i, n, wi, sh, ch, mode;

        if (arg == 0 || modep == 0) return -1;
        n = (unsigned int)(arg[0] & 0777777UL);
        if (n == 0U || n > 4U) return -1;
        mode = 0U;
        for (i = 0U; i < n; ++i) {
                wi = 1U + i / 6U;
                sh = 30U - (i % 6U) * 6U;
                ch = (unsigned int)(((arg[wi] >> sh) & 077UL) + 040U);
                if (ch < '0' || ch > '7') return -1;
                mode = (mode << 3) | (ch - '0');
        }
        *modep = mode;
        return 0;
}

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CHMOD
/** @brief Parse the octal mode and apply it to the selected path. */
static int
cmd_chmod(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int mode;
        if (argc != 3 || cmd_octal_mode(argv[1], &mode) != 0)
                return cmd_err(io, "CHMOD", 0);
        return dsys_chmod(argv[2], mode) == 0 ? 0 :
            cmd_err(io, "CHMOD", argv[2]);
}
#endif
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_INSTALL
/* Native INSTALL deliberately copies 36-bit words, not S6REC characters.
 * -D creates a directory; -M MODE selects file/directory permissions.
 * Paths are complete SIXBIT records, so no lossy pathname roundtrips occur. */
static int
cmd_install(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int mode;
        unsigned int i;
        unsigned int first;
        int directory;
        int in;
        int out;
        int n;
        int rc;
        kword_t buf[127];
        struct vfs_stat st;

        mode = 0555U;
        directory = 0;
        i = 1U;
        while (i < (unsigned int)argc) {
                if (u_s6_eq(argv[i], "-D")) {
                        directory = 1;
                        ++i;
                } else if (u_s6_eq(argv[i], "-M") && i + 1U < (unsigned int)argc) {
                        if (cmd_octal_mode(argv[i + 1U], &mode) != 0)
                                return cmd_err(io, "INSTALL MODE", argv[i + 1U]);
                        i += 2U;
                } else
                        break;
        }
        first = i;
        if (directory) {
                if (first + 1U != (unsigned int)argc)
                        return cmd_err(io, "INSTALL USAGE", 0);
                if (dsys_mkdir(argv[first]) != 0 &&
                    (dsys_stat(argv[first], &st) != 0 || st.type != VFS_TYPE_DIR))
                        return cmd_err(io, "INSTALL MKDIR", argv[first]);
                return dsys_chmod(argv[first], mode) == 0 ? 0 :
                    cmd_err(io, "INSTALL CHMOD", argv[first]);
        }
        if (first + 2U != (unsigned int)argc)
                return cmd_err(io, "INSTALL USAGE", 0);
        if (u_s6_eq(argv[first], "") ||
            u_s6_eq(argv[first + 1U], "") ||
            u_s6_eq(argv[first], "-"))
                return cmd_err(io, "INSTALL PATH", 0);
        if (dsys_stat(argv[first], &st) != 0 || st.type != VFS_TYPE_REG)
                return cmd_err(io, "INSTALL SOURCE", argv[first]);
        in = dsys_open(argv[first], SYS_O_RDONLY);
        if (in < 0)
                return cmd_err(io, "INSTALL OPEN", argv[first]);
        out = dsys_open(argv[first + 1U], SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC);
        if (out < 0) {
                (void)dsys_close(in);
                return cmd_err(io, "INSTALL CREATE", argv[first + 1U]);
        }
        rc = 0;
        for (;;) {
                n = dsys_read_words(in, buf, 127U);
                if (n == 0)
                        break;
                if (n < 0 || u_write_words_all(out, buf, (unsigned int)n) != 0) {
                        rc = 1;
                        break;
                }
        }
        if (dsys_close(in) != 0 || dsys_close(out) != 0)
                rc = 1;
        if (rc == 0 && dsys_chmod(argv[first + 1U], mode) != 0)
                rc = 1;
        return rc == 0 ? 0 : cmd_err(io, "INSTALL COPY", argv[first + 1U]);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CHOWN || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_TTYOUT || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_KILL
static int
cmd_uint_arg(const kword_t *arg, unsigned int *vp)
{
        unsigned int i, n, wi, sh, ch, v;

        if (arg == 0 || vp == 0) return -1;
        n = (unsigned int)(arg[0] & 0777777UL);
        if (n == 0U || n > 6U) return -1;
        v = 0U;
        for (i = 0U; i < n; ++i) {
                wi = 1U + i / 6U;
                sh = 30U - (i % 6U) * 6U;
                ch = (unsigned int)(((arg[wi] >> sh) & 077UL) + 040U);
                if (ch < '0' || ch > '9') return -1;
                v = v * 10U + (ch - '0');
                if (v > 0777U) return -1;
        }
        *vp = v;
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_KILL
/** @brief Validate a nonzero process ID and request its termination through PROCCTL. */
static int
cmd_kill(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int pid;

        if (argc != 2 || cmd_uint_arg(argv[1], &pid) != 0 || pid == 0U)
                return cmd_err(io, "KILL", 0);
        if (dsys_procctl(SYS_PROCCTL_EVENT_PID,
            SYS_EVENT_ARG(pid, SYS_EVENT_TERM)) != 0)
                return cmd_err(io, "KILL", argv[1]);
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CHOWN
/** @brief Parse the requested UID and GID and apply them to each operand. */
static int
cmd_chown(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int uid, gid;
        int i, rc;

        if (argc < 4 || cmd_uint_arg(argv[1], &uid) != 0 ||
            cmd_uint_arg(argv[2], &gid) != 0)
                return cmd_err(io, "CHOWN", 0);
        rc = 0;
        for (i = 3; i < argc; ++i)
                if (dsys_chown(argv[i], uid, gid) != 0)
                        rc = cmd_err(io, "CHOWN", argv[i]);
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_RMDIR
/** @brief Remove each requested directory and report any failure. */
static int
cmd_rmdir(int argc, kword_t **argv, struct u_io *io)
{
        int i, rc;

        if (argc < 2) return cmd_err(io, "RMDIR", 0);
        rc = 0;
        for (i = 1; i < argc; ++i)
                if (dsys_rmdir(argv[i]) != 0)
                        rc = cmd_err(io, "RMDIR", argv[i]);
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DATE
/** @brief Write the low two decimal digits with leading zero padding. */
static int
cmd_put2(int fd, unsigned int v)
{
        return u_putc(fd, '0' + (int)((v / 10U) % 10U)) != 0 ||
            u_putc(fd, '0' + (int)(v % 10U)) != 0;
}

/* Strict YYYY-MM-DD HH:MM:SS UTC parser for DATE SET. */
static int
cmd_date_parse(const char *s, kword_t *tp)
{
        unsigned int y, m, d, h, n, sec, maxday, yy;
        unsigned int i;
        static const unsigned char mdays[12] = {
            31,28,31,30,31,30,31,31,30,31,30,31
        };
        static const unsigned int pos[14] = {
            0,1,2,3,5,6,8,9,11,12,14,15,17,18
        };
        unsigned int digit[14];
        for (i = 0U; i < 19U; ++i) {
                unsigned int j, found;
                if (i == 4U || i == 7U || i == 10U ||
                    i == 13U || i == 16U) {
                        if (s[i] != (i == 4U || i == 7U ? '-' :
                            (i == 10U ? ' ' : ':')))
                                return -1;
                        continue;
                }
                found = 0U;
                for (j = 0U; j < 14U; ++j) {
                        if (pos[j] == i) {
                                if (s[i] < '0' || s[i] > '9')
                                        return -1;
                                digit[j] = (unsigned int)(s[i] - '0');
                                found = 1U;
                                break;
                        }
                }
                if (!found)
                        return -1;
        }
        if (s[19] != 0)
                return -1;
        y = digit[0]*1000U+digit[1]*100U+digit[2]*10U+digit[3];
        m = digit[4]*10U+digit[5];
        d = digit[6]*10U+digit[7];
        h = digit[8]*10U+digit[9];
        n = digit[10]*10U+digit[11];
        sec = digit[12]*10U+digit[13];
        if (y < 2026U || y > 2125U || m < 1U || m > 12U ||
            h > 23U || n > 59U || sec > 59U)
                return -1;
        maxday = (unsigned int)mdays[m-1U];
        if (m == 2U && y % 4U == 0U &&
            (y % 100U != 0U || y % 400U == 0U))
                ++maxday;
        if (d == 0U || d > maxday)
                return -1;
        yy = y % 100U;
        *tp = ((kword_t)(((yy / 10U) << 4U) | (yy % 10U)) << 26U) |
            ((y >= 2100U) ? 0200000000000UL : 0UL) |
            ((kword_t)m << 22U) | ((kword_t)d << 17U) |
            ((kword_t)h << 12U) | ((kword_t)n << 6U) | sec;
        return 0;
}

/** @brief Prompt for a UTC date and time, validate the input and request a kernel clock update. */
static int
cmd_date_set(struct u_io *io)
{
        char value[21];
        unsigned int i;
        int ch;
        kword_t t;
        (void)u_puts(io->out_fd, "UTC (YYYY-MM-DD HH:MM:SS): ");
        for (i = 0U; i < 20U; ++i) {
                ch = dsys_readchar(io->in_fd);
                if (ch < 0)
                        return cmd_err(io, "DATE", 0);
                if (ch == 015 || ch == 012)
                        break;
                value[i] = (char)ch;
        }
        if (i != 19U)
                return cmd_err(io, "DATE", 0);
        value[i] = 0;
        if (cmd_date_parse(value, &t) != 0 || dsys_settime(t) != 0)
                return cmd_err(io, "DATE", 0);
        return 0;
}

/** @brief Display the packed kernel UTC time or enter the clock-setting prompt. */
static int
cmd_date(int argc, kword_t **argv, struct u_io *io)
{
        kword_t t;
        unsigned int bcd, year, month, day, hour, minute, second;

        if (argc == 1 && dsys_gettime() == 0UL)
                return cmd_date_set(io);
        if (argc == 2 && u_s6_eq(argv[1], "SET"))
                return cmd_date_set(io);
        if (argc != 1) return cmd_err(io, "DATE", 0);
        t = dsys_gettime();
        if (t == 0UL) return cmd_err(io, "DATE", 0);
        bcd = (unsigned int)((t >> 26) & 0377UL);
        year = ((bcd >> 4) & 017U) * 10U + (bcd & 017U);
        year += (t & 0200000000000UL) != 0UL ? 2100U : 2000U;
        month = (unsigned int)((t >> 22) & 017UL);
        day = (unsigned int)((t >> 17) & 037UL);
        hour = (unsigned int)((t >> 12) & 037UL);
        minute = (unsigned int)((t >> 6) & 077UL);
        second = (unsigned int)(t & 077UL);
        if (u_put_uint(io->out_fd, year) != 0 || u_putc(io->out_fd, '-') != 0 ||
            cmd_put2(io->out_fd, month) != 0 || u_putc(io->out_fd, '-') != 0 ||
            cmd_put2(io->out_fd, day) != 0 || u_putc(io->out_fd, ' ') != 0 ||
            cmd_put2(io->out_fd, hour) != 0 || u_putc(io->out_fd, ':') != 0 ||
            cmd_put2(io->out_fd, minute) != 0 || u_putc(io->out_fd, ':') != 0 ||
            cmd_put2(io->out_fd, second) != 0 || u_puts(io->out_fd, " UTC") != 0)
                return 1;
        return u_crlf(io->out_fd);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MKFS_DTFS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_FSCK_DTFS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT_DTFS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT
static unsigned int
cmd_arg_char(const kword_t *arg, unsigned int off)
{
        unsigned int wi;
        unsigned int sh;

        wi = 1U + off / 6U;
        sh = 30U - (off % 6U) * 6U;
        return (unsigned int)(((arg[wi] >> sh) & 077UL) + 040U);
}

/** @brief Compare a bounded packed option substring with a case-insensitive option name. */
static int
cmd_opt_name(const kword_t *arg, unsigned int off, unsigned int len,
    const char *name)
{
        unsigned int i;
        unsigned int ch;
        unsigned int want;

        for (i = 0U; i < len; ++i) {
                if (name[i] == 0)
                        return 0;
                ch = cmd_arg_char(arg, off + i);
                want = (unsigned int)name[i];
                if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
                if (want >= 'a' && want <= 'z') want -= 'a' - 'A';
                if (ch != want)
                        return 0;
        }
        return name[len] == 0;
}

/** @brief Calculate the counted string's header and payload word count. */
static unsigned int
cmd_record_words(const kword_t *record)
{
        return 1U + ((unsigned int)record[0] + 5U) / 6U;
}

/** @brief Parse the comma-separated DTFS access and format options, rejecting duplicates and unknown values. */
static int
cmd_dtfs_options(const kword_t *arg, unsigned int *flagsp,
    unsigned int *typep)
{
        unsigned int n;
        unsigned int start;
        unsigned int i;
        unsigned int flags;
        int seen_access;
        unsigned int type;

        if (arg == 0 || flagsp == 0 || typep == 0)
                return -1;
        n = (unsigned int)(arg[0] & 0777777UL);
        if (n == 0U)
                return -1;
        flags = SYS_MOUNT_RDONLY;
        seen_access = 0;
        type = SYS_DTFS_TYPE_AUTO;
        start = 0U;
        for (i = 0U; i <= n; ++i) {
                if (i != n && cmd_arg_char(arg, i) != ',')
                        continue;
                if (i == start)
                        return -1;
                if (cmd_opt_name(arg, start, i - start, "RO")) {
                        if (seen_access) return -1;
                        flags = SYS_MOUNT_RDONLY;
                        seen_access = 1;
                } else if (cmd_opt_name(arg, start, i - start, "RW")) {
                        if (seen_access) return -1;
                        flags = SYS_MOUNT_RW;
                        seen_access = 1;
                } else if (cmd_opt_name(arg, start, i - start, "NATIVE")) {
                        if (type != SYS_DTFS_TYPE_AUTO) return -1;
                        type = SYS_DTFS_TYPE_NATIVE;
                } else {
                        return -1;
                }
                start = i + 1U;
        }
        *flagsp = flags;
        *typep = type;
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MKFS_DTFS
/** @brief Format native DTFS with a generated volume identity, publishing the clean intent record after directory initialization. */
static int
cmd_mkfs_dtfs(int argc, kword_t **argv, struct u_io *io)
{
        kword_t dir[DTFS_BLOCK_WORDS];
        unsigned int i, site, ch, n;
        unsigned long slot, id;
        int unit;

        unit = argc == 4 ? cmd_dtfs_device_unit(argv[3]) : -1;
        if (argc != 4 || !u_s6_eq(argv[1], "-S") || unit < 0)
                return cmd_err(io, "MKFS.DTFS", 0);
        n = (unsigned int)argv[2][0];
        if (n == 0U)
                return cmd_err(io, "MKFS.DTFS", 0);
        site = 0U;
        for (i = 0U; i < n; ++i) {
                ch = cmd_arg_char(argv[2], i);
                if (ch < '0' || ch > '9')
                        return cmd_err(io, "MKFS.DTFS", 0);
                site = site * 10U + ch - '0';
                if (site > 63U)
                        return cmd_err(io, "MKFS.DTFS", 0);
        }
        if (volume_id_clock(dsys_gettime(), &slot) != 0 ||
            volume_id_generate(slot, site, &id) != 0)
                return cmd_err(io, "MKFS.DTFS", 0);
        /* Invalidate the previous record first. Publish CLEAN last,
         * only after the new directory has been written successfully.
         * All three writes reuse the same block workspace.
         */
        for (i = 0U; i != DTFS_BLOCK_WORDS; ++i)
                dir[i] = 0UL;
        if (dsys_dtc_write_block((unsigned int)unit, DTFS_ID_BLOCK, dir) != 0)
                return cmd_err(io, "MKFS.DTFS", argv[3]);
        dir[0] = (kword_t)DTFS_OWNER_RESERVED << 31U;
        dir[14] = (kword_t)DTFS_OWNER_RESERVED << 21U;
        dir[82] = ((kword_t)DTFS_OWNER_NATIVE_TAG << 11U) |
            ((kword_t)DTFS_OWNER_NATIVE_TAG << 6U) |
            ((kword_t)DTFS_OWNER_NATIVE_TAG << 1U);
        dir[DTFS_MAGIC_WORD] = DTFS_NATIVE_MAGIC;
        if (dsys_dtc_write_block((unsigned int)unit, DTFS_DIR_BLOCK, dir) != 0)
                return cmd_err(io, "MKFS.DTFS", argv[3]);
        dir[14] = dir[82] = dir[DTFS_MAGIC_WORD] = 0UL;
        dir[DTFS_ID_MAGIC_WORD] = DTFS_INTENT_MAGIC;
        dir[DTFS_ID_WORD] = id;
        dir[DTFS_ID_CHECK_WORD] = DTFS_ID_CHECK(id);
        dir[DTFS_INTENT_STATE_WORD] = 0UL;
        dir[DTFS_INTENT_SEAL_WORD] = DTFS_INTENT_SEAL(id, 0UL);
        return dsys_dtc_write_block((unsigned int)unit, DTFS_ID_BLOCK, dir) == 0 ? 0 :
            cmd_err(io, "MKFS.DTFS", argv[3]);
}

#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_FSCK_DTFS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT_DTFS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT
static int
cmd_dtfs_probe(kword_t *device, struct u_io *io)
{
        kword_t block[SYS_RUN_FIXED_WORDS + 3U * U_PATH_WORDS + 3U];
        kword_t path[U_PATH_WORDS];
        struct sys_run *run;
        kword_t status;
        unsigned int words;
        unsigned int total;
        unsigned int i;
        unsigned int value;
        int pid;

        if (u_s6_pack(path, U_PATH_WORDS, "/SYSTEM/EXEC/DTFSPROBE") != 0)
                return -1;
        total = SYS_RUN_FIXED_WORDS;
        words = cmd_record_words(path);
        for (i = 0U; i < words; ++i)
                block[total++] = path[i];
        for (i = 0U; i < words; ++i)
                block[total++] = path[i];
        words = cmd_record_words(device);
        for (i = 0U; i < words; ++i)
                block[total++] = device[i];
        block[total++] = SYS_RUN_FD_MAP(0U, (unsigned int)io->in_fd);
        block[total++] = SYS_RUN_FD_MAP(1U, (unsigned int)io->out_fd);
        block[total++] = SYS_RUN_FD_MAP(2U, (unsigned int)io->err_fd);

        run = (struct sys_run *)block;
        run->version_words = SYS_RUN_HEADER(SYS_RUN_VERSION, total);
        run->flags = SYS_RUN_PGRP_INHERIT;
        run->pgrp = 0UL;
        run->fdmap_count = 3UL;
        run->argc = 2UL;
        run->envc = 0UL;
        pid = dsys_run(run);
        if (pid < 0 || dsys_wait((unsigned int)pid, &status, 0U) != pid ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED)
                return -1;
        value = SYS_WAIT_STATUS_VALUE(status);
        if (value != SYS_DTFS_TYPE_NATIVE)
                return -1;
        return (int)value;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_FSCK_DTFS
/** @brief Validate read-only options, probe the DTFS format and report recognized native media. */
static int
cmd_fsck_dtfs(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int flags;
        unsigned int type;
        kword_t *device;
        int found;

        flags = SYS_MOUNT_RDONLY;
        type = SYS_DTFS_TYPE_AUTO;
        if (argc == 2) {
                device = argv[1];
        } else if (argc == 4 && u_s6_eq(argv[1], "-O") &&
            cmd_dtfs_options(argv[2], &flags, &type) == 0) {
                device = argv[3];
        } else {
                return cmd_err(io, "FSCK.DTFS", 0);
        }
        if (flags != SYS_MOUNT_RDONLY)
                return cmd_err(io, "FSCK.DTFS", 0);
        found = cmd_dtfs_probe(device, io);
        if (found < 0 || (type != SYS_DTFS_TYPE_AUTO &&
            found != (int)type))
                return cmd_err(io, "FSCK.DTFS", device);
        if (u_puts(io->out_fd, "FSCK.DTFS ") != 0)
                return 1;
        if (u_puts(io->out_fd, "NATIVE OK") != 0) return 1;
        if (u_crlf(io->out_fd) != 0)
                return 1;
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT_DTFS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT
static int
cmd_mount_dtfs(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int flags;
        unsigned int type;
        kword_t *device;
        kword_t *target;
        int found;

        flags = SYS_MOUNT_RDONLY;
        type = SYS_DTFS_TYPE_AUTO;
        if (argc == 3) {
                device = argv[1];
                target = argv[2];
        } else if (argc == 5 && u_s6_eq(argv[1], "-O") &&
            cmd_dtfs_options(argv[2], &flags, &type) == 0) {
                device = argv[3];
                target = argv[4];
        } else {
                return cmd_err(io, "MOUNT.DTFS", 0);
        }
        found = cmd_dtfs_probe(device, io);
        if (found < 0 || (type != SYS_DTFS_TYPE_AUTO &&
            found != (int)type))
                return cmd_err(io, "MOUNT.DTFS", device);
        return dsys_dtfs_mount(device, target, flags | (unsigned int)found) == 0 ? 0 :
            cmd_err(io, "MOUNT.DTFS", target);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT
/** @brief List current mounts without operands or dispatch the DTFS mount operation. */
static int
cmd_mount(int argc, kword_t **argv, struct u_io *io)
{
        if (argc == 1)
                return cmd_mounts(argc, argv, io);
        return cmd_mount_dtfs(argc, argv, io);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_UNMOUNT
/** @brief Unmount the single requested path using the kernel mount interface. */
static int
cmd_unmount(int argc, kword_t **argv, struct u_io *io)
{
        if (argc != 2) return cmd_err(io, "UNMOUNT", 0);
        return dsys_unmount(argv[1]) == 0 ? 0 :
            cmd_err(io, "UNMOUNT", argv[1]);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MV
/** @brief Rename the source to the destination through the VFS rename service. */
static int
cmd_mv(int argc, kword_t **argv, struct u_io *io)
{
        if (argc != 3) return cmd_err(io, "MV", 0);
        return dsys_rename(argv[1], argv[2]) == 0 ? 0 : cmd_err(io, "MV", argv[1]);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_HEXDUMP
/** @brief Read words in bounded groups and display octal offsets and contents. */
static int
cmd_hexdump(int argc, kword_t **argv, struct u_io *io)
{
        kword_t w[8];
        kword_t off;
        int fd, n, i, j, rc;
        if (argc < 2) return cmd_err(io, "HEXDUMP", 0);
        rc = 0;
        for (j = 1; j < argc; ++j) {
                fd = dsys_open(argv[j], SYS_O_RDONLY);
                if (fd < 0) { rc = cmd_err(io, "HEXDUMP", argv[j]); continue; }
                off = 0;
                for (;;) {
                        n = dsys_read_words(fd, w, 8U);
                        if (n < 0) { rc = 1; break; }
                        if (n == 0) break;
                        for (i = 0; i < n; ++i) {
                                if (u_put_octal(io->out_fd, off++, 6U) != 0 || u_putc(io->out_fd, ' ') != 0 ||
                                    u_put_octal(io->out_fd, w[i], 12U) != 0 || u_crlf(io->out_fd) != 0) return 1;
                        }
                }
                if (dsys_close(fd) != 0) rc = 1;
        }
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_PS
/** @brief Enumerate process slots and report process and associated memory or terminal information. */
static int
cmd_ps(int argc, kword_t **argv, struct u_io *io)
{
        struct sys_procinfo p;
        struct sys_meminfo m;
        unsigned int i;
        unsigned int slots;
        unsigned int used;
        unsigned int td;
        unsigned int td_detail;
        int td_status;
        int own_sink;
        int rc;
        (void)argc; (void)argv;
        slots = SYS_PROC_SLOTS;
        used = SYS_PROC_SLOTS;
        if (dsys_meminfo(&m) == 0 && m.process_slots_total <= SYS_PROC_SLOTS) {
                slots = (unsigned int)m.process_slots_total;
                if (m.process_slots_used <= slots)
                        used = (unsigned int)m.process_slots_used;
        }
        own_sink = u_text_sink_attach(io->out_fd) == 0;
        rc = 0;
        if (u_puts(io->out_fd, "PID PPID S WORDS TD RETRY PVM DETAIL ERR COMM") != 0 ||
            u_crlf(io->out_fd) != 0) {
                rc = 1;
                goto ps_done;
        }
        for (i = 0U; i < slots && used != 0U; ++i) {
                if (dsys_procinfo(i, &p) != 0) continue;
                --used;
                td_status = dsys_procctl(SYS_PROCCTL_GETTEARDOWN,
                    SYS_TEARDOWN_PREVM_QUERY_ARG(i));
                td = td_status < 0 ? SYS_TEARDOWN_NONE :
                    (unsigned int)td_status;
                td_status = dsys_procctl(SYS_PROCCTL_GETTEARDOWN,
                    SYS_TEARDOWN_DETAIL_ARG(i));
                td_detail = td_status < 0 ? 0U : (unsigned int)td_status;
                if (u_put_uint(io->out_fd, p.pid) != 0 || u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, p.ppid) != 0 || u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, p.state) != 0 || u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, p.words) != 0 || u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, SYS_TEARDOWN_STAGE(td)) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, SYS_TEARDOWN_RETRY_TICKS(td)) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, SYS_TEARDOWN_IS_EXIT_PREVM(td)) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, td_detail) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd,
                        SYS_TEARDOWN_DETAIL_FILE_ERROR(td_detail)) != 0 ||
                    u_putc(io->out_fd, ' ') != 0) {
                        rc = 1;
                        goto ps_done;
                }
                {
                        kword_t s6[2];
                        s6[0] = 6U;
                        s6[1] = p.comm;
                        if (u_put_s6(io->out_fd, s6) != 0) {
                                rc = 1;
                                goto ps_done;
                        }
                }
                if (u_crlf(io->out_fd) != 0) {
                        rc = 1;
                        goto ps_done;
                }
        }
ps_done:
        if (own_sink && u_text_sink_detach() != 0)
                rc = 1;
        return rc;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DEVS
/** @brief List entries in the device namespace. */
static int
cmd_devs(int argc, kword_t **argv, struct u_io *io)
{
        static kword_t dev[2] = { 4UL, PDP10_SIX6('/','D','E','V',' ',' ') };
        (void)argc; (void)argv;
        return cmd_ls_one(dev, io);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MODS
/** @brief List device modules exposed through the monitor namespace. */
static int
cmd_mods(int argc, kword_t **argv, struct u_io *io)
{
        kword_t path[U_PATH_WORDS];

        (void)argc;
        (void)argv;
        if (u_s6_pack(path, U_PATH_WORDS, "/MONITOR/DEVICES") != 0)
                return 1;
        return cmd_ls_one(path, io);
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNTS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DF
static int
cmd_put_fsname(int fd, kword_t provider)
{
        switch ((unsigned int)provider) {
        case 4U: return u_puts(fd, "MEMFS");
        case 5U: return u_puts(fd, "DTFS");
        case 6U: return u_puts(fd, "D6FS");
        case 7U: return u_puts(fd, "TSFS");
        default: return u_puts(fd, "FS");
        }
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNTS || \
    DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT
static int
cmd_mounts(int argc, kword_t **argv, struct u_io *io)
{
        struct sys_fsinfo info;
        unsigned int slot;
        unsigned int capacity;
        int rc;

        (void)argv;
        if (argc != 1)
                return cmd_err(io, "MOUNT", 0);
        rc = dsys_fsinfo(SYS_FSINFO_CAPACITY_SLOT, 0);
        if (rc <= 0)
                return cmd_err(io, "MOUNT", 0);
        capacity = (unsigned int)rc;
        for (slot = 0U; slot < capacity; ++slot) {
                rc = dsys_fsinfo(slot, &info);
                if (rc < 0)
                        return cmd_err(io, "MOUNT", 0);
                if (rc == 0)
                        continue;
                if (cmd_put_fsname(io->out_fd, info.provider) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_s6(io->out_fd, info.path) != 0)
                        return 1;
                if ((info.flags & SYS_MOUNT_RDONLY) != 0U &&
                    u_puts(io->out_fd, " RO") != 0)
                        return 1;
                if (u_crlf(io->out_fd) != 0)
                        return 1;
        }
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DF
/** @brief Query filesystem capacity slots and print available and used word counts. */
static int
cmd_df(int argc, kword_t **argv, struct u_io *io)
{
        struct sys_fsinfo info;
        kword_t free_words;
        unsigned int slot;
        unsigned int capacity;
        int rc;

        (void)argv;
        if (argc != 1)
                return cmd_err(io, "DF", 0);
        rc = dsys_fsinfo(SYS_FSINFO_CAPACITY_SLOT, 0);
        if (rc <= 0)
                return cmd_err(io, "DF", 0);
        capacity = (unsigned int)rc;
        if (u_puts(io->out_fd, "FILESYSTEM MOUNT TOTAL USED FREE") != 0 ||
            u_crlf(io->out_fd) != 0)
                return 1;
        for (slot = 0U; slot < capacity; ++slot) {
                rc = dsys_fsinfo(slot, &info);
                if (rc < 0)
                        return cmd_err(io, "DF", 0);
                if (rc == 0)
                        continue;
                free_words = info.total_words >= info.used_words ?
                    info.total_words - info.used_words : 0UL;
                if (cmd_put_fsname(io->out_fd, info.provider) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_s6(io->out_fd, info.path) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, info.total_words) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, info.used_words) != 0 ||
                    u_putc(io->out_fd, ' ') != 0 ||
                    u_put_uint(io->out_fd, free_words) != 0 ||
                    u_crlf(io->out_fd) != 0)
                        return 1;
        }
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_FREE
/** @brief Print total, resident, process and MEMFS word accounting and any unaccounted remainder. */
static int
cmd_free(int argc, kword_t **argv, struct u_io *io)
{
        struct sys_meminfo m;
        kword_t accounted;
        (void)argc; (void)argv;
        if (dsys_meminfo(&m) != 0) return cmd_err(io, "FREE", 0);
        accounted = m.resident_words + m.process_words + m.memfs_used_words;
        if (u_puts(io->out_fd, "TOTAL ") != 0 || u_put_uint(io->out_fd, m.total_words) != 0 || u_crlf(io->out_fd) != 0 ||
            u_puts(io->out_fd, "RESIDENT ") != 0 || u_put_uint(io->out_fd, m.resident_words) != 0 || u_crlf(io->out_fd) != 0 ||
            u_puts(io->out_fd, "PROCESS ") != 0 || u_put_uint(io->out_fd, m.process_words) != 0 || u_crlf(io->out_fd) != 0 ||
            u_puts(io->out_fd, "MEMFS ") != 0 || u_put_uint(io->out_fd, m.memfs_used_words) != 0 || u_crlf(io->out_fd) != 0) return 1;
        if (m.total_words != 0 && m.total_words >= accounted) {
                if (u_puts(io->out_fd, "UNACCOUNTED ") != 0 || u_put_uint(io->out_fd, m.total_words - accounted) != 0 || u_crlf(io->out_fd) != 0) return 1;
        }
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_TTYOUT
/** @brief Query or change the output sink for a specified terminal. */
static int
cmd_ttyout(int argc, kword_t **argv, struct u_io *io)
{
        unsigned int tty;
        unsigned int sink;
        int rc;

        if ((argc != 2 && argc != 3) ||
            cmd_uint_arg(argv[1], &tty) != 0 || tty > SYS_TTY_ID_MAX)
                return cmd_err(io, "TTYOUT", 0);
        if (argc == 2) {
                rc = dsys_ttyctl(SYS_TTYCTL_GETOUT, tty, 0U);
                if (rc < 0)
                        return cmd_err(io, "TTYOUT", 0);
                return u_put_uint(io->out_fd, (unsigned int)rc) != 0 ||
                    u_crlf(io->out_fd) != 0;
        }
        if (u_s6_eq(argv[2], "NATIVE")) {
                sink = SYS_TTY_SINK_NATIVE;
        } else if (u_s6_eq(argv[2], "CTY")) {
                sink = SYS_TTY_SINK_CTY;
        } else if (u_s6_eq(argv[2], "DPY")) {
                sink = SYS_TTY_SINK_DPY;
        } else if (cmd_uint_arg(argv[2], &sink) != 0 ||
            sink > SYS_TTY_SINK_DPY) {
                return cmd_err(io, "TTYOUT", 0);
        }
        return dsys_ttyctl(SYS_TTYCTL_SETOUT, tty, sink) < 0 ?
            cmd_err(io, "TTYOUT", 0) : 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_HALT
/** @brief Request the kernel halt operation and propagate its result. */
static int
cmd_halt(int argc, kword_t **argv, struct u_io *io)
{
        (void)argc;
        (void)argv;
        (void)io;
        return dsys_halt() == 0 ? 0 : 1;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CLEAR
/** @brief Send form feed to the command's output descriptor. */
static int
cmd_clear(int argc, kword_t **argv, struct u_io *io)
{
        (void)argc;
        (void)argv;
        return u_putc(io->out_fd, 014) != 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DPYVIEW
#define DPYVIEW_MAX_WORDS 32256U

static kword_t dpyview_words[DPYVIEW_MAX_WORDS];

/** @brief Load a bounded native display program, submit it once to DPY0 and retain the descriptor until interruption. */
static int
cmd_dpyview(int argc, kword_t **argv, struct u_io *io)
{
        kword_t dpy_path[U_PATH_WORDS];
        unsigned int used;
        int fd;
        int dpy;
        int n;

        if (argc != 2)
                return cmd_err(io, "DPYVIEW", 0);
        fd = dsys_open(argv[1], SYS_O_RDONLY);
        if (fd < 0)
                return cmd_err(io, "DPYVIEW", argv[1]);

        used = 0U;
        while (used < DPYVIEW_MAX_WORDS) {
                n = dsys_read_words(fd, &dpyview_words[used],
                    DPYVIEW_MAX_WORDS - used);
                if (n < 0) {
                        (void)dsys_close(fd);
                        return cmd_err(io, "DPYVIEW", argv[1]);
                }
                if (n == 0)
                        break;
                used += (unsigned int)n;
        }
        if (used == DPYVIEW_MAX_WORDS) {
                kword_t extra;
                n = dsys_read_words(fd, &extra, 1U);
                if (n != 0) {
                        (void)dsys_close(fd);
                        return cmd_err(io, "DPYVIEW: TOO LARGE", argv[1]);
                }
        }
        (void)dsys_close(fd);
        if (used == 0U)
                return cmd_err(io, "DPYVIEW: EMPTY", argv[1]);

        if (u_s6_pack(dpy_path, U_PATH_WORDS, "/DEV/DPY0") != 0)
                return 1;
        dpy = dsys_open(dpy_path, SYS_O_WRONLY);
        if (dpy < 0)
                return cmd_err(io, "DPYVIEW: NO DPY", dpy_path);

        /* The kernel retains this native display program and replays it from
         * the DPY clock hook at 30 Hz.  Submit exactly once; repeatedly writing
         * the frame would reset/reallocate the active list and race its own
         * refresh.  Block in the controlling-terminal read path so cooked
         * Ctrl-C is translated into the normal foreground-group INT event.
         * Other input is ignored.  Closing DPY0 releases the persistent list. */
        n = dsys_write_words(dpy, dpyview_words, used);
        if (n != (int)used) {
                (void)dsys_close(dpy);
                return cmd_err(io, "DPYVIEW: WRITE", dpy_path);
        }
        if (dsys_isatty(io->in_fd) >= 0) {
                while (dsys_readchar(io->in_fd) >= 0)
                        ;
        } else {
                while (dsys_sleep(60U) == 0)
                        ;
        }
        (void)dsys_close(dpy);
        return 0;
}
#endif

#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MEMSTAT
/** @brief Print kernel word accounting and process and file-slot occupancy with buffered display output. */
static int
cmd_memstat(int argc, kword_t **argv, struct u_io *io)
{
        struct sys_meminfo m;
        int own_sink;
        int rc;
        (void)argc; (void)argv;
        if (dsys_meminfo(&m) != 0) return cmd_err(io, "MEMSTAT", 0);

        /* Normal terminal output otherwise traps once per character.  Use the
         * existing native S6REC sink when DSH has not already attached it for
         * redirection, reducing each MEMSTAT line to one WRITE_WORDS trap. */
        own_sink = u_text_sink_attach(io->out_fd) == 0;
        rc = 0;
#define FIELD(n,v) do { \
        if (u_puts(io->out_fd,(n)) != 0 || u_put_uint(io->out_fd,(v)) != 0 || \
            u_crlf(io->out_fd) != 0) { \
                rc = 1; \
                goto memstat_done; \
        } \
} while (0)
        FIELD("TOTAL ", m.total_words);
        FIELD("RESIDENT ", m.resident_words);
        FIELD("PROCESS-WORDS ", m.process_words);
        FIELD("MEMFS-USED ", m.memfs_used_words);
        FIELD("MEMFS-CAPACITY ", m.memfs_capacity_words);
        FIELD("PROC-SLOTS ", m.process_slots_used);
        FIELD("PROC-SLOTS-MAX ", m.process_slots_total);
        FIELD("FILE-SLOTS ", m.file_slots_used);
        FIELD("FILE-SLOTS-MAX ", m.file_slots_total);
#undef FIELD
memstat_done:
        if (own_sink && u_text_sink_detach() != 0)
                rc = 1;
        return rc;
}
#endif

int
CMD_PROGRAM_ENTRY(DAIMOS_CMD_TOKEN)(int argc, kword_t **argv,
    struct u_io *io)
{
        if (argc <= 0 || argv == 0 || io == 0) return 1;
#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_ECHO
        return cmd_echo(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CAT
        return cmd_cat(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_LS
        return cmd_ls(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MKDIR
        return cmd_mkdir(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_RM
        return cmd_rm(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_PWD
        return cmd_pwd(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_READLINK
        return cmd_readlink(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_REALPATH
        return cmd_realpath(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_STAT
        return cmd_stat(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_TOUCH
        return cmd_touch(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DATE
        return cmd_date(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_RMDIR
        return cmd_rmdir(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CP
        return cmd_cp(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CHMOD
        return cmd_chmod(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_INSTALL
        return cmd_install(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CHOWN
        return cmd_chown(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MKFS_DTFS
        return cmd_mkfs_dtfs(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_FSCK_DTFS
        return cmd_fsck_dtfs(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT
        return cmd_mount(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNT_DTFS
        return cmd_mount_dtfs(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_UNMOUNT
        return cmd_unmount(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MV
        return cmd_mv(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_HEXDUMP
        return cmd_hexdump(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_PS
        return cmd_ps(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DEVS
        return cmd_devs(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MODS
        return cmd_mods(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MOUNTS
        return cmd_mounts(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_FREE
        return cmd_free(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_MEMSTAT
        return cmd_memstat(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DF
        return cmd_df(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_TTYOUT
        return cmd_ttyout(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_HALT
        return cmd_halt(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CLEAR
        return cmd_clear(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_DPYVIEW
        return cmd_dpyview(argc, argv, io);
#elif DAIMOS_CMD_PROGRAM == CMD_PROGRAM_KILL
        return cmd_kill(argc, argv, io);
#else
        return cmd_err(io, "EXEC: BAD PROGRAM", argv[0]);
#endif
}
