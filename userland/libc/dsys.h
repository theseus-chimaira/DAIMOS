#ifndef DAIMOS_USER_DSYS_H
#define DAIMOS_USER_DSYS_H

#include "syscall.h"

/* Shared assembler veneers.  The C ABI supplies real arguments in AC1..AC4;
 * each veneer issues one direct monitor UUO instead of constructing a generic
 * five-argument __syscall call. */
int dsys_open(kword_t *p, unsigned int f);
int dsys_close(int fd);
int dsys_readchar(int fd);
int dsys_writechar(int fd, int ch);
int dsys_read_words(int fd, kword_t *b, unsigned int n);
int dsys_write_words(int fd, kword_t *b, unsigned int n);
int dsys_stat(kword_t *p, struct vfs_stat *s);
int dsys_dirread(int fd, struct vfs_dirent *e);
int dsys_mkdir(kword_t *p);
int dsys_unlink(kword_t *p);
int dsys_rename(kword_t *a, kword_t *b);
int dsys_truncate(kword_t *p, kword_t n);
int dsys_chmod(kword_t *p, unsigned int m);
int dsys_chown(kword_t *p, unsigned int uid, unsigned int gid);
int dsys_rmdir(kword_t *p);
int dsys_utime(kword_t *p, kword_t mtime);
int dsys_sleep(unsigned int ticks);
int dsys_dtfs_mount(kword_t *d, kword_t *p, unsigned int f);
/* Root-only: drop one poisoned DTFS FILE, or retire an unowned poisoned
 * noncritical DTFS mount only after authenticating a different, valid
 * physical replacement tape. This does NOT repair the damaged original. */
int dsys_dtfs_recover(unsigned int command, unsigned int fd_or_slot);
int dsys_unmount(kword_t *p);
int dsys_flock(int fd, unsigned int op);
int dsys_dup(int fd);
int dsys_dup2(int oldfd, int newfd);
kword_t dsys_seek(int fd, kword_t offset, unsigned int whence);
int dsys_symlink(kword_t *t, kword_t *p);
/* Return zero on success, or -1 on failure. */
int dsys_realpath(const kword_t *path, kword_t *target, unsigned int capacity);
/* Return counted SIXBIT target words, or -1 on failure. */
int dsys_readlink(const kword_t *path, kword_t *target,
    unsigned int capacity);
int dsys_nice(int n);
int dsys_run(struct sys_run *args);
int dsys_wait(unsigned int selector, kword_t *status, unsigned int flags);
int dsys_getpid(void);
int dsys_procctl(unsigned int op, unsigned int arg);
int dsys_rtctl(unsigned int command);
int dsys_logctl(unsigned int op, kword_t arg, kword_t *buf);
#define dsys_isatty(fd) \
        dsys_procctl(SYS_PROCCTL_ISATTY, (unsigned int)(fd))
#define dsys_umask(mask) \
        dsys_procctl(SYS_PROCCTL_UMASK, (unsigned int)(mask))
kword_t dsys_pipe(void);
int dsys_mkfifo(kword_t *p, unsigned int mode);
/* Common V1/V2 layout; V2 closes the selected descriptors only on commit. */
int dsys_exec(struct sys_exec_args *args);
kword_t dsys_gettime(void);
int dsys_settime(kword_t value);
int dsys_dtc_read_block(unsigned int unit, unsigned int block, kword_t *buf);
int dsys_dtc_write_block(unsigned int unit, unsigned int block, kword_t *buf);
int dsys_d6fs_mount(kword_t *handoff, kword_t *path, unsigned int flags);
int dsys_d6fs_read_block(kword_t block, kword_t *buf);
int dsys_memfs_mount(kword_t *path, unsigned int words, unsigned int flags);
int dsys_storagectl(unsigned int mask);
int dsys_ttyctl(unsigned int op, unsigned int tty, unsigned int sink);
int dsys_fsinfo(unsigned int slot, struct sys_fsinfo *info);
kword_t dsys_brk(kword_t address);
int dsys_chdir(kword_t *p);
int dsys_getcwd(kword_t *p, unsigned int n);
int dsys_procinfo(unsigned int s, struct sys_procinfo *p);
int dsys_meminfo(struct sys_meminfo *p);
int dsys_exit(int rc);
int dsys_halt(void);

#endif
