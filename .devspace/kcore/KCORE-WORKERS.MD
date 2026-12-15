# KCORE native workers V2 (2026-12-10)

Use Charybdis as the coordinator through DevSpace. Read AGENTS.md and
the KCORE contract before optimization. Worker jobs use existing make
targets and testkit regressions; they do not execute external agent output.

## Native installation

Both hosts have the same committed source snapshot in
`$HOME/git/p10-native-worker-20261210-v3`. The 14-repository manifest
is `SOURCE-MANIFEST-V3.txt` in that directory. Existing Git object
stores were reused via detached worktrees; only missing Git objects
and absent repositories were transferred. Original checkouts and their
local changes are preserved. No uncommitted coordinator sources were
included. The installed prefix is `$HOME/cross-native-20261210-v3`.

- Basilisk: 192.168.178.90, theseus, port 22, x86_64 glibc. Six build
  jobs during installation, four in dispatcher jobs. Prior native
  glibc prefix retained. The redundant musl prefix and added musl
  package have been removed. SDL2, SDL2_image and PCRE2 development
  dependencies installed (43 new packages, 28 dependency upgrades).
- Android: 192.168.178.200, u0_a196, port 8022, native AArch64 Bionic,
  clang, two build jobs to limit memory pressure. Prior HOME/cross
  retained. The unnecessary Debian PRoot container, image and added
  packages were removed. No guest userspace or CPU emulation needed.

Use the existing repository build.sh entry points. Bootstrap order:
daimos-tools --bootstrap, DAS, KCC --host-only, PDP-10 GCC, full KCC,
DAIMOS. Then build SIMS, pdp6, KLH10, KX10, TS10, pdp10-js, and the
documentation/testkit snapshots. No new target runtime implementation.
Set TMPDIR=HOME/tmp, PDP10_INSTALL_PRIV=never, PDP10_PREFIX to the
new prefix, and prepend its bin directory to PATH. For GCC explicitly
set PREFIX=PDP10_PREFIX: Termux otherwise provides its system PREFIX.
The initial Android GCC run was cancelled before publishing to the
system prefix, and rebuilt using the correct explicit destination.
Basilisk SIMS uses the existing glibc headless static SDL2 build;
Android uses native Termux SDL and other installed dependencies.

## Qualification and evidence

Basilisk: all repository build stages passed. Primary compiler v326,
static libgcc v102 and native provider lock v327 passed. Both PDP-6
and KA10 SIMH start and quit normally. All three KCORE DXRs match the
original reference hashes in KCORE-AGENT-BASELINE.MD. The exclusive
endpoints remain 026551 (PDP-6 GCC), 026571 (KA10 GCC) and 027062
(KA10 KCC). They fail the strict 8K gate; link success is not a size
acceptance result. No full guest/OS regression claim.

Android: bootstrap, DAS, GCC, full KCC and DAIMOS installation passed.
GCC and cc1 are native AArch64 Bionic ELF executables. PDP-6 libgcc.a
matches Basilisk (SHA256 2b04b3b2dd19b46ce6565d5ab870744f664f85793f5e9007eca7258ab9ceda6a).
All three lowmem disk links (PDP-6 GCC, KA10 GCC and KA10 KCC) match
the original reference DXRs. Primary compiler v326, static libgcc v102
and native provider lock v327 passed. All eleven SIMH executables were
rebuilt natively, passed internal register checks and were installed.
The original PDP-6 emulator, KX10, TS10, PDP10-JS and source snapshot
installations passed. KLH10 initially failed because the configure
defaults omit Android's shared-memory library. Rebuild the three models
with make LIBS=-landroid-shmem NETLIBS='-lpcap -landroid-shmem', as
documented in HOST-EMULATORS-TERMUX-20261127-V1.MD.
The corrected KL, KS and KS-ITS builds and installation all passed.
Both hosts have 106 bin entries in the new prefix. PDP-6 and KA10
SIMH start/quit smoke tests passed on both hosts.

Coordinator evidence: `$HOME/tmp/p10-native-rebuild-v3.wsYqeH`.
Basilisk build logs: `$HOME/tmp/p10-native-build-v3.60U9vy`.
Android initial logs: `$HOME/tmp/p10-native-build-v3.QWLYE5`;
corrected invocation logs: `$HOME/tmp/p10-native-build-v3.5fKJS3`.
These are local evidence directories, not permanent archival artifacts.

## Dispatcher

`.devspace/kcore/worker-dispatch.py` queues fixed jobs and
assigns at most one active job per selected host. The remote job entry
point is `worker-job.sh`. Jobs use their own mktemp directories;
existing testkit scripts provide regression checks. Build and gate
results remain distinct. All job logs and a JSON result list are saved
under the coordinator's TMPDIR. No automatic retries or paid services.
An unreachable/timed-out worker stops taking jobs; unassigned jobs
remain visible as failures. Explicitly select only qualified workers.

The Android host key is the previously verified ED25519 fingerprint
SHA256:N6Ta3NQBGddenZNW/7p84pQh5HNJXEyPximkaaKIR6w, stored in the
coordinator's `$HOME/.devspace/known-hosts-kcore-workers-v1` (public
host key, not an authentication secret). Strict host-key checking,
batch login and no agent forwarding are used. Basilisk uses its
existing known-hosts entry. Do not copy LLM credentials to workers.

From the coordinator checkout:

```sh
python3 .devspace/kcore/worker-dispatch.py \
  --hosts basilisk --jobs provider-lock pdp6-gcc
```

Select `--hosts basilisk android` for qualified build workloads and
queue multiple jobs. Supported names: pdp6-gcc, ka10-gcc, ka10-kcc,
primary-compiler, provider-lock, static-libgcc. The dispatcher supports this fixed
committed baseline only; candidate deployment, other test suites and
multi-slot emulator throughput remain separate future qualifications. The remote build and test paths must match
the pinned source manifest, including historical filenames.

Offline queue tests: `daimos-testkit/tests/host/kcore-worker-dispatch.py`
(three PASS). Actual single-host dispatch of provider-lock and pdp6-gcc
passed, with the expected KCORE size failure separately reported.
Evidence: `$HOME/tmp/kcore-dispatch-v1.d_mfwx89`. Actual two-host
dispatch of pdp6-gcc twice, ka10-gcc, ka10-kcc and primary-compiler
passed all five jobs. The first two were assigned to different hosts
and reproduced identical DXRs; Basilisk consumed the remaining queue.
Evidence: `$HOME/tmp/kcore-dispatch-v1.jhyymem6`. The Android job ran
concurrently with its simulator build, so elapsed times are not a fair
throughput comparison. The parallel provider-lock regression passed on
both hosts; evidence `$HOME/tmp/kcore-dispatch-v1.nwjus9c1`. The Android
KA10 links, compiler selection and static-libgcc dispatcher jobs also
passed; evidence `$HOME/tmp/kcore-dispatch-v1.m9ygt27t`.
