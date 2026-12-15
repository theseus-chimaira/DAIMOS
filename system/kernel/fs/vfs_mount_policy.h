/* Staged three-bitmap reference policy; the resident implementation is the
 * single-word 26-bit RO bitmap plus two five-bit owner IDs in fs/vfs.s. */
#ifndef DAIMON_VFS_MOUNT_POLICY_H
#define DAIMON_VFS_MOUNT_POLICY_H

#include "kcore.h"

#define VFS_POLICY_MAX_MOUNTS 26U
#define VFS_POLICY_RDONLY 1U
#define VFS_POLICY_SWAP 2U
#define VFS_POLICY_LOGSTORE 4U

/* Three 36-bit maps, one bit per slot and property. */
struct vfs_mount_policy {
        kword_t readonly;
        kword_t swap;
        kword_t logstore;
        unsigned int capacity;
};

int vfs_policy_init(struct vfs_mount_policy *p,
    unsigned int capacity);
int vfs_policy_get(const struct vfs_mount_policy *p,
    unsigned int slot, unsigned int *flagsp);
int vfs_policy_reserve(struct vfs_mount_policy *p,
    unsigned int slot, unsigned int flags);
int vfs_policy_release(struct vfs_mount_policy *p,
    unsigned int slot, unsigned int flags);
int vfs_policy_toggle_readonly(struct vfs_mount_policy *p,
    unsigned int slot);
int vfs_policy_clear(struct vfs_mount_policy *p,
    unsigned int slot);

#endif
