; Refuse a second published DTFS mount on the same physical unit.
; AC1=unit. Existing serialized provider lease held.
        .text
        .globl dtfs_durable_mount_exclusive
        .globl vfs_mount_root_base
        .globl dtfs_media_base
        .globl vfs_mount_limit

; Under the serialized provider lease, reject an invalid unit or a second
; published DTFS owner on that unit.
dtfs_durable_mount_exclusive:
        jumpl   1,dtfs_mount_owner_conflict
        caile   1,7
        jrst    dtfs_mount_owner_conflict
        move    3,vfs_mount_root_base
        jumpe   3,dtfs_mount_owner_conflict
        move    4,dtfs_media_base
        jumpe   4,dtfs_mount_owner_conflict
        move    5,vfs_mount_limit
        jumple  5,dtfs_mount_owner_conflict
dtfs_mount_owner_next:
        move    6,(3)
        lsh     6,-036                 ; published vnode provider
        caie    6,5                     ; DTFS only
        jrst    dtfs_mount_owner_skip
        move    6,(4)
        move    7,6
        andi    7,7                     ; physical Type-551 unit
        came    7,1
        jrst    dtfs_mount_owner_skip
        jrst    dtfs_mount_owner_conflict
dtfs_mount_owner_skip:
        aoj     3,
        aoj     4,
        sojg    5,dtfs_mount_owner_next
        setz    1,
        popj    17,
dtfs_mount_owner_conflict:
        seto    1,
        popj    17,
