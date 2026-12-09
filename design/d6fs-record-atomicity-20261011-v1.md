# D6FS append commit: format and recovery decision (2026-10-11, v1)

## Constraints verified in source

- D6FS V2 explicitly excludes data/metadata journaling, checksums, and
  continuation FCBs (`pdp10-doc/KERNEL/D6FS.MD`, sections 2, 17, 24).
- V2 section 17 requires allocation, complete data writes, allocation-map
  publication, then FCB extent/size publication. Present source contradicts
  this: `d6fs_provider_write_words` invokes `d6fs_provider_resize_fcb`,
  whose `d6fs_resize_publish` calls `d6fs_reader_put_fcb`, before
  `d6fs_reader_write_words` writes the payload.
- FCBs have seven inline extents; writes use a single shared 128-word transfer
  workspace and synchronous block I/O. The A/B superblock records filesystem
  CLEAN/DIRTY state, not a file transaction. `d6fsck` rebuilds free-map and
  summaries and can reclaim uniquely owned orphan FCBs, but has no record
  commit journal or record checksum.

## Two separate engineering tasks

1. **Correct D6FS V2 ordered growth**: stage/initialize data and allocations
   before publishing a new readable FCB size, preserving the prior FCB on
   detected errors. Add simulated power cuts at allocation, data, map and
   FCB transitions. This restores the documented V2 ordering but does **not**
   make appends fully crash-atomic (including writes inside existing blocks).
The HISTFILE-specific transaction proposal and its acceptance gates are
consolidated in TODO_USERSPACE.MD. The generic D6FS ordered-growth repair above
is a separate filesystem task.

**Status:** design investigation complete; no protocol selected, no crash-
atomicity claim, no disk format or kernel mutation in this change.
