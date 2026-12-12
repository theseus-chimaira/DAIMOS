# KCORE worker setup V1 (2026-12-10)

Historical qualification only. The current native worker configuration
and dispatcher are described in KCORE-WORKERS-V2.MD.

Use the local DevSpace DAIMOS workspace as coordinator. Keep worker
source snapshots, host toolchains, build output and emulator media
independent. Never overwrite an existing checkout, change a shared
prefix or assume that a previous test qualifies another source revision.

## Basilisk: 192.168.178.90

SSH port 22, user theseus; verified existing host key and public-key
login. Linux x86_64, glibc, eight logical CPUs, about 16 GB RAM.

Source snapshot: `$HOME/git/kcore-worker-20261210-v1` (nine sibling
repositories, detached commits recorded in SOURCE-MANIFEST-V1.txt).
DAIMOS 3073b1214d36b6e94494a00d3f56039e3e124c7d; testkit
1b35df086670857877896b6d93c2ae0895d25941. Original checkouts untouched.
Only committed snapshots transferred; refresh explicitly for candidates.

Preferred prefix: `$HOME/cross-kcore-glibc-20261210-v1`. Fresh native
build of DAS, bootstrap host tools, KCC, GCC, target runtime archives,
and DAIMOS-owned host tools/target libc. SIMH PDP-6 and KA10 built from
sims 7211d5a using existing STATIC=1 headless SDL2 build path with the
native system C compiler; both smoke-tested. Other host components use
the existing build scripts (GCC host compiler explicitly gcc-14; some
Makefiles select cc). ELF loader and static linkage verified. The older
`cross-kcore-20261210-v1` prefix is retained, not preferred. musl package
was installed during earlier binary-copy experiment and remains present.

Build sequence for a NEW writable prefix with matched source snapshots:

```sh
export TMPDIR="${TMPDIR:-$HOME/tmp}"
export PDP10_PREFIX="$HOME/cross-kcore-glibc-20261210-v1"
export PDP10_INSTALL_PRIV=never JOBS=6 CC=gcc-14
export PATH="$PDP10_PREFIX/bin:$PATH"
root="$HOME/git/kcore-worker-20261210-v1"
# On a new prefix only; the bootstrap precedes DAS's SIXMD validation.
sh "$root/daimos-tools/build.sh" --bootstrap
sh "$root/das/build.sh"
sh "$root/kcc/build.sh" --host-only
MAKEFLAGS=-j6 sh "$root/pdp10-gcc/build.sh"
sh "$root/kcc/build.sh"
sh "$root/DAIMOS/build.sh"
STATIC=1 CC=cc sh "$root/sims/build.sh" pdp6 pdp10-ka
```

Use the already-built prefix for jobs, not the rebuild sequence. Run
the commands in KCORE-AGENT-BASELINE-V1.MD with worker-local paths and
distinct mktemp build directories. Supply DAIMOS_REPO explicitly to
testkit. Do not send API credentials, SSH keys, or browser profiles to
workers. Begin with one emulator job per worker; scale only after
checking CPU/RAM, media independence, and simulator port isolation.
No worker scheduler or automatic dispatch implemented yet.

Qualification: fresh GCC lowmem disk links on both CPUs and the KA10
KCC lowmem disk link are byte-for-byte equal to the coordinator reference
(PDP-6 GCC endpoint 026551; KA10 GCC 026571; KA10 KCC 027062, octal).
PDP-6 libgcc.a SHA256 is also identical. Primary compiler selection v326
(12 actual compilations), static libgcc v102, provider lock native v327
PASS. Both 8K endpoints remain above target. No full guest/OS regression
or throughput qualification yet. Evidence under Basilisk HOME/tmp:
`kcore-glibc-toolchain-v1.bincmc`, `kcore-glibc-pdp6-v1.UoAW9B`,
`kcore-glibc-ka10-v1.KyKmMP`, `kcore-glibc-ka10-kcc-v1.WeoLzh`,
`kcore-worker-sims-v1.HevKvD`.

## Android: 192.168.178.200

Port 8022 responds; ports 22 and 1022 refused. SSH host key is not
previously trusted; observed ED25519 fingerprint
SHA256:N6Ta3NQBGddenZNW/7p84pQh5HNJXEyPximkaaKIR6w.
First-contact public-key-only login as theseus rejected. Temporary
known-hosts file removed; normal known_hosts unchanged. Verify host
fingerprint and obtain correct username/authorized public key before
transferring source. No passwords, credential guessing or key forwarding.
No installation or source transfer performed on Android.

Android's native Termux libc is Bionic, not glibc. For the requested
glibc build, use a verified existing Debian/other glibc userspace (e.g.
proot-distro) with native CPU architecture. Check actual uname, host
compiler, available RAM/storage, package prerequisites and simulator
capabilities before building. Do not copy x86_64 ELF files to ARM.
Repeat the native build and byte-identical link/test checks using its
own private prefix. Do not mark the host ready until these pass.
