# KCORE measured baseline V1 (2026-12-10)

Source HEAD DAIMOS 3073b1214d36b6e94494a00d3f56039e3e124c7d,
working tree (not a clean release). Kernel source code unchanged from
HEAD; existing kernel documentation and boot Makefile edits retained.
Boot Makefile edits concern userspace packaging and an unused-in-disk
DTFS output, not the fixed link. Combined diff of system/kernel and
system/boot/pdp6/Makefile SHA256:
d484092d77ac9b873db4e4d1b9c28d0c38ba26a7f5574d3cb4fa76e0ff1895e3.
Other repo HEADs: testkit 647d356, pdp10-doc 19d4f2c, daimos-tools
ec8cf0c, das 810ac11, pdp10-gcc d959effe, kcc 7ce790f,
pdp10-testkit c7ae839f, sims 7211d5a. Existing dirty trees preserved.

## Fresh linked results, decimal words (addresses octal)

| CPU/compiler/profile | init end | end | init span | BSS | fixed span | required saving |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| PDP-6 GCC lowmem disk | 026133 | 026551 | 11305 | 270 | 11575 | 3434 |
| PDP-6 GCC full auto | 026133 | 026551 | 11305 | 270 | 11575 | 3434 |
| KA10 GCC lowmem disk | 026152 | 026571 | 11320 | 271 | 11591 | 3450 |
| KA10 KCC lowmem disk | 026443 | 027062 | 11505 | 271 | 11776 | 3635 |

All links succeeded; every strict 8K check fails. Maximum passing
end=017777, span=8141 (end minus base 062). Required saving=end-017777.
GCC KA10 differs from GCC PDP-6 by 16 words. KA10 KCC differs by 185
words from KA10 GCC; this is compiler cost, not machine overhead.
Full/lowmem PDP-6 fixed DXR identical. No new runtime tests performed.

| Configured image (PDP-6 GCC) | KCORE+MRES | PERMANENT_LAST (oct) | MULTI_LAST (oct) |
| --- | ---: | --- | --- |
| Lowmem disk | 18667 | 044434 | 044475 |
| Full auto | 24802 | 060423 | 060464 |

Both existing 16K reports fail; these are configured package totals,
not actual simultaneously installed physical memory. Aggregate size is
not the primary campaign metric. Do not equate reported configured
package cost with boot or runtime allocation peaks.

## Reproduction

Use the actual assigned worktree, not a shared build directory:

```sh
export TMPDIR="${TMPDIR:-$HOME/tmp}"
mkdir -p "$TMPDIR"
export PATH="$PDP10_PREFIX/bin:$PATH"
b=$(mktemp -d "$TMPDIR/kcore-agent-candidate-v1.XXXXXX")
make -C system/boot/pdp6 BUILD="$b" DAIMOS_MACHINE=pdp6 \
    BOOT_PROFILE=lowmem COMPILER=gcc BOOT=dsk ROOT=disk kcore-32k-gate
make -C system/boot/pdp6 BUILD="$b" DAIMOS_MACHINE=pdp6 \
    BOOT_PROFILE=lowmem COMPILER=gcc BOOT=dsk ROOT=disk permanent-size
```

Repeat with new BUILD for DAIMOS_MACHINE=ka10 COMPILER=gcc, and for
COMPILER=kcc build the absolute `$b/kcore.map` target then run
`sh system/boot/pdp6/image/check-kcore-32k-v1.sh "$b/kcore.map"`.
The named make gate currently requires GCC; do not bypass the end check
for KCC or change the limit. Test both CPUs and compiler paths; use
matched profiles and separate directories. Repeat full/auto and tape
when changes can affect profile dependency/placement. Default flags
RAW PURE/mode3 OFF. Existing FAIL is expected until target reached,
not an excuse to suppress link/build errors. `p10fold -m 2` already
used for normal KCORE assembly fold plan. Build and map determine actual
objects; `tools/host/kcore-size-audit-v1.sh` is a partial historical
object census, not the full linker graph.

## Largest actual fixed-link input objects (GCC PDP-6)

Pre-fold TEXT/DATA/BSS counts, extracted from the actual dlink command
and pdp10-objdump, NOT guaranteed independent savings. All inputs sum
11650; linked span is 11575. No claim that difference is entirely fold
savings (libgcc/layout also affect link).

| Object | TEXT | DATA | BSS | Total |
| --- | ---: | ---: | ---: | ---: |
| proc_pdp6 | 3316 | 3 | 4 | 3323 |
| vfs | 1130 | 27 | 128 | 1285 |
| file_runtime | 1282 | 0 | 0 | 1282 |
| syscall_dispatch_pdp6 | 952 | 0 | 0 | 952 |
| mm | 863 | 1 | 6 | 870 |
| vm_backend_pdp6 | 671 | 0 | 0 | 671 |
| proc_swap | 581 | 0 | 5 | 586 |
| exec | 577 | 0 | 0 | 577 |
| pipe | 338 | 0 | 1 | 339 |
| fs_mres | 275 | 6 | 5 | 286 |
| proc_run | 265 | 0 | 0 | 265 |
| file | 177 | 0 | 0 | 177 |
| syscall_info | 173 | 0 | 0 | 173 |
| proc | 136 | 0 | 33 | 169 |
| kcore_pi_pdp6 | 136 | 0 | 18 | 154 |
| bcache_pdp6 | 104 | 0 | 2 | 106 |
| mach_user_pdp6 | 103 | 2 | 0 | 105 |
| device_state | 5 | 0 | 63 | 68 |
| d6block_v1458 | 58 | 0 | 0 | 58 |
| d6block_fixed_v1458 | 53 | 0 | 0 | 53 |
| other fixed inputs (combined) | 117 | 0 | 5 | 122 |

`exec.dobj` comes from exec_lowmem_pdp6.s plus exec_load.s, NOT the
staged PURE exec_image_common_v1386.s. `proc_swap.dobj` combines
VM swap C, generated resident split, backing and storage map;
proc_swap_mres_v481 is the existing separate MRES. `monitorfs_runtime`
is now a 9-word gateway, not the old 1000-word fixed implementation;
`pclk_gateway` is 5 words and `backstore_entry_v484` is 9 words.
Actual sources: system/kernel/Makefile and arch source map; outer boot
Makefile applies final object selection. Do not repeat old extraction.

## Local evidence and fingerprints

Under `$HOME/tmp`:

- `kcore-agent-baseline-20261210-v1.q6JwJx`: PDP-6 GCC lowmem,
  build.log, permanent.log, kcore.map, kcore.dxr, kcore.fold.
- `kcore-agent-full-auto-20261210-v1.z7jneo`: PDP-6 GCC full.
- `kcore-agent-ka10-20261210-v1.S1JX5K`: KA10 GCC lowmem.
- `kcore-agent-ka10-kcc-20261210-v1.Eh76TD`: KA10 KCC lowmem.

DXR SHA256 in above order (first two identical):

    07c224a10233e804321a1335b6d8134bacc45a104e330190dd3f2e7730a898a0
    07c224a10233e804321a1335b6d8134bacc45a104e330190dd3f2e7730a898a0
    334ff6d0260a04d58eaa483b2aa4b8d0ad1437715564ad06c9e93e47980b75df
    ec01ecdc80896840808aa5207a5e7c54619d0d399a173261ad674a25a02f12ff

Tools (SHA256): GCC driver fdd5bd63186db75aff544361f0984187d11db398b504cba77fe3edfe636ff39d;
cc1 28d140aa2dc31ca4be15a69cc1a7c4abe1c4915752b0996639436687ed2803f4;
PDP6 libgcc 2b04b3b2dd19b46ce6565d5ab870744f664f85793f5e9007eca7258ab9ceda6a;
DAS 3dad6b08cb539528d8b620d9eeb6b3c6e0360aa6e2eb5877f97164fa24730d87;
DLINK 89bf9d4e4e5acea3921642707c69a092f3717268061e0c77e24571aba310c302;
p10fold 14ce0881f5b67ae560bc898100b6f12d81fff17bf5d4620cda4f2589856ed929;
KCC 200f6bff1112e9f0758c176aab97a47f712870fd003722c7291481a4a9629050;
SIMH pdp6 17c73389d9d30ae64baa996fc8c86810f99e7b1cbe72710030e6d5a26a2ac5a3.

Remeasure if any fingerprint changes. These are local temporary evidence
paths, not permanent archival artifacts or proof of guest correctness.
