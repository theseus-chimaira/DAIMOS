/*
 * DTFS directory-cache metadata and word-transfer helpers for the native
 * tape provider.
 */

#include "dtfs.h"
#include "dtfs_media.h"
#include "fs_mres.h"
#include "syscall.h"


/* One directory and one transfer block are shared by every DTFS mount.
 * On the PDP-6 the directory cache is allocated from managed kernel memory
 * after MRES packing, so 128 cache words do not consume scarce permanent
 * low-core address space. */
kword_t *dtfs_dir;
#define dtfs_block fs_block_workspace
unsigned int dtfs_cache_mount;
/* DTFS/TSFS share the MM-backed per-mount media table. KINIT publishes the
 * pointer before either provider mounts a filesystem. Low half carries the
 * unit and transaction flags and high half carries UID9,GID9. No static four-slot array
 * is retained in the optional DTFS MRES package. */
extern kword_t dtfs_media_base;
#define DTFS_MEDIA_WORDS ((kword_t *)(unsigned long)dtfs_media_base)

extern int dtfs_is_root(vnode_t node);
extern int dtfs_is_file(vnode_t node);

extern unsigned int dtfs_owner(unsigned int base, unsigned int index);
extern void dtfs_set_owner(unsigned int base, unsigned int index,
    unsigned int owner);

int dtfs_chain_walk(unsigned int unit, unsigned int slot,
    unsigned int off, kword_t *buf, unsigned int nwords,
    int writing);


/*
 * Extract the physical unit from the media word for the caller's validated
 * mount.
 */
unsigned int
dtfs_unit(vnode_t node)
{
        return DTFS_MEDIA_WORDS[VFS_MOUNT_ID(node) - 1U] &
            DTFS_MEDIA_UNIT_MASK;
}

extern int dtfs_load(vnode_t node);
extern void dtfs_patch_media(unsigned int mount, unsigned int media);

/* Write the cached directory block to the physical tape unit. */
int
dtfs_commit(vnode_t node)
{
        unsigned int media;

        media = DTFS_MEDIA_WORDS[VFS_MOUNT_ID(node) - 1U];
        return dtfs_dtc_write(media & DTFS_MEDIA_UNIT_MASK,
            DTFS_DIR_BLOCK, dtfs_dir);

}

extern int dtfs_native_scan_slot(const struct vfs_name *name,
    unsigned int *slotp);

extern void dtfs_set_name(unsigned int slot, const struct vfs_name *name);

extern void dtfs_clear_slot(unsigned int slot);
extern void dtfs_set_last_words(unsigned int slot, unsigned int words);
extern void dtfs_set_exec(unsigned int slot, int executable);


/* These are pure on-media field operations.  Keep them as expressions so the
 * PDP-10 compiler emits LDB/shift-OR sequences at the use site rather than
 * paying a subroutine call for each block header. */
#define DTFS_HDR_NEXT(h) \
    ((unsigned int)(((h) >> DTFS_NEXT_SHIFT) & DTFS_BLOCKNO_MASK))
#define DTFS_HEADER(next, first, count) \
    (((kword_t)(next) << DTFS_NEXT_SHIFT) | \
    ((kword_t)(first) << DTFS_FIRST_SHIFT) | (kword_t)(count))


extern unsigned int dtfs_block_info(vnode_t node, unsigned int slot,
    unsigned int *firstp);

extern unsigned int dtfs_size_words(vnode_t node, unsigned int slot);

extern int dtfs_resize(vnode_t node, unsigned int words);

/* dtfs_mount_unit is implemented compactly in dtfs_runtime.s. */

extern int dtfs_lookup(vnode_t dir, const struct vfs_name *name,
    vnode_t *nodep);

extern int dtfs_readdir(vnode_t dir, unsigned int off,
    struct vfs_dirent *ent);

extern void dtfs_stat_owner(vnode_t node, struct vfs_stat *st);

/*
 * Load the directory and report root or occupied file metadata, including
 * provider ownership.
 */
int
dtfs_stat(vnode_t node, struct vfs_stat *st)
{
        unsigned int slot;
        unsigned int words;

        if (st == 0 || dtfs_load(node) != 0)
                return -1;
        if (dtfs_is_root(node)) {
                st->type = VFS_TYPE_DIR;
                st->mode = 0777U;
                st->reserved = 0;
                st->size_words = 0;
                dtfs_stat_owner(node, st);
                return 0;
        }
        if (!dtfs_is_file(node))
                return -1;
        slot = VFS_INDEX(node);
        if (slot >= DTFS_FILE_SLOTS ||
            dtfs_dir[DTFS_NAME_BASE + slot * 2U] == 0UL)
                return -1;
        words = dtfs_size_words(node, slot);
        st->type = VFS_TYPE_REG;
        st->mode = 0666U | ((dtfs_dir[slot] & 1UL) != 0 ? 0111U : 0U);
        st->size_words = words;
        st->reserved = 0;
        dtfs_stat_owner(node, st);
        return 0;
}

extern int dtfs_parent(vnode_t node, vnode_t *parentp);


/* dtfs_create is implemented compactly in dtfs_runtime.s. */

/* dtfs_unlink is implemented compactly in dtfs_runtime.s. */

/* dtfs_rename is implemented compactly in dtfs_runtime.s. */

int
dtfs_truncate(vnode_t node, unsigned int words)
{
        return dtfs_resize(node, words);
}

extern int dtfs_chmod(vnode_t node, unsigned int mode);


/*
 * Validate the file and buffer, load its directory, extend writes as needed
 * and walk the tape block chain.
 */
static int
dtfs_transfer_words(vnode_t node, unsigned int off, kword_t *buf,
    unsigned int nwords, int writing)
{
        unsigned int size;
        unsigned int need;
        unsigned int slot;

        if (!dtfs_is_file(node) || buf == 0 || dtfs_load(node) != 0)
                return -1;
        slot = VFS_INDEX(node);
        if (!writing) {
                if (nwords == 0U)
                        return 0;
        } else {
                size = dtfs_size_words(node, slot);
                need = off + nwords;
                /* Valid DTFS sizes are positive; a negative need is larger. */
                if (((long)need < 0L || (long)need > (long)size) &&
                    dtfs_resize(node, need) != 0)
                        return -1;
        }
        return dtfs_chain_walk(dtfs_unit(node), slot, off, buf,
            nwords, writing);
}

/* Read a word range through the shared DTFS chain transfer. */
int
dtfs_read_words(vnode_t node, unsigned int off, kword_t *buf,
    unsigned int nwords)
{
        return dtfs_transfer_words(node, off, buf, nwords, 0);
}

/*
 * Write a word range through the shared DTFS chain transfer, extending the
 * file if required.
 */
int
dtfs_write_words(vnode_t node, unsigned int off,
    const kword_t *buf, unsigned int nwords)
{
        return dtfs_transfer_words(node, off, (kword_t *)buf,
            nwords, 1);
}

extern int dtfs_sync(vnode_t node);
