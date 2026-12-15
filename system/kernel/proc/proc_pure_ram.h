/**
 * @file proc_pure_ram.h
 * @brief Experimental zero-copy swapless PURE image transactions.
 *
 * Not linked into KCORE. All calls require lifecycle exclusion and a
 * PROC_TRANSITION-held process with immutable executable backing.
 * The only inactive descriptor is the existing MM_TYPE_PACKED_PROCESS
 * extent, with its slot owner and exact raw suffix length. Drop rebases
 * the original physical descriptor without copying or allocating RAM.
 */
#ifndef DAIMOS_PROC_PURE_RAM_H
#define DAIMOS_PROC_PURE_RAM_H

#include "proc.h"

typedef int (*proc_pure_ram_reload)(kword_t backing,
    kword_t base, kword_t uarea);

/* PI-excluded exact single-owner proof. Base zero discovers an owner;
 * nonzero requires the original base. Zero return means uncertainty.
 */
kword_t proc_pure_owner(unsigned int slot, unsigned int type,
    kword_t base, kword_t words, unsigned int pins);

/* Shared lifecycle, backing admission and APR geometry preflight.
 * Caller owns TRANSITION; no MM allocation or provider I/O. */
int proc_pure_prepare(unsigned int slot, unsigned int action,
    struct proc **pp, kword_t *backingp, kword_t *wordsp, kword_t *skipp);

int proc_pure_ram_drop(unsigned int slot);
int proc_pure_ram_restore_direct(unsigned int slot,
    proc_pure_ram_reload reload);
int proc_pure_ram_discard(unsigned int slot);

#endif
