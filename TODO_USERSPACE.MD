# DAIMOS USERSPACE TODO - release 0.9 (2026-12-09, V14)

Single owner of open userspace implementation, optimization and acceptance
work. This roadmap supersedes the former userspace P5/P7 scheduling in
TODO.MD. Kernel, filesystem-provider and hardware work
remains in TODO.MD, kcore-todo.md and SIZEOPT.MD. Test code belongs in
daimos-testkit; completed evidence belongs in PROJECT-STATE.MD and
pdp10-doc; manuals remain in the DAIMOS source tree.

## Working order and rules

1. Optimize and qualify DSH until the image and runtime limits pass.
2. Finish small native tools one at a time.
3. Finish the editor and TERMCAP.
4. Finish DAS optimization and its native toolchain dependencies.
5. Optimize and port KCC as one native compiler with internal overlays;
   finish native self-hosting.
6. Implement or finish the larger tools.
7. Implement the separate UUCP package, including mailing.
8. Complete native installation and maintenance tools.
9. Release DAIMOS 0.9 with rudimentary KA10 support.

Phase 1 is the active userspace task. Do not start phase 2 until the
DSH image/runtime and corresponding acceptance gates are met. Preserve
this order; prerequisites and actual compiler/assembler/kernel defects
take precedence over feature or size work. If a dependency would change
the order, explain it and ask before extending scope.

During phase 2, and for individual programs in later phases, work on
exactly ONE program at a time: inspect the present source, manuals and
accepted tests; discuss missing functionality and interfaces with the
user; implement the agreed functionality, optimize, test, and report
the result before moving to the next program. Ask when behavior, policy,
scope or a design decision is unclear; do not silently invent contracts.
Agree the next tool and its scope with the user before starting it.
Before implementing a potential verification scheme, ask whether the
existing Policy mechanism can do the job. No bulk ports, parallel
implementation of different tools or feature creep. Actual defects in
shared libraries/toolchain may be fixed as prerequisites to the current
tool; measure net linked RAM cost and check affected clients.

### Mandatory per-utility development cycle

Apply this cycle to every native utility, including existing utilities,
new implementations, extensions and separately installed packages.
Only one utility is active at a time.

1. Inspect the current implementation, existing tests, relevant native
   interfaces and useful Unix reference functionality.
2. Before implementation or extension, present a short proposed command
   synopsis and discuss it with the user: supported options, operands,
   defaults, native units, input/output behavior and exit status. Explain
   meaningful deviations from Unix. Agree the interface and scope before
   changing code. Standardization and simplicity take priority.
3. Define the expected behavior and per-utility regression cases from
   the agreed interface. Review and reuse existing tests; add missing
   coverage in daimos-testkit. Do not silently change test expectations
   to match a defective implementation.
4. Implement the agreed functionality, reuse shared libraries, then
   optimize for RAM first and execution speed second.
5. Execute the relevant tests against current source-matched native
   binaries, measure resource use and report results, remaining defects
   and unsupported cases. Update manuals and completed documentation.
6. Only after acceptance, close the utility task and discuss the next
   utility. An unresolved blocker is not a completed task.

Every utility must have individually identifiable automated regression
coverage in daimos-testkit, even when it shares an implementation or a
test driver with other utilities. Cover each agreed option and operand,
default invocation, useful option combinations, invalid/missing/extra
arguments, boundary values, expected output and exit status, applicable
I/O and permission failures, and pipe/redirection behavior. Include
native record/word semantics and resource limits where relevant. Test
only meaningful supported behavior, not arbitrary Unix compatibility.
Existing utilities with incomplete coverage must acquire the missing
tests during their own review. Maintain per-utility test evidence and
the release regression inventory; successful compilation alone is not
functional acceptance. Tests are a development/release requirement,
not an executable admission or SIXMD metadata requirement.

Per-tool acceptance: documented interface and error semantics; existing
functional regressions retained; focused positive/negative, boundary,
failure, redirection/pipe and resource tests where applicable; native
GCC/KCC compilation and source-matched emulator execution; measure TEXT,
DATA, BSS, stack, heap, peak rounded VM and speed; update SIXMD and
pdp10-doc only to match tested behavior. RAM consumption is the primary
optimization target, execution speed second, disk size secondary.
Reuse existing bounded/packed library primitives. Never bypass a
size, correctness, permission or relocation check. Record blockers
explicitly; host build alone is not native runtime acceptance.

### C-first implementation and measured assembly exceptions

Small utilities are normally written in C. Reuse shared library
functions before considering utility-private assembly. Handwritten ASM
in a utility is allowed only for a function/module that cannot usefully
be factored into a reusable library and for which optimized C generates
very inefficient code. Require approximately 50 percent reduction in
the affected code size, including necessary helper code, with positive
net linked RAM benefit. Otherwise retain C. Fix compiler/assembler
defects first; no assembly workaround for incorrect code generation.
Libraries are also C-first, but measured execution-time savings as well
as code and RAM savings can justify assembly for reusable hot paths.
The utility-private 50 percent code-size threshold is not a mandatory
library threshold. Compare equivalent optimized C and ASM, including
call overhead, linked footprint, stack, heap and native timing; preserve
ABI, readability, documentation and regression coverage. No blanket
assembly rewrite. Preserve any stricter existing DSH acceptance gates.

The no-physical-hardware verification policy in TODO.MD applies to
this entire roadmap, including historic references to physical testing.

Userland policy (2026-12-09): English is the only supported human
language. No translated catalogs, gettext, regional date/number formats,
or runtime locale selection. Preserve the fixed C locale semantics
required by C and the existing SIXBIT/ASCII7 source encodings. Markdown
and native SIXMD/S6REC are the standard documentation formats; no
nroff/troff/groff, roff macro packages or parallel manual format.

Native SIXBIT has no TAB character. Text utilities use native spaces,
record boundaries and explicitly agreed delimiters. Do not port EXPAND,
UNEXPAND, VIS or UNVIS, or introduce a TAB representation just to emulate
Unix text tools. Preserve the existing ASCII7 import/export contracts.
No user/process accounting subsystem or filesystem quotas (AC,
LASTCOMM, QUOTA and related tools). Existing authentication/event logs
and LAST's bounded login-history view are not accounting databases.
Functionality, not compatibility, is the design goal. Historical Unix,
ITS, TENEX, TOPS-10/20 and VMS utilities are functional references, not
mandatory command-line, file-format or behavioral specifications. Use
native 36-bit words, SIXBIT/S6REC, existing DAIMOS interfaces and agreed
native options. Standardization and simplification of the native
command-line interface take precedence over Unix option compatibility.
Generally follow familiar Unix utility options and operands where they
fit the native functionality and common DAIMOS conventions. Prefer
consistent option meanings, operand ordering, defaults, error handling
and shared argument-parsing libraries across tools over exact imitation
of individual Unix utilities. Omit redundant or unnecessary options;
adapt units and semantics to native word and record formats. Agree and
document deviations during each tool's individual review. Extend the
appropriate existing program where possible;
do not add alternate executable names, basename-selected compatibility
modes, alias binaries or compatibility wrappers merely to reproduce
foreign commands. Review existing command aliases in their own tool
cycle; no unrelated removals. Explicitly required external data/protocol
formats (e.g. IFPLAY story formats and UUCP) remain distinct requirements.
No SCCS, standalone DB utility or ITS DIRED port.
The final POSIX utility review adds useful functionality to existing
owners, not new compatibility commands. No standalone HASH command
or resident command cache without demonstrated benefit. ASA-style
printer carriage control may be considered with post-0.9 FORTRAN and
printing. No TABS, ICONV, PAX, LINK/UNLINK, COMPRESS/UNCOMPRESS/ZCAT,
AR/CC/SH, LP or MAILX compatibility aliases or duplicate implementations.
Use the native conversion, archive, file, codec, toolchain, shell,
printing and UUCP facilities instead.
Do not port COL/UL/DEROFF, ELF-specific CTFDUMP, LIBTOOL, PKGCONF,
LOCATE, DC or separate GETOPT/GETCONF/PAGESIZE tools: use the existing
native alternatives where applicable. No SHA256SUM command.

SIXMD documentation and derived command descriptors are optional metadata,
not executable admission requirements. Minimal DXRs with no manual or
descriptor must build, install and run normally, both directly and under
DSH. Missing, invalid or unsupported descriptors disable the corresponding
metadata-driven completion/features; ordinary command execution, argument
passing and independent path/name lookup remain available. MAN and HELP
report that the undocumented topic is unavailable; APROPOS does not index
it. Do not synthesize manuals or require empty placeholder records.
Keep documentation checks for documented commands and shipped release
manuals, not for arbitrary user programs. No new executable dependency,
mandatory descriptor scan or freshness verification on RUN/EXEC.

- [ ] **Compiler/assembler regression gate:** rerun current PDP-6
  codegen/ABI/relocation and native KCC phase tests after each fix;
  correctly rebuild and install a current source-matched host toolchain
  before judging native KCPP/KPARSE/KOPT/KGEN. Never accept stale
  binaries or paper over compiler errors in the kernel.

## 1. DSH - mandatory first gate

- [ ] Optimize the current integrated standard and minimal/tape shell,
  including all approved features, without raising DSH_IMAGE_LIMIT
  (036000 octal) or reducing resource/stack limits. Retain the established
  <=12 KW minimal/tape runtime and <=16 KW standard runtime gates.
  Measure real peak VM, not merely image size. The eventual 8 KW goal
  remains an optimization goal, not an additional 0.9 release gate.
- [ ] Integrate and qualify the compact regular source/overlay build,
  root/media packaging, interpreter/script worker profiles and complete
  native shell regression/pressure matrix. No new shell language
  features before this gate.
- [ ] After the phase 1 size/runtime gate, review whether the existing
  history editor already provides useful FC-style command recall and
  editing. Assess ULIMIT-style native resource-limit control with the
  existing domain and Policy interfaces. Implement only agreed missing
  functionality, without changing frozen shell semantics or adding
  compatibility commands or reducing resource limits to meet RAM gates.
- [ ] Qualify ordinary execution of a minimal valid DXR with no SIXMD
  page, descriptor or manual bundle. Test direct RUN/EXEC and DSH,
  missing/malformed metadata, no metadata-driven completion in that case,
  and normal MAN/HELP/APROPOS absence handling. Treat any coupling of
  execution to documentation as a defect, not a feature extension.

Current known blocker: V127 full KCC minimal image build reports
046705 octal image words against 036000; earlier standard/minimal GCC
builds also exceed their gates. The DTFS MRES-only V127 link fix is
already integrated; do not reopen it without a demonstrated defect.
Recheck all measurements against the current source/toolchain.
The full previously maintained DSH checklist is preserved below in
[Detailed DSH worklist](#detailed-dsh-worklist-phase-1); it owns the
individual shell requirements. Shell editor/history/completion are
part of this phase, not deferred to the standalone editor.

## 2. Small native tools - strictly one at a time

All entries below are review/implementation/optimization/test tasks,
not claims that already-existing tools need a rewrite. Select one tool,
confirm its actual missing functionality and acceptance scope, and
complete it before starting another. Do not re-port accepted code.
The order within this phase is to be agreed tool by tool after phase 1.
No new kernel APIs solely to imitate Unix.

### System, session and configuration

- [ ] **INIT** - existing; audit current contract and evidence before changing.
- [ ] **LOGIN** - replace cleartext password storage/comparison with
  versioned, salted password hashes and a suitable password KDF. Current
  LOGIN reads the password field of /CONFIG/PASSWD and compares plaintext;
  this is a 0.9 release blocker. Agree KDF, measured PDP-6 RAM/time budget,
  salt generation, account migration, empty/locked account policy and
  failed-login limits before implementation. Reuse one credential library
  with PASSWD; do not use a fast unsalted hash or retain silent plaintext
  fallback. Protect credential files, avoid logging secrets and test
  authentication, failure/refusal and interrupted password updates.
- [ ] **PASSWD** - required for 0.9 password-hash provisioning and changes;
  share LOGIN's agreed credential format and policy, safe restricted
  updates and rollback. Implement after LOGIN, one program at a time.
- [ ] **USERCTL** - bounded account creation, deletion, locking and
  modification, reusing LOGIN/PASSWD account parsing and credential
  update policy. Agree UID/GID allocation, home directory handling and
  active account restrictions first; no separate Unix useradd family.
- [ ] **MOUNTALL** - existing; audit current contract and evidence before changing.
- [ ] **CONFIGCTL** - existing; audit current contract and evidence before changing.
- [ ] **HALT** - existing; audit current contract and evidence before changing.
- [ ] **PS** - existing; audit current contract and evidence before changing.
- [ ] **KILL** - existing; audit current contract and evidence before changing.
- [ ] **FREE** - existing; audit current contract and evidence before changing.
- [ ] **MEMSTAT** - existing; audit current contract and evidence before changing.
- [ ] **MODS** - existing; audit current contract and evidence before changing.
- [ ] **DEVS** - existing; audit current contract and evidence before changing.
- [ ] **DEVSTAT** - check overlap with DEVS; agree whether a separate tool is needed.
- [ ] **SYSCTL** - existing; audit current contract and evidence before changing.
- [ ] **DATE** - existing; audit current contract and evidence before changing.
- [ ] **MOUNT** - existing; audit current contract and evidence before changing.
- [ ] **UNMOUNT** - existing; audit current contract and evidence before changing.
- [ ] **MOUNTS** - existing; audit current contract and evidence before changing.
- [ ] **DF** - existing; audit current contract and evidence before changing.
- [ ] **TSFSPROBE** - existing; audit current contract and evidence before changing.
- [ ] **DTFSPROBE** - existing; audit current contract and evidence before changing.
- [ ] **LOGD** - existing; audit current contract and evidence before changing.
- [ ] **LOGDUMP** - existing; audit current contract and evidence before changing.
- [ ] **LOGDRAIN** - existing; audit current contract and evidence before changing.
- [ ] **LOGGER** - submit bounded messages through the existing native
  logevent/LOGSTORE interface, preserving severity, source identity and
  permission policy. No new daemon or unrestricted kernel-log injection.
- [ ] **LAST** - show login/session history from existing log records.
  Report only information actually retained; check LOGSTORE absence,
  rollover and access permissions. No duplicate accounting database.
- [ ] **FUSER** - identify visible processes using selected files or
  mounted volumes, subject to existing MonitorFS and access policy.
  Inspect provider ownership interfaces before proposing new APIs;
  do not implement automatic process killing without agreement.
- [ ] **FSTAT** - display visible open files and their owning processes;
  share the ownership-query implementation with FUSER. No unrestricted
  kernel memory access or duplicate resident tables.
- [ ] **IOSTAT** - report actual available device I/O counters and rates;
  inspect existing device/MonitorFS statistics and timer resolution.
  Do not invent counters or add permanent accounting solely for display.
- [ ] **PROCMAP** - display authorized process memory layout and actual
  allocation/region information; respect native PDP-6/KA10 mapping
  semantics, not a fictional Unix virtual-memory map.
- [ ] **DOAS** - controlled execution with an alternate authorized
  identity. First ask whether the existing Policy mechanism can provide
  the required authorization; agree authentication, identity transition,
  environment/FD handling and audit rules. No bypass of kernel/domain
  protection and no general-purpose privileged shell.
- [ ] **WATCH** - periodically execute a command and refresh output
  using native process/time/terminal primitives; no resident daemon.
- [ ] **LEAVE** - bounded timed reminder using existing time/sleep
  facilities and the user's terminal lifetime; no persistent scheduler
  dependency or new accounting state.
- [ ] **LOCK** - temporarily lock the current terminal session, using
  LOGIN/PASSWD credential verification and existing terminal policy;
  agree unlock/failure and disconnect behavior before implementation.

### Files and directories

- [ ] **LS** - existing; audit current contract and evidence before changing.
- [ ] **CP** - existing; audit current contract and evidence before changing.
- [ ] **MV** - existing; audit current contract and evidence before changing.
- [ ] **RM** - existing; audit current contract and evidence before changing.
- [ ] **MKDIR** - existing; audit current contract and evidence before changing.
- [ ] **RMDIR** - existing; audit current contract and evidence before changing.
- [ ] **PWD** - existing; audit current contract and evidence before changing.
- [ ] **STAT** - existing; audit current contract and evidence before changing.
- [ ] **TOUCH** - existing; audit current contract and evidence before changing.
- [ ] **CHMOD** - existing; audit current contract and evidence before changing.
- [ ] **CHOWN** - existing; audit current contract and evidence before changing.
- [ ] **FIND** - existing; audit current contract and evidence before changing.
- [ ] **TREE** - existing; audit current contract and evidence before changing.
- [ ] **DU** - existing; audit current contract and evidence before changing.
- [ ] **BASENAME** - existing; audit current contract and evidence before changing.
- [ ] **DIRNAME** - existing; audit current contract and evidence before changing.
- [ ] **CHECK** - existing; audit current contract and evidence before changing.
- [ ] **LN** - source integrated, guest acceptance open (V2/V3).
- [ ] **MKFIFO** - source integrated, guest acceptance open (V2/V3).
- [ ] **MKTEMP** - create unique temporary files (and directories if
  supported) under the selected temporary directory. Require atomic
  exclusive creation; no check-then-create race. Establish provider
  prerequisites and permissions before implementing the command.
- [ ] **REALPATH** - resolve native paths with the actual VFS symbolic
  link, mount and directory semantics; reuse existing path resolution
  where available and preserve access restrictions and bounded paths.
- [ ] **FLOCK** - command-level native file locking using SYS_FLOCK and
  dsys_flock. Agree shared/exclusive acquisition, waiting/refusal,
  file/FD lifetime across RUN/EXEC and cleanup on failure or termination.
  Verify actual ownership and provider semantics; do not assume Unix
  flock compatibility or introduce a second lock manager.

### Text, streams and conversion

- [ ] **CAT** - existing; audit current contract and evidence before changing.
- [ ] **CMP** - existing; audit current contract and evidence before changing.
- [ ] **HEAD** - existing; audit current contract and evidence before changing.
- [ ] **GREP** - existing; audit current contract and evidence before changing.
- [ ] **WC** - existing; audit current contract and evidence before changing.
- [ ] **TEE** - existing; audit current contract and evidence before changing.
- [ ] **TAIL** - existing; audit current contract and evidence before changing.
- [ ] **CUT** - existing; audit current contract and evidence before changing.
- [ ] **SORT** - existing; audit current contract and evidence before changing.
- [ ] **DD** - existing; audit current contract and evidence before changing.
  Correct the documented copy-loop error-status defect: the current
  source can return success on a read/write failure with COUNT omitted
  or zero. Preserve native word counts and test short I/O, EOF, failures
  and destination integrity. Consider word-based SKIP/SEEK options when
  the tool's requirements are agreed.
- [ ] **STRINGS** - existing; audit current contract and evidence before changing.
- [ ] **HEXDUMP** - existing; audit current contract and evidence before changing.
- [ ] **TR** - source integrated, guest acceptance open (V2/V3).
- [ ] **UNIQ** - source integrated, guest acceptance open (V2/V3).
- [ ] **REV** - source integrated, guest acceptance open (V2/V3).
- [ ] **OD** - source integrated, guest acceptance open (V2/V3).
- [ ] **ASCII2SIX** - source integrated, guest acceptance open (V2/V3).
- [ ] **SIX2ASCII** - source integrated, guest acceptance open (V2/V3).
- [ ] **NL** - bounded streaming line/record numbering using existing
  S6REC I/O and numeric formatting.
- [ ] **TSORT** - bounded topological sorting of dependency records,
  with cycle detection. Reuse MAKE graph primitives if appropriate;
  agree input/output grammar and memory bounds before implementation.
- [ ] **COLUMN** - space-aligned column output for native records;
  agree bounded row/column processing without requiring TAB.
- [ ] **COLRM** - remove selected character columns from records.
- [ ] **CSPLIT** - split a file by record number or supported pattern;
  reuse SPLIT and existing pattern-matching primitives.
- [ ] **FOLD** - wrap long native text records at a requested width.
- [ ] **LOOK** - search sorted text records using native collation and
  bounded file access; no compulsory dictionary installation.
- [ ] **RS** - reshape native text into rows and columns, using spaces
  and agreed record/field separators; measure storage requirements.

### Shell helpers, arithmetic and diagnostics

- [ ] **ECHO** - existing; audit current contract and evidence before changing.
- [ ] **TRUE** - existing; audit current contract and evidence before changing.
- [ ] **FALSE** - existing; audit current contract and evidence before changing.
- [ ] **TEST** - existing; audit current contract and evidence before changing.
- [ ] **BRACKET** - existing; audit current contract and evidence before changing.
- [ ] **ENV** - existing; audit current contract and evidence before changing.
- [ ] **WHICH** - existing; audit current contract and evidence before changing.
- [ ] **EXPR** - existing; audit current contract and evidence before changing.
- [ ] **BC** - existing; audit current contract and evidence before changing.
- [ ] **CAL** - existing; audit current contract and evidence before changing.
- [ ] **XARGS** - existing; audit current contract and evidence before changing.
- [ ] **ARGS** - source integrated, guest acceptance open (V2/V3).
- [ ] **SLEEP** - source integrated, guest acceptance open (V2/V3).
- [ ] **YES** - source integrated, guest acceptance open (V2/V3).
- [ ] **FACTOR** - source integrated, guest acceptance open (V2/V3).
- [ ] **PRIME** - source integrated, guest acceptance open (V2/V3).
- [ ] **RAND** - source integrated, guest acceptance open (V2/V3).
- [ ] **SUM** - source integrated, guest acceptance open (V2/V3).
- [ ] **CRC** - source integrated, guest acceptance open (V2/V3).
- [ ] **ID** - source integrated, guest acceptance open (V2/V3).
- [ ] **TTY** - source integrated, guest acceptance open (V2/V3).
- [ ] **SEQ** - source integrated, guest acceptance open (V2/V3).
- [ ] **BENCH** - source integrated, guest acceptance open (V2/V3).
- [ ] **CPUSPEED** - source integrated, guest acceptance open (V2/V3).
- [ ] **DIS** - source integrated, guest acceptance open (V2/V3).
- [ ] **DXRINFO** - source integrated, guest acceptance open (V2/V3).
- [ ] **PRINTF** - bounded formatted command output for scripts, reusing
  appropriate native libc formatting primitives. Agree supported
  conversions, escapes and record semantics; no duplicate printf engine.
- [ ] **TIMEOUT** - run a command with a bounded deadline, using native
  RUN/WAIT, sleep and event/lifetime interfaces. Agree cancellation,
  child-tree cleanup and exit status; never signal an unrelated process.
- [ ] **NOHUP** - support an explicitly detached or hangup-tolerant
  command under the existing process lifetime, terminal and event
  policy. Check whether Policy or existing DSH facilities suffice
  before adding implementation; no change to default session cleanup.
- [ ] **DUMP** - inspect native process/memory diagnostic snapshots
  through existing authorized interfaces. Reuse OD, HEXDUMP, DIS and
  DXRINFO where appropriate. No unrestricted live memory reader;
  assess any missing diagnostic contract with the user first.
- [ ] **UNITS** - native unit conversion with a compact English unit
  table, bounded parsing and appropriate numeric precision; no locales.
- [ ] **CALENDAR** - optional lightweight date-based reminders from
  native text records. Reuse DATE/CAL and existing time semantics;
  keep independent of accounting and unnecessary background services.

### Documentation and terminal/display

- [ ] **MAN** - existing; audit current contract and evidence before changing.
- [ ] **HELP** - existing; audit current contract and evidence before changing.
- [ ] **APROPOS** - existing; audit current contract and evidence before changing.
- [ ] **CLEAR** - existing; audit current contract and evidence before changing.
- [ ] **TTYOUT** - existing; audit current contract and evidence before changing.
- [ ] **DPYVIEW** - existing; audit current contract and evidence before changing.
- [ ] **RESET** - restore the supported terminal input/output state
  through native TTY controls. Reuse STTY/CLEAR and later TERMCAP
  primitives; do not reset another session's terminal.
- [ ] **SCRIPT** - record a terminal session using existing terminal
  and process interfaces. Agree capture, privacy, echo and cleanup
  semantics before implementation; do not record hidden credentials.

### Missing small programs and pending port candidates

- [ ] **SIXMD-CHECK** - planned; check current source before starting.
- [ ] **CSIX** - planned; check current source before starting.
- [ ] **S6TEXT** - planned; check current source before starting.
- [ ] **DXRCHECK** - planned; check current source before starting.
- [ ] **WHOAMI** - planned; check current source before starting.
- [ ] **WHO** - planned; check current source before starting.
- [ ] **CHGRP** - planned; check current source before starting.
- [ ] **UNAME** - planned; check current source before starting.
- [ ] **UPTIME** - planned; check current source before starting.
- [ ] **STTY** - planned; check current source before starting.
- [ ] **NICE** - planned; check current source before starting.
- [ ] **TIME** - planned; check current source before starting.
- [ ] **SYNC** - planned; check current source before starting.
- [ ] **FILE** - planned; check current source before starting.
- [ ] **LESS-like pager (MORE/LESS name to be agreed)** - one native
  pager, not two implementations. Forward/backward paging, line scrolling,
  search, quit and bounded file/record navigation. Accept files and pipes;
  for nonseekable input agree bounded history/spooling policy. Reuse the
  editor/terminal primitives where available; no full-file RAM buffer.
  Basic terminal mode now, reusable TERMCAP integration in phase 3.
- [ ] **TOP** - interactive process monitor using existing PS/MonitorFS
  and process/memory reporting interfaces. Bounded refresh, PID/state,
  command and memory columns; CPU accounting only if reliable counters
  exist. No polling daemon, full process-table copy or fabricated CPU
  percentages. Reuse terminal capability/display code when available.
- [ ] **SPLIT** - planned; check current source before starting.
- [ ] **COMM** - planned; check current source before starting.
- [ ] **JOIN** - planned; check current source before starting.
- [ ] **PASTE** - planned; check current source before starting.
- [ ] **READLINK** - planned; check current source before starting.
- [ ] **NM** - planned; check current source before starting.
- [ ] **SIZE** - planned; check current source before starting.
- [ ] **STRIP** - planned; check current source before starting.
- [ ] **DIFF** - planned; check current source before starting.
- [ ] **PATCH** - planned; check current source before starting.
- [ ] **UNIFDEF** - simplify conditional C preprocessor sections using
  existing C source encodings and parser primitives; preserve unknown
  conditions rather than silently deleting source.
- [ ] **WHAT** - extract version/identification markers from native
  text and executable/object data; reuse STRINGS and word-stream I/O.
- [ ] **CONVERT** (provisional name) - native data/word-format conversion
  inspired by FILEX, TAPCNV and VMS CONVERT. Inventory existing CSIX,
  S6TEXT, ASCII2SIX/SIX2ASCII and media converters first; consolidate or
  reuse their implementations instead of duplicating conversions.
  Agree concrete formats, packed byte sizes, record boundaries, padding,
  word ordering and failure behavior. Optional foreign-media exchange
  only for a demonstrated use case and supported device/format.

### Approved extensions to existing or already planned tools

These are part of the owning tool's individual implementation cycle,
not separate ports or parallel tasks. Confirm exact interfaces when
that tool is selected.

- [ ] DIFF: integrate SDIFF-style side-by-side comparison; space-based
  output and bounded memory. DIFF3 is a distinct larger tool in phase 6.
- [ ] PASTE: integrate LAM-style parallel record joining with native
  delimiters and existing field semantics.
- [ ] MEMSTAT: VMSTAT-style memory/process statistics and relevant
  PSTAT-style resource reporting; SYSCTL owns remaining system limits
  and kernel resource queries. No separate VMSTAT or PSTAT binaries.
- [ ] TOP: SYSTAT-style selectable process, memory and I/O views using
  common IOSTAT/MEMSTAT/FSTAT readers; no separate SYSTAT implementation.
- [ ] NICE: RENICE-style authorized changes to existing process
  priorities via the native ABI.
- [ ] PS and KILL: PGREP/PKILL-style process selection where useful;
  agree safe matching and permission semantics. No duplicate binaries.
- [ ] LOGDUMP: DMESG-style filtering/display of available kernel log
  events. LOGSTORE retains its existing ring policy; no NEWSYSLOG.
- [ ] INIT/CONFIGCTL: assess RCCTL-style service inspection/control
  within existing INIT and administrative policy; agree activation and
  privilege rules, no second service manager.
- [ ] WHO: W-style session and activity display from existing process
  and terminal data, without introducing accounting records.
- [ ] SEQ/RAND: JOT-style sequences and random output where useful;
  no separate JOT binary or cryptographic claims for RAND.
- [ ] SYSCTL: GETCONF/PAGESIZE-style native system limits and mapping
  granularity queries; no fictitious POSIX or hardware-page values.
- [ ] XARGS: apply commands to agreed argument groups (APPLY-inspired);
  reuse the native RUN argument and resource-limit handling.
- [ ] CHECK: add native path validity checking (PATHCHK-inspired),
  distinct from existence checks. Use actual VFS/provider name, path
  and character limits, including D6FS; no POSIX portability claim.
- [ ] ID: report the original login identity if the actual session
  contract exposes it; distinguish it from effective UID/GID and
  untrusted environment text. No separate LOGNAME binary.
- [ ] USERCTL/Policy: assess authorized active-group selection
  (NEWGRP-inspired) using the existing native credential/domain model.
  Agree authorization and execution lifetime before implementation;
  do not introduce supplementary groups or bypass permissions solely
  for compatibility.
- [ ] PS/MEMSTAT/MonitorFS: expose useful native IPC ownership and
  resource information (IPCS-inspired) from existing state. Assess
  safe owner-authorized cleanup (IPCRM-inspired) through existing
  lifecycle/administrative operations and Policy. No SysV IPC ABI,
  new resource registry or unrestricted removal command.
- [ ] LS/STAT: useful detailed attributes and directory listings,
  including modification-time ordering, inspired by TOPS directory
  utilities. DU/DF: directory and volume usage detail from ITS DSKUSE;
  no quotas, per-user accounting or duplicate statistics database.
- [ ] MOUNT: assess safe changes to active mount attributes using the
  existing provider and administrative Policy, without assuming Unix
  remount semantics or disturbing live owners.
- [ ] MEMSTAT/IOSTAT: expose actual cache residency and device activity
  when already available (FINCORE-inspired). TOP: incorporate useful
  PEEK/WATCH/GWATCH/SYSTAT/MONITOR observations from the native data.
- [ ] WRITE/TALK: useful short-message delivery inspired by ITS QSEND;
  use existing terminal permissions and session interfaces.
- [ ] CMP: optional differing word offsets and halfword/bit differences;
  preserve exact native word comparison and distinguish I/O failures.
- [ ] OD: 36-bit octal, left/right halfwords, SIXBIT, packed ASCII7 and
  agreed byte-field views; support bounded ranges and full valid word
  offsets without silent truncation. TYPBIN is a reference, not a new
  executable name.
- [ ] S6TEXT: record-format inspection and statistics (lengths,
  boundaries, invalid records, padding and encoding); reuse one grammar
  for checking and conversion. No full-file resident buffer.
- [ ] SORT: native field/key selection, numeric comparison and merging
  sorted record streams; consider bounded external sorting where needed.
  No mandatory Unix collation, TAB handling or separate MERGE binary.
- [ ] DD: extend the existing word-copy task with agreed source and
  destination word offsets, bounded block sizes and range handling.
  Preserve the documented error-status correction and test partial I/O.
  Use explicit native units, not compulsory Unix byte-count semantics.
- [ ] DXRINFO/DXRCHECK: detailed image, segment, memory requirements and
  relocation information. Assess safe resource declaration changes only
  if a real native format/loader contract supports them (CHMEM reference);
  never patch executable sizes to bypass admission or RAM limits.

### Cross-cutting requirements retained from the former backlog

These constraints apply only to the selected tool and its necessary
shared dependencies; they are not parallel implementation tranches.

**Core userspace commands:** complete the genuinely missing
  required ECHO/BASENAME/DIRNAME/TRUE/FALSE/EXPR/CAT/CP/CMP/GREP/
  HEAD/WC/TEE/STRINGS/LS/FIND/STAT/MKDIR/RM/MV/PWD/CHMOD/XARGS/
  TAIL/DD/CHOWN/RMDIR/TOUCH variants, checking current sources
  first. Do not re-port commands already accepted by the testkit.

**Mandatory native C utilities (2026-12-09):** source integration of TR, UNIQ,
  REV, OD, ASCII2SIX, SIX2ASCII, DIS, DXRINFO, BENCH, CPUSPEED, ARGS,
  SLEEP, YES, FACTOR, PRIME, RAND, SUM and CRC from ASMUTILS into the
  normal userland is implemented. Preserve documented interfaces and native word/S6REC
  semantics, use shared bounded-memory library primitives, and qualify
  GCC/KCC builds and guest execution. Duplicate assembler
  ECHO/FALSE/MKDIR/MV/RMDIR/SORT/TOUCH/TRUE and their package entries
  have been removed; the 18 C replacements still need guest qualification. Preserve useful test coverage in daimos-testkit. No
  separate optional ASMUTILS package in the final configuration.

**Native documentation and source tools:** SIXMD-CHECK (including
  validated descriptor/bundle generation using the same parser as the
  host and existing LIBHELP), CSIX (integrate the tested v1372 encoder,
  assess reverse conversion), S6TEXT (encode/decode/check; reuse
  ASCII2SIX/SIX2ASCII and assess merging S6FILTER), DXRCHECK (full
  structural validation, share DXRINFO decoding). Use native word
  streams, not host eight-byte word containers. Keep one format grammar.

**Small Unix-derived native utilities (first implementation tranche):**
  ID, WHOAMI, TTY, SEQ, MKFIFO, LN (symbolic links only), CHGRP, WHO,
  UNAME, UPTIME, STTY, NICE, TIME, SYNC, FILE, MORE, SPLIT, COMM, JOIN,
  PASTE, NM, SIZE and READLINK. Use the existing native ABI and word
  streams; do not add POSIX compatibility infrastructure. Implement only
  interfaces supported by the current providers; no fabricated data.
  ID/TTY/SEQ/MKFIFO/LN source and manuals integrated; GCC and KCC
  DXRs and host syscall-fixture regressions pass (small-tools V2).
  V3 extends SEQ to signed 36-bit integers and negative steps; both
  compiler builds, DXR validation and host regression pass.
  Guest acceptance remains open. Implement the remaining commands
  only after checking their existing provider and security contracts.

**MonitorFS administration:** complete PS/FREE/DEVSTAT/MEMSTAT,
  clock/media diagnostics and other native admin utilities without
  reviving obsolete DAIMOSv1 SYSCTL/DEVIO interfaces.

**v1814 source-linked CAT/MAKE guest acceptance:** focused host
  CAT S6REC and native MAKE KCC/DAS frame tests pass; CAT and MAKE DXRs
  link. The DSH image-size dependency is tracked in phase 1.
  Retest long CAT record behavior here and native MAKE option/goal
  semantics in phase 5 on a source-matched boot. See
  `design/cat-make-dirty-consolidation-v1814.md`.

**Source maintenance:** bounded DIFF/PATCH and STRIP with shared
DOBJ/DXR decoding where applicable. CTAGS belongs with the editor
in phase 3. If DIFF/PATCH requires a larger design, discuss its
placement with the user rather than starting multiple tools.

### Optional or policy-dependent candidates

- [ ] SU - agree identity-change and credential policy before work.
- [ ] WRITE - existing terminal/device contract required.
- [ ] WALL - existing terminal/device contract required.
- [ ] MESG - existing terminal access policy required.
- [ ] RX - serial file transfer; clarify relation to UUCP before work.
- [ ] SX - serial file transfer; clarify relation to UUCP before work.
- [ ] FMT - lower priority.
- [ ] SPELL - assess a standalone command interface to the shared
  English spelling checker in phase 3, not an independent engine.
  Defer the command until that library is available if necessary.
- [ ] PR - lower priority.
- [ ] BANNER - lower priority.
- [ ] UUENCODE - lower priority; check existing conversion tools.
- [ ] UUDECODE - lower priority; check existing conversion tools.
- [ ] CKSUM - lower priority; do not duplicate SUM/CRC without reason.
- [ ] KILLALL - process-control policy decision required.
- [ ] REBOOT - system-control policy decision required.

- [ ] **Dhrystone benchmark (optional):** assess a small native C port,
  using the existing clock interface and a documented reproducible
  workload. Account for 36-bit words, compiler optimization and timer
  resolution; keep it separate from BENCH/CPUSPEED. Implement only if
  meaningful results and a suitably small memory footprint are feasible.

- [ ] **Optional native graphics conversion:** assess a small IMG2DPIC
  variant for already prepared monochrome bitmaps and native Type-340
  words, without ImageMagick or general image-format support.

- [ ] **Native D6CODEC tools:** bounded-memory D6BLOCK compression and
  decompression, including current compressed DXR format; assess a
  COMPRESS/UNCOMPRESS interface without duplicating codecs. Legacy D6LZ
  only if a remaining supported format needs it.

- [ ] **Native file archive (36-bit only):** define a small versioned
  word-stream archive for D6FS files and directories. Preserve exact
  logical 36-bit words, native paths and representable file metadata.
  Support creation, listing and extraction with bounded streaming
  storage and explicit destination/overwrite policy. Validate lengths
  and paths before extraction; do not extend D6FS merely for archiving.
  No TAR, CPIO or POSIX byte-stream archive compatibility at this stage.
  Keep the file archive distinct from DARC object-library archives;
  reuse existing word I/O and, if needed, the current D6CODEC separately.


### Shared native libraries

LIBC/LIBSYS/CRT0/LIBHELP and existing EDCORE are supporting code, not
separate parallel projects during the one-tool cycle. Audit missing
interfaces against the real native ABI, reuse packed SIXBIT/S6REC and
bounded word I/O, and preserve the C locale and PDP-6/KA10 integer ABI.
No blanket POSIX compatibility layer. The deferred optimization
candidate below remains optional.

- [ ] **LIBC assembly candidates (deferred):** profile bounded-RAM
  `qsort` and only then `strcpy`, `strncpy`, `strcat`, `strncat`,
  `strchr`, `strrchr`, with native timing, size, stack and semantic
  regressions; keep ordinary C unless measured benefit is clear.

## 3. Editor and TERMCAP

- [ ] **Native ED/EX/VI (Elvis reference):** EDCORE shared line editor
  and discardable history implemented. V169 adds reusable packed range
  erase/replace and VI e/r/cw/dw/C/D. Library-first: reuse and optimize
  shared primitives instead of adding private copies; preserve separate
  text mutation, VI action/motion and display/policy layers for ED/EX/VI.
  V171 adds pure shared one-change checkpoint/restore and optional
  transcript undo entry; DSH bounded VI implementation complete.
  DSH-specific editor/history acceptance and RAM limits are in the
  detailed phase 1 DSH worklist. Complete shared EDCORE acceptance,
  then ED/EX and disk-backed text
  management before fullscreen VI. Include spelling, folding and optional
  syntax highlighting via abstract attributes. Target serial, Type 340/342,
  III and Knight TV; no Tektronix or URL features. See the detailed
  phase 1 DSH worklist and
  pdp10-doc/USER/EDCORE-HISTORY-20261206-V5.MD.

- [ ] TERMCAP: design one small native terminal-capability interface for
  the editor and reusable terminal clients. Agree the native data format,
  supported capabilities and terminal classes before implementation.
  Keep data in SIXBIT/S6REC where practical, avoid a second heavyweight
  terminal stack, and preserve the existing serial/Type 340/342/III/
  Knight TV targets. No assumed terminfo or Unix compatibility.
- [ ] TPUT: small command interface to the agreed TERMCAP capabilities;
  use the same library as ED/EX/VI, RESET and other terminal clients.
- [ ] CTAGS: implement bounded symbol-index generation compatible with
  native source encodings and ED/EX/VI navigation. Agree supported
  source languages and index format first.
- [ ] ED/EX/VI: consume structured native compiler/assembler diagnostics
  with source file, line and message navigation (BSD ERROR-inspired).
  Reuse one agreed diagnostics format; no separate ERROR command.

### VI document and language plugins

VI is the primary native text-processing and source-editing application.
Implement document processing as VI modes/plugins, not as a second
standalone word processor. Keep the base editor usable without plugins,
dictionaries, language runtimes or document metadata. Share EDCORE's
packed SIXBIT/ASCII7 editing and disk-backed text storage and the native
terminal abstraction. DSH's bounded line editor must not acquire these
dependencies.

- [ ] Define a compact, versioned VI plugin interface for mode selection,
  highlighting, indentation, folding, context-sensitive editing and
  diagnostics. Support explicit selection and useful file-type detection.
  Agree the loading mechanism and RAM budget; prefer bounded on-demand
  modules using existing facilities. No compulsory general plugin loader
  or resident scripting interpreter. Keep inactive modes out of RAM.
  Separate reusable language and document services from VI-specific
  commands, key bindings and editor state. Design the service boundary
  so the deferred Emacs-like editor can reuse the same plugins or their
  underlying libraries without requiring a Lisp runtime in VI.
- [ ] Markdown (MD): headings, lists, emphasis, links, code blocks,
  navigation, paragraph reflow and readable native preview. Preserve
  source records and code blocks; no HTML/browser requirement.
- [ ] SIXMD: manual-page structure, semantic headings, synopsis, options,
  operands, examples and exit-status editing/navigation. Reuse the
  authoritative SIXMD grammar, SIXMD-CHECK and LIBHELP. Support optional
  validation and preview of uninstalled source documents.
- [ ] C: native C/CSIX source encodings, syntax highlighting, indentation,
  delimiters, source/symbol navigation and KCC diagnostics.
- [ ] Assembler: DAS mnemonics, labels, operands, directives, expressions,
  indentation, symbol navigation and DAS diagnostics.
- [ ] DSH shell script: native quoting, expansions, control structures,
  indentation and syntax diagnostics. Use the actual DSH grammar; syntax
  checking must not execute scripts or perform their substitutions.
- [ ] AWK: patterns, actions, expressions and syntax diagnostics.
- [ ] LISP: forms, matching parentheses, indentation, definitions and
  diagnostics; coordinate with the deferred Lisp/MACLISP implementation.
- [ ] FORTRAN: source-form-aware editing, applicable statement fields,
  indentation and diagnostics for the agreed native dialect.
- [ ] BASIC: statement-aware editing, labels/line numbers where applicable,
  indentation and diagnostics for the agreed native dialect.
- [ ] LUA: highlighting, indentation, block/expression matching and syntax
  diagnostics for an agreed Lua version. This is editor support, not a
  commitment to port a general Lua interpreter before 0.9.

### Shared source and natural-language checking

- [ ] Provide actual programming-language syntax checking, not merely
  highlighting and delimiter matching. Reuse authoritative native
  parsers/validators via bounded, non-executing check interfaces where
  available. Emit structured file/record/column/severity diagnostics for
  VI navigation. Syntax checks must not run user code or produce programs.
  Distinguish syntax from semantic/compile errors and unsupported checks.
  Do not duplicate full language parsers or require a resident language
  server. Language modes and lightweight lexical checks belong in phase 3;
  qualify full checks against their respective tool implementations when
  available in later phases. Agree checker scope for languages whose native
  implementations are deferred past 0.9; do not silently advance those
  language runtimes or claim lexical checks are complete syntax checking.
- [ ] Shared English spelling checker: compact dictionary, bounded lookup,
  optional user word lists and suggestions subject to RAM. Reuse for VI
  and SPELL. Avoid loading the entire dictionary into RAM.
- [ ] English grammar and sentence-structure checking: bounded rule-based
  diagnostics for common grammatical errors, punctuation and sentence
  structure; evaluate accuracy and false positives against test texts.
  Distinguish grammar from spelling. Do not promise complete natural-
  language understanding. English only; no locale or translation system.
- [ ] Integrate checks with document modes and source comments where
  appropriate; distinguish prose from code, identifiers, literals and
  SIXMD markup. Support explicit check ranges, diagnostic navigation and
  optional incremental checking with measured RAM/latency. Do not modify
  source automatically. Agree individual checker functionality before
  implementation; preserve the one-tool-at-a-time development policy.

### SIXMD preview application

- [ ] Native SIXMD preview program (provisional name SIXVIEW), usable
  independently and from VI. Render uninstalled SIXMD source documents,
  including the document currently being edited when requested, on DEC
  Type 340 vector displays and ordinary TERMCAP terminals. Reuse one
  authoritative SIXMD parser/renderer and LIBHELP; share the display
  backend with other native applications where appropriate. Provide
  readable headings, emphasis, lists, code/examples and page/scroll
  navigation within actual device capabilities. Use native vector/text
  primitives on Type 340, no raster framebuffer or GUI toolkit. Bound
  layout and display-list storage; stream or page large documents.
  Agree preview refresh and temporary-file handling before coding.
  No duplicate MAN/HELP implementation or mandatory documentation
  dependency for minimal executables. Qualify both display backends and
  malformed/missing document handling in phase 3.

- [ ] Qualify editor file/record boundaries, large disk-backed editing,
  terminal input/output, failures, recovery and peak RAM on real
  emulator terminal/device models. DSH's bounded line editor remains
  independent of loading a full-screen editor.

## 4. DAS and native linker/archive toolchain

- [ ] Finish DAS RAM and speed optimization, including its existing
  DOVL02 overlay design and native self-hosting/assembly correctness.
  Preserve accepted semantics and object/relocation compatibility;
  requalify matching native GCC/KCC builds and real assembly workloads.

- [ ] **v1817 DAS host expression fix native acceptance:**
  standalone DAS correctly rejects differences of independent DOBJ1
  relocation bases; source-linked PDP10-testkit DAS fast checks pass
  13/13. Commits `ed2d2e5` and `aa74f42` were pushed to the authorized
  DAS HTTPS remote in v1827 using the existing DAIMOS Git credential
  helper. Publication is closed; separately verify full native DAIMOS
  guest assembly behavior against matching images.

- [ ] **v1812 native linker acceptance (host fixed):** the recovered
  unused-EXTERN and P10RUN expiry defects now pass source-linked host
  and negative-control regressions in both host implementations.
  Native file-backed DLINK compiles and links from current sources
  with a bounded three-word reference bitmap and zero BSS growth.
  Execute actual guest-native selective-archive/missing-symbol and
  RH18/LH18 tests before claiming native runtime acceptance. See
  `design/toolchain-extern-expiry-v1812.md`.

- [ ] DLINK: complete native fold-plan validation/consumption and
  accepted native linker feature gaps; preserve strict RH18/LH18 and
  archive-resolution semantics. Work on one tool at a time.
- [ ] DARC: review missing functionality and optimize bounded object
  archive operations; preserve object-library format and native tests.
- [ ] DLINK/DARC: assess LORDER-style object dependency reporting as
  an extension using existing symbol/archive readers; add no redundant
  standalone dependency tool unless a real missing use case is agreed.
- [ ] OBJDUMP: review native inspection gaps and share DOBJ/DXR readers
  with the related small tools.
- [ ] CREF - bounded native symbol cross-reference tool for assembler
  and C source definitions and uses. Reuse DAS/KCC optional reference
  output and CTAGS/source-location primitives where applicable.
  Agree one compact reference record format, disk-backed grouping and
  scope/label identity. No permanent compiler state or separate CRSREF
  alias; TYPREL-style object inspection belongs to OBJDUMP.
  Qualify DAS-side output here, KCC-side output in phase 5.
  Include useful C call-graph/hierarchy analysis (CFLOW/CXREF-inspired)
  from KCC source references, with bounded traversal, recursion/cycle
  handling and explicit unresolved indirect calls. No separate binaries.
- [ ] P10FOLD: native bounded-memory port and qualified DLINK integration;
  use exact relocation-aware fold plans, no unsafe folding.
- [ ] P10SUPER: lower priority, only if a native advisory implementation
  is RAM-feasible. Do not make it a mandatory native optimizer.

## 5. KCC - one native compiler with internal overlays

- [ ] Optimize and port KCC from its separate native phase executables
  to one compiler invocation / process with bounded internal overlays.
  Retain phase semantics and canonical intermediate representations as
  required, but avoid separate process launch and redundant resident
  state. Agree overlay boundaries and peak RAM budgets before the
  architectural change. Measure code, data, overlay lifetimes, scratch
  and whole-process VM; do not keep all former phase images resident.
  Preserve the independent native KCC toolchain and supported target
  ABI. Do not interpret one-phase compiler as requiring all compiler
  passes to execute simultaneously or without internal passes.

- [ ] **Native KCC KPARSE correctness:** investigate the still-reported
  constant-expression overflow on ordinary IDENTWDS and array sizes,
  including the original CHKOVF/JFCL semantics, generated code and
  source/toolchain identity. Retest with current KCC; do not disable
  legitimate overflow detection. Capture native KPT4 progress.

- [ ] **Native KPARSE progress and RAM:** diagnose the KIR graph writer's
  linear FINDPTR lookup (captured 7679-entry scan, quadratic work),
  design/test a bounded-memory fix if still reproducible, and measure
  native runtime/RAM. Separately examine the event 050636 stalled
  storage-state observation before changing I/O wakeup behavior.

- [ ] **Finish native KCC self-hosting:** once compiler correctness blockers are
  fixed, run native MAKE ALL/INSTALL, measure KPARSE/phase RAM and
  time, rebuild kernel and one controlled userland component using
  native CPP/KCC/libc/CRT0/libsys, then test full native rebuilding.
  The archived v1413 proposal for staging DAS/MAKE C-SIX sources and
  native MAKEFILEs was never guest-accepted; re-evaluate that source
  before reusing it. Honor the phase 1 DSH image-limit gate.
  See v1823 in state.

- [ ] Prepare the final native self-hosting source distribution with
  all source required to rebuild the shipped kernel, userspace, native
  toolchain, libraries and necessary native helper programs. Include
  headers, native Makefiles, required configuration/build inputs and
  sources for generated native components as needed. Use actual native
  SIXBIT/CSIX/word encodings and filesystem naming limits. Audit the
  existing /SYSTEM/SOURCE and /OPTION/SOURCE staging rather than
  introducing another source hierarchy without agreement. Exclude
  testkit/test sources, host-only utilities, host build products,
  intermediate/generated build artifacts and unrelated repository data
  from the source distribution. Required installed native executables,
  libraries and bootstrap inputs are distinct from unwanted build
  artifacts. Resolve native replacements for any host-only build steps.

- [ ] **Native MAKE large-graph correctness:** test graph limits above
  768 dependency/384 recipe links, sorted-index cost, actual KCC
  graph invalidation, suffix rule ordering, and the exact required
  recursive variable/MAKEFLAGS and recipe syntax. Keep SIXBIT-only
  uppercase input and serial execution; do not add parallel builds.

- [ ] **Native MAKEDEPEND (deferred within 0.9):** evaluate using
  native KCC preprocessing for dependency extraction; otherwise port
  a minimal conservative C89 recursive include scanner with cycle,
  -I and Makefile-output handling. Test on host and DAIMOS against
  the imported `userland/makedepend/PORT-STATUS.MD` reference.
  If the imported implementation is selected, inventory its file,
  directory and stdio dependencies; implement only actually needed
  native interfaces, not host-like stubs or a general POSIX layer.
  Preserve preprocessing logic, adapt path resolution and redirection
  to native SIXBIT/record semantics, bound parser memory and measure
  peak RAM. Build with KCC/DAS/DLINK and execute in DAIMOS. Compare
  conditional include graphs and dependencies against the host scan,
  and test incremental rebuilds.

- [ ] MAKE: complete the V1814 source-linked native MAKE option/goal
  and native build acceptance, using the current source-matched shell
  and toolchain. Preserve accepted tests and serial build policy.
- [ ] KCC: assess optional bounded static C diagnostics (LINT-inspired)
  within existing analysis passes and source locations. Share the
  structured diagnostic and CREF output contracts with DAS and ED/EX/VI.
  Do not add a separate lint executable or a duplicate parser.

## 6. Larger native tools

Implement or finish these programs sequentially after KCC and its
self-hosting prerequisites; confirm functionality and resource limits
for each before implementation.

Each larger application has its own scope/design review, RAM budget,
source/license selection and qualification. Do not treat these as a
bulk small-tool port or start them in phase 2. The user approves the
implementation scope before each begins.

- [ ] AWK
- [ ] SED - existing native implementation; audit, extend, optimize and
  test it, not a new unconditional port.
- [ ] AT
- [ ] CRON
- [ ] PROF
- [ ] YACC
- [ ] LEX
- [ ] M4
- [ ] AT: include useful native batch submission/queue and job-status
  functionality inspired by TOPS BATCON/SUBMIT and VMS SUBMIT; reuse
  the agreed AT/CRON activation and process-lifetime policy. No separate
  batch subsystem or compatibility command names.
- [ ] RCS - feasibility review before committing to a native port.
  D6FS has 24-character SIXBIT names, no hard links and a documented
  cross-directory rename crash window. Check repository naming, locking,
  atomic publication/recovery, extent limits, native source encodings
  and bounded delta reconstruction against the actual provider.
  Reuse DIFF/PATCH. If traditional RCS does not fit, discuss a native
  revision-store design or defer it; do not extend D6FS solely for RCS.
  No RCS format compatibility claim or mandatory CVS/Git dependency.
  Agree feasibility and release scope before implementation.
- [ ] INDENT - native C source formatter, with CSIX-compatible source
  handling and preserved comments/literals. Agree formatting options
  and memory bounds; reuse existing lexer/parser where feasible.
- [ ] DIFF3 - three-way file comparison and agreed merge behavior;
  reuse DIFF primitives and bounded file-backed processing.
- [ ] TALK - local interactive user-to-user communication, using
  native terminal/session permissions and existing IPC. Agree consent,
  invitation, endpoint and disconnect semantics. No mandatory network
  talk daemon or new background service without approval.
- [ ] Universal interactive-fiction player (provisional name IFPLAY):
  one native program and invocation for the major adventure formats,
  with format detection and optional explicit format selection. Required
  engines: Z-machine (Z-code V1-V8, qualify each supported version),
  Level 9 A-code, and Glulx (Glulxe or a suitable compatible engine).
  Also assess Magnetic Scrolls, Scott Adams/ScottFree, AGT, AdvSys,
  ALAN 2/3, Hugo, TADS 2/3 and ADRIFT; agree exact version coverage and
  RAM-feasible release scope before porting. Research existing engines
  and their licenses; Gargoyle is a useful multi-format architecture
  reference (https://github.com/garglk/garglk), not a direct GUI port.
  One common text/Glk, file, input, save/restore and display layer;
  format-specific interpreter cores loaded as overlays, only one active
  at a time. Reuse native terminal, TERMCAP and DEC Type 340 primitives.
  Inspect TENEX DIS340 as a native display-library reference; do not
  port it as an additional compatibility command.
  Preserve native vector graphics where available; assess bounded offline
  bitmap-to-vector conversion for raster-only artwork separately, with
  text fallback. Do not claim full raster/graphics compatibility.
  Preserve exact guest word widths (including Glulx 32-bit arithmetic)
  on the 36-bit host, packed byte representation, bounded file-backed
  story data and measured peak RAM. Support Blorb containers where
  needed by Z-code/Glulx. Keep saves format-specific. No resident game
  service, duplicate UI per engine or mandatory dependency in the base
  system. Qualify engines sequentially within the single IFPLAY program;
  document unsupported format versions and features explicitly.

No additional mandatory interpreter, scheduler service or general POSIX
compatibility infrastructure. Define activation/service policy for AT
and CRON before adding daemons.

## 7. UUCP and mailing

- [ ] **CU** - interactive serial connection tool, using the common
  communications primitives needed by UUCP and RX/SX. Agree device
  ownership, terminal restoration and disconnect behavior. Qualify as
  one tool at a time; no mandatory communications daemon.

- [ ] Implement UUCP as a separately installable package, including
  mailing, using the supported native communications and file interfaces.
  Agree protocol, spool/queue, authentication, file ownership, retry
  and local delivery policy before coding; test bounded RAM and
  interrupted transfers. No standalone MAIL port, mandatory mail
  service, or dependency on UUCP in the base userland.
  Include native queue inspection, cancellation and status management
  (UUSTAT-inspired), and authorized remote job submission/execution
  (UUX-inspired). Agree allowlisted operations, peer authentication,
  least-privilege execution and spool ownership through Policy first;
  no unrestricted remote shell or compatibility command aliases.

## 8. Installation, media and storage tools

Complete the native installer and maintenance tools before release.
Kernel/provider operations remain owned by TODO.MD P4; no unrestricted
raw block access, no implicit destructive operations, no change to the
filesystem format solely for a convenience tool. Use one tool at a time.

- [ ] **INSTALL** - existing; audit current contract and evidence before changing.
- [ ] **MKFS.DTFS** - existing; audit current contract and evidence before changing.
- [ ] **FSCK.DTFS** - existing; audit current contract and evidence before changing.
- [ ] **MOUNT.DTFS** - existing; audit current contract and evidence before changing.
- [ ] **SWAPCTL** - inspect and control supported swap activation via
  existing AUXSTORE/INIT/storage policy. Keep formatting in MKSWAP;
  refuse unsafe changes with live owners. No independent swap manager.
- [ ] **MT** - native magnetic-tape positioning/status/control using
  the actual device interfaces; explicitly select unit and distinguish
  destructive operations. No Unix device ABI emulation.
- [ ] **TCOPY** - copy and compare magnetic-tape records and filemarks,
  inspired by TCOPY/MTACPY. Reuse native MT and word/block I/O;
  preserve actual media boundaries and report short reads, controller
  errors and verification results. Explicit source/target and write
  policy; ask whether existing Policy can handle the verification
  requirements before designing an additional mechanism.
- [ ] **MTREE** - describe and check native directory trees and
  representable metadata for installation/recovery. Reuse CHECK/STAT
  and native path traversal; use a compact format, no compulsory hashes.
- [ ] **FSDB.D6FS** - inspect native D6FS metadata with bounded shared
  filesystem decoding. Read-only inspection by default; agree any
  repair functionality separately with FSCK.D6FS and provider policy.

- [ ] **MKSWAP utility:** supply inspection/dry-run and explicit
  destructive confirmation for separately chosen DSK/DRM swap and
  optional LOGSTORE regions; reject existing formats and overlaps.
  Unattended boot never autoformats swap. The existing native DTFS
  raw-block and D6FS read interfaces do not provide safe DSK/DRM
  provisioning. Use the narrow privileged AUXSTORE maintenance
  operation tracked in TODO.MD P4, with live-owner exclusion and
  interruption/restart qualification. Do not export unrestricted raw
  writes or bypass provider ownership policy.

- [ ] **PACK.D6FS native front end (0.9):** use the provider operation
  tracked in TODO.MD P4 for safe online extent moves. Keep filesystem
  mutation, live ownership, reserved regions and crash recovery in the
  provider. The bounded userspace front end selects and controls the
  operation. Qualify interrupted moves and exact old/new data before
  release. Distinguish from offline packfs.

- [ ] **Native storage maintenance:** MKFS.D6FS (MKD6FS equivalent),
  FSCK.D6FS (D6FSCK equivalent), D6BAD and LOGSTORE maintenance not
  covered by LOGD/LOGDUMP/LOGDRAIN. Combine D6SWAP/MKAUXSTORE functions
  with MKSWAP where appropriate; online PACK.D6FS uses the provider
  operation in TODO.MD P4.
  Formatting and repair require explicit device selection, ownership
  exclusion and failure recovery. After unified TSFS, implement
  MKFS.TSFS and FSCK.TSFS (MKTSFS/TSFSCHECK equivalents). Existing
  MKFS.DTFS/FSCK.DTFS are not new ports. Names are provisional.
  D6BAD: bounded read-only media scan (READALL-inspired), shared device
  error reporting and existing bad-block policy. MKFS/FSCK: support
  useful volume identification/label operations only if the actual
  provider format supports them. FSDB.D6FS and existing install/media
  tools own useful DSKDMP/CHECKD disk inspection functions.

- [ ] MKSTREAM
- [ ] DXRCONVERT
- [ ] WORDS2PT
- [ ] MKBOOTBANNER
- [ ] Native boot-media installation equivalents of MKDSK, MKDT and
  MKTAP. Reuse native media/device interfaces, not simulator container
  formats. Assess a small shared installer front end.

- [ ] **Host image-tool regressions:** add target-source-format and
  roundtrip tests for MKDT, MKSTREAM and WORDS2PT; keep current
  production grouped-codec Stage-1/DXR/TSFS format fully matched.

- [ ] **Safe recovery mode and maintenance media:** design a small
  single-user/recovery DECtape with existing tools, separate from a
  new INITFS root; test cold boot and no-data-loss repair policy.

- [ ] ARCHIVE: assess BSD DUMP/RESTORE-style backup and recovery needs
  within the existing native 36-bit archive design; test exact file and
  representable metadata round trips. Do not introduce a second archive
  format, raw filesystem dump interface or overwrite the distinct DUMP
  diagnostic command.
  Include useful multi-volume streaming, media-boundary and recovery
  handling (VOL, TOPS BACKUP/DUMPER and VMS BACKUP references) within the
  same native archive format. Do not require multi-volume support to
  read ordinary single-volume archives. Agree continuation and recovery
  semantics before implementation; no separate VOL/DUMPER aliases.

- [ ] Define and test the installation/update/recovery sequence:
  fresh media, native executable/manual/descriptor packaging,
  configuration, explicit target selection, safe failed-install
  recovery and a subsequent clean boot. Discuss package/layout policy
  before implementing it.

- [ ] Integrate the complete native self-hosting source distribution
  and Makefiles into the final release image, including kernel sources
  and native helper sources. Agree image layout and media capacity;
  source files are disk/media contents, not resident kernel memory.
  Keep tests and host-only build tooling outside the shipped image.

Host-only tools remain host-only: P10RUN, P10JOB, P10PERF, DTA2DTR,
DTR2DTA, DAS2, emulator binaries, GCC cross tools and MKINITFS0.
No TAR/CPIO/PAX compatibility; the native ARCHIVE format is 36-bit only.

## 9. DAIMOS 0.9 release

- [ ] Complete phases 1-8 and explicitly agree any outstanding optional
  or policy-dependent items deferred from 0.9. No silent omissions.
- [ ] Run native end-to-end edit/build/link/install/run self-hosting
  and boot/login/shell/terminal, filesystem and package regressions
  with source-matched toolchain and media. Complete testkit acceptance,
  correct manuals and reproducible release images.
- [ ] From a clean final self-hosting release image, rebuild the kernel,
  native toolchain and shipped userspace using the included source,
  Makefiles and native helpers without importing missing host utilities
  or intermediate build artifacts. Check completeness and exclusion of
  tests/host-only material. Perform qualification through the external
  daimos-testkit. No release acceptance from source presence alone.
- [ ] Requalify the already accepted rudimentary KA10 K17 baseline
  (native 64K ONESEG scope, supported roots/terminals) on the final
  release sources; require no regression in that limited scope.
  Do not make full KA10 architecture, high segment, shared TEXT or
  wider controller support a 0.9 prerequisite.
- [ ] Confirm kernel release gates in TODO.MD/kcore-todo.md, including
  unified TSFS before release and the agreed final KCORE size sweep.
  Use the existing kernel-only 32K and supported full-system profiles;
  a full 32K user system remains a separate deferred size goal.
- [ ] Freeze the release feature set, installed toolchain identities,
  manuals, versioned media and release/test evidence; publish 0.9 only
  after accepted results.
- [ ] LOGIN password-hash and credential update acceptance; no plaintext
  production account credentials. Demonstrate minimal executables run
  without SIXMD or descriptor metadata.

- [ ] **Full GCC/KCC regression groups:** rerun only remaining failed
  disk-testkit groups and complete an end-to-end clean matrix after
  toolchain fixes; previously passed individual groups are not new
  implementation tasks.

### Suggestions to confirm before extending release scope

The roadmap also needs an explicit base-system acceptance pass
(INIT, LOGIN, account/permission policy, configuration and clean
shutdown), a minimal native libc/toolchain ABI contract, documentation
and complete installation/recovery tests. The relevant existing work
is assigned above. Do not introduce a new package manager, a new
security model, or additional applications without discussion.

## Deferred architecture (not required for 0.9 unless explicitly approved)

### Post-0.9 system and development tools

- [ ] CVS - evaluate a native project revision-control layer after the
  RCS feasibility decision and acceptance of a suitable revision store;
  no mandatory network transport.
- [ ] KTRACE/KDUMP - bounded native tracing and offline trace display;
  agree event selection, permissions and storage cost before adding
  instrumentation. No permanent always-on accounting infrastructure.
- [ ] CHROOT - evaluate a native restricted filesystem namespace after
  0.9. Review Policy/domain support first; kernel/VFS prerequisites and
  security semantics need separate approval, not a Unix compatibility
  promise.
- [ ] GROWFS - evaluate safe native filesystem expansion after 0.9,
  subject to D6FS/TSFS provider format and crash-recovery contracts.
- [ ] FINGER - local user-information lookup after 0.9; respect account
  visibility and do not require a network daemon.
- [ ] TMUX-like terminal multiplexer - post-0.9 design review; assess
  native terminal/session support and RAM, not an unconditional port of
  the modern Unix implementation.
- [ ] Session attachment/detachment: evaluate native process, domain
  and terminal lifetime support inspired by TOPS ATTACH/DETACH, in
  conjunction with the deferred terminal multiplexer where appropriate.
  No separate compatibility commands or default session-policy changes.

### Post-0.9 printing package

- [ ] Separate optional printing package (LPR), independently installed
  like UUCP. Reuse the native line-printer interface. Assess bounded
  spooling and LPQ/LPRM job inspection/cancellation only as part of this
  package; no mandatory spooler or printer dependency in base userland.

### Post-0.9 native debugging

- [ ] **DDT** - native symbolic PDP-6/PDP-10 debugger, reusing the
  DOBJ/DXR symbol and relocation readers, assembler/disassembler and
  terminal libraries. Agree process attachment, breakpoints, memory
  access and protection policy before implementation. Not a 0.9 gate.

### Post-0.9 applications and games

- [ ] ASTEROIDS - port for native DEC Type 340 vector graphics.
- [ ] SPACEWAR! - port with native vector display and suitable controls.
- [ ] BSDGames package: port the classic BSD games collection except
  ADVENTURE. Audit the selected upstream collection, per-game licenses,
  native terminal requirements, word sizes, data files and RAM limits.
  Reuse TERMCAP and bounded shared game support where useful; qualify
  individual games sequentially. Resolve duplicate non-game utilities
  against existing DAIMOS commands rather than shipping redundant ports.
  Keep the package optional and post-0.9; no base-system dependency.
- [ ] Consider one or two additional games only after discussion; avoid
  a general game framework and keep all games optional.
- [ ] EMACS-like editor with Lisp-based extension language, broadly
  modeled on GNU Emacs 18 or 19. Evaluate historic source, licensing,
  Lisp/runtime requirements, RAM and disk-backed buffer management;
  reuse native terminal and editor libraries where appropriate. Not a
  requirement for ED/EX/VI or the 0.9 release.
  Reuse VI's language/document plugins and shared checking services
  where feasible. Alternatively implement Emacs-specific plugins in
  MACLISP, binding to the common native parsers, renderers, spelling
  and grammar libraries rather than duplicating those engines.
  Decide plugin API adaptation and Lisp bindings during post-0.9 design;
  do not require GNU Emacs Lisp compatibility or burden the 0.9 editor.
- [ ] BASIC - separately scoped native language interpreter/compiler.
- [ ] LISP - evaluate a native Lisp implementation, including historical
  PDP-10 MACLISP as a reference/port candidate; coordinate reusable
  runtime with the Emacs-like editor. Do not require two Lisp runtimes.
- [ ] FORTRAN - separately scoped native compiler/runtime; assess
  historic PDP-10 implementations, numeric semantics and RAM.
- [ ] Optional Midnight Commander-like two-panel file manager; reuse
  native file operations, LESS, ED/EX/VI and TERMCAP. No DIRED port.
- [ ] Siag-like native spreadsheet - separately installable post-0.9
  application. Use Siag Office (https://www.siag.nu/) as a functional
  reference; assess reusable non-GUI code and licenses rather than
  committing to a direct port. Agree cells/ranges, formulas, numeric
  functions, relative/absolute references, dependency recalculation,
  cycle/error handling, native save/load and delimited data exchange.
  Prefer sparse or disk-backed cell storage, bounded formula evaluation
  and incremental recalculation. Reuse native numeric, TERMCAP and
  Type 340 display libraries where appropriate; assess display and
  charting scope separately. No X11, mandatory Lisp runtime or modern
  office-format compatibility. Text processing belongs to VI plugins
  in phase 3, not a separate office word processor. Do not expand this
  into a general office suite without agreement.

- [ ] **Optional userspace overlays and shared TEXT:** outside the
  explicitly required DSH, DAS and KCC overlay work; after working
  self-hosted programs and measured DSH/KCC/editor memory,
  experiment with safe opt-in overlays and PDP-6 shared execution
  areas without growing KCORE's permanent footprint.

- [ ] **Runtime-selectable shared libraries (deferred):** design a
  common shared-library ABI with processor-specific implementations,
  initially the portable and optimized PDP-6 floating-point runtime.
  Select a compatible library at load time using trusted system CPU
  information (and the required integer ABI), then bind its exported
  symbols once. Keep only the selected implementation resident; do
  not link both bodies or add per-call CPU dispatch. Preserve the
  canonical DF representation and existing native71/raw72 ABI boundary.
  Reject incompatible libraries; permit an explicitly compatible
  portable variant when appropriate. Measure loader/binding overhead,
  shared code residency and per-process RAM before adoption; qualify
  selection, relocation, ABI compatibility and execution in emulators.
  Static architecture-specific linking remains the default until this
  optional facility is independently qualified. No new permanent
  KCORE machinery merely to support library selection.

## Detailed DSH worklist (phase 1)

The detailed DSH checklist retains its versioned historical checkpoints;
recheck them against current source.
The phase 1 schedule above governs all remaining tasks.

Authority: pdp10-doc/USER/DSH_DESIGN.MD and
DSH-TAPE-PROFILE-20261206-V7.MD. Completed evidence is in PROJECT-STATE.MD
and the versioned pdp10-doc reports; pre-consolidation detail is retained
in Git at d98cc543. Cross-project kernel gates belong to TODO.MD and kcore-todo.md;
toolchain and userspace gates belong to the roadmap above. Test fixtures
belong to daimos-testkit.

### Current checkpoint and constraints

V102 (GCC V322/V325) is the user-approved installed intermediate:
10233 initial words (includes origin, pinned1480-word parser window,
1024-word stack); normal/STRIP equal;356/356 guest probes PASS.
Ordinary PS11264. V103 legal pressure witness raw BRK12883, rounded
VM13312, SP9962; runtime gate FAIL. V104 installed versioned disk-root
snapshot, not regular source integration or release acceptance.
V108 full356/356 guest probes CLEAN; V107 PROCINFO fix corrects
post-BRK COMM/HALT. V114 private candidate: initial10180, parser
1446/1449, repeated V103 raw12208/VM12288 (PASS), distinct V111
raw12497/VM13312 (FAIL209 raw), both PS12288; focused14/14 and
native8/8 PASS. Full V114 guest suite and source integration open.
Independent runtime target <=12288 words remains; standard <=16 KW,
tape <=12 KW, eventual8 KW. No resource/stack-limit reduction.
See DSH-10KW-EVALUATOR-PARSER-20261208-V102.MD and
DSH-RUNTIME-ACCEPTANCE-20261208-V103.MD.

C first: new handwritten ASM only when >=50 percent savings in affected
code versus optimized equivalent C including helpers, positive net
linked saving, and semantic/speed qualification. Reuse existing native
helpers. Compiler/assembler bugs precede optimization; no workarounds.
RAM first, speed parity sufficient; compare linked TEXT/DATA/BSS,
heap, stack, actual rounded VM and whole-machine physical cost.
Preserve the frozen language, one compact executor, builtin-first
lookup, shell/script $0, all record and argument limits. No feature creep.

### P0. Correctness dependencies and release blockers

- [ ] Recheck native CAT/MAKE and KCC self-hosting image limit with the
  current source-linked shell; keep DSH_IMAGE_LIMIT=036000. Do not raise
  it to hide a compiler/folder defect. CAT/MAKE acceptance: phases 2 and 5 above.
- [ ] DSH-facing pipeline/MM/PI and DCS qualification under pressure,
  alternate roots and simultaneous CTY/DCS/GE. Kernel ownership:
  kcore-todo.md P0 and TODO.MD P3. Repair stale K01 test anchors
  v1688/v1704. V91 reproduced root-HALT fix is closed in its scope;
  use matched simulator. Test completion of input while STOPped,
  CONT, reap, FD/PID ownership, all four job slots and failed launch.
- [ ] Source-matched compiler regression gate: historical installed GCC V322 had
  an exact V99 rebind; use the current qualified compiler; full-system and native compact KCC
  acceptance remain. Toolchain ownership: phases 4 and 5 and the cross-project correctness gate.
- [ ] Requalify V90 regular READ repair in standard/tape, cooked partial
  line EOF, error/pressure. Preserve S6REC shared stdin/no read-ahead,
  private buffered SOURCE, READCHAR and actual TTY mode semantics.
- [ ] Integrate V102 compact sources in the regular build with proper
  script owner, alias and counted-state types, identical state layout
  across TUs, native helpers and library ownership. One executor/IR,
  retain portable generic parser diagnostics, standard/minimal switches.
  Qualify both full native GCC and KCC compact builds; no dead-entry
  assembly surgery as production source policy. Verify image/overlay
  manifests, worker compatibility and canonical frame validation.

### Feature phase (2026-12-08, V115)

Historical feature-phase checkpoint, superseded by the phase 1 order
above. Preserve all approved features already integrated through V193.
The active work is optimization and acceptance; do not add new language
features. Compiler/assembler correctness remains highest priority.
Keep all limits and the 12/16 KW release gates.

- [ ] V115 dynamic PS1/PS2: implemented in regular source and private
  V114-derived minimal candidate. Single-pass parameter expansion, virtual
  prompt-only PWD, empty/escaped templates, default fallback on failure.
  Minimal +101 TEXT total, initial10278 (+98), interactive429 (+3), no
  added BSS; standard completion redraw adds one state word. Exact V114
  object controls, normal/STRIP links, 18 host prompt cases, 16/16 GCC
  disk guest probes, 126016 ordinary expansion differential, regular GCC
  minimal/standard links and host PS2 redraw PASS. Remaining acceptance:
  full native KCC, standard guest and final tape/pressure/no-reload suite.

### P1. RAM-first optimization and acceptance

After the feature phase, resolve V111 distinct-operand runtime failure
before pursuing 8 KW. V114 passes repeated V103 but distinct V111
still exceeds raw ceiling by209 and rounded VM by1024. Keep both
witnesses, 1024 reserve and all resource limits. A 9 KW initial floor
(964 further linked words) is a proposed structural target, not a
substitute for independent runtime acceptance.

- [ ] P1.4 Scoped temporary arena/lifetimes: V108 dead parser-block
  reuse cuts free428->17 at peak; retain exact observer. Qualify cache
  growth, large-to-small lines, allocation failure, full occupancy,
  nested SOURCE and retained functions. Consider releasing dead capacity
  before failed-grow fallback. V106 upper split not combined; measure
  net effect before selection. Preserve ancestor pointers and atomicity.
  V114 reuses consecutive identical ordinary non-globbing IR tokens;
  do not reintroduce expensive full value search. Reduce distinct wide
  argv payload/lifetime (288-word growth in V111) without changing
  alias/glob/SHIFT/substitution semantics.
- [ ] P1.6 RUN staging: share dead ARGV storage for wide RUN, retain
  192-word wire limit and 48-word short scratch unless measured better.
  Capture text sink cannot overlap live RUN/input data. Avoid rerunning
  substitutions or losing expansion/alias/glob ordering.
- [ ] P1.2 Actual-length lexer/argument/path records: sparse quote masks
  (fixed48 words remain), compact unused capacity, preserve all64
  character codes, empty quote marker and32 tokens. Retain raw record
  format/canonical padding and direct packed primitives.
- [ ] P1.3 Type-dependent AST extent and P1.7 common compact IR: preserve
  V102 postfix representation, 16 active/8 stored nodes, exact function
  copies, direct offsets and one worker format. Improve reservation,
  compaction and shared decode/dispatch only for net RAM benefit.
  Prior rejected size trials are in PROJECT-STATE.MD; do not repeat
  without checking the underlying implementation/idea.
- [ ] Reduce executor TEXT (4877 V114) and parser TEXT/window (1446/1449):
  shared C paths, bounded counters, common diagnostics, compact command
  state. Direct pinned parser entries and INIT-only reservation in V114;
  investigate reclaiming remaining one-shot loader/dispatch code and
  consolidating command/job/TTY/RUN execution context. Preserve detailed generic diagnostic API; private parser only
  specializes the already-null diagnostic request. Review missing
  expected-command/redirect-target/unterminated quote context without
  compulsory catalogs or tape reads. Audit portable KCC SIXBIT compare.
- [ ] P1.5 General literal/data pooling and unused-library audit: retain
  correct immutable-object provenance, address identity and bytepointer/
  local/symbol relocations across DAS/DOBJ/P10FOLD/DLINK. General
  function GC only with proven linked saving and independent tests.
  Evaluate reusable libc/help/completion primitives; rejected V101
  sink variants regressed GCC speed, not selected.
- [ ] Whole-process high-water: raw BRK/live/free heap, VM rounding,
  physical MM, stack/overlay lifetime and instruction counts. Full64
  variables,8 aliases,4 jobs, wide24 argv/RUN, max SOURCE/function
  depth, branch/glob/loop/substitution and parser/resource exhaustion,
  32K/48K/64K pressure as supported. Verify no reload and real terminal
  regressions; keep 115 frozen-language probes plus current extensions.
  Measure line/child/prompt/wakeup latency and concurrent compiler/MAKE,
  swap, TEXT eviction, reclaim/compaction; use private test observers.
  V103 is a measured counterexample, not a worst-case bound.
- [ ] Prove <=12 KW minimal/tape runtime and <=16 KW standard incl.
  editor/history; then aim for8 KW. No initial-size-only release.
- [ ] Deferred full32K user system: measure DSH/LOGIN/ordinary command
  footprint and CTY-only boot after explicit lift of SIZEOPT.MD hold.
  Keep mandatory kernel-only tests separate; compute current total RAM
  deficit plus margin, not historic arithmetic estimates.

### P2. Regular boot media and overlay lifetimes

- [ ] Integrate matching DSH DXR/DSHOVL02 pair into regular D6FS,
  DTFS/TSFS boot packaging. Keep one-shot DSHINIT, pinned DSHPARSE,
  startup classification before environment import, no RAW on failed
  mandatory load. Script workers must not reserve interactive-only
  window. Preserve startup/continuation pointers and all manifest
  checks. V104 installed snapshot is not this source integration.
- [ ] Separate interactive-only prompt/input/editor/history/completion
  and login phase without duplicating engine; test minimal profile
  editor/history/completion off, profile switching and worker startup.
- [ ] Verify exact startup-only I/O in all final profiles, ordinary
  commands, repeated nested SOURCE/functions/loops and new -C/-S/file
  workers. Use V103 observer and v34 checker. Physical hardware/tape
  motion measurement not required; actual emulator DTFS/TSFS boots
  and scripts required. No writable scratch prerequisite.

### P3. Standard-profile interactive functions

- [ ] Integrate standard editor/completion pinned overlay after measuring
  multi-object TEXT/data/relocation, history ownership and discard hook
  (no-op until initialized); no optional pages for script workers.
  Login independent of terminal input, reserve/verify BRK before env,
  normal heap above pinned code, publish only after validation.
  No reload on TAB; standard completion stack/pressure qualification.
- [x] Bounded VI feature implementation: e,r,cw/dw,C/D in shared EDCORE V169;
  V170 shared EDCORE navigation actions j/k,/ ,?,n and DSH history
  literal search/recall integrated; one scan on disk miss, existing
  !PREFIX shares lookup, draft restored, no permanent state growth.
  Host14/14, cache and input regressions PASS, GCC/KCC SIMH/AAP line
  matrix PASS; GCC96K diagnostic DCS20/20 CLEAN. Standard initial19372
  fails unchanged gate, sampled20480; full standard acceptance open.
  V171 bounded u implemented via reusable pure checkpoint/restore in
  packed library, optional key_undo, grouped insert/cw/C, completion same
  path, history replacement invalidates, no redo. 34 caller stack words,
  DATA/BSS0; SIXBIT +227 TEXT, standard initial19607 gate rejected,
  diagnostic25/25 CLEAN, sampled21504. Packed/line native matrix and
  DSH input10/10, history19/19 PASS. Full release gates remain open.
  Reuse/optimize existing library
  primitives; do not copy private text operations into DSH or ED/EX/VI.
  Shared packed range erase/replace, single erase delegates to range,
  both formats, no new state/buffer. Host/GCC/KCC native matrix PASS,
  DSH input7/7. GCC SIXBIT library+line894 TEXT vs755 V168, DATA/BSS0;
  no full standard guest/overlay/size acceptance. Future fullscreen VI
  should reuse/extract terminal-independent motion/action logic.
  No EMACS/registers/macros/marks/text objects/visual mode/terminal
  database. Standalone editor and TERMCAP tasks are in phase 3 above.
- [ ] Discardable history: multiprocess append, damaged-tail reboot,
  eviction and pressure; consider bounded list/clear/prefix recall.
  Provider-level crash-atomic S6REC append <=31 words using existing
  128-word transfer workspace, durable payload before EOF, explicit
  committed/uncommitted/unknown outcomes, no ambiguous retry/truncate.
  Inject allocation/data/FCB/commit failures and concurrent writers;
  verify reboot, seven inline extents, map/FCB writes, metadata cost.
  V1 shadow-write/redundant-generation idea not accepted protocol.
  Generic D6FS ordered-growth repair separate; no DSH-only journal.
  V172 private explicit WRITE_WORDS record mode reuses D6FS ordered
  growth, 1..31 words, full span and provider/FD validation, exact count
  committed/-1 unpublished/-2 FCB outcome unknown. GCC96K guest6/6 CLEAN,
  GCC native outcome injection12/12 on SIMH/AAP; +48 resident TEXT and
  +17 D6FS MRES TEXT, no permanent data. Existing whole-block contract,
  no torn-media claim. V174 repairs KCC foldplus live incoming ABI AC
  guard; V175 complete hosted phase gate, 48 matrix cells and KINIT/KCORE
  links PASS on V174. Additional direct optimizer tests expose SP,
  live VREG, nonadjacent swap and operand dependency errors. V177 uses
  common allocator-range/liveness/adjacency/dependency guards; 224/224
  direct controls, V173 4/4, V172 provider outcomes 48/48, 48 native
  matrix cells and V66X 130/130 PASS. V178 independent clean build,
  complete hosted phase gate, old/new matrix 48/48 each, 24 exact linked
  images and equal AAP step totals. KINIT/KCORE and regular minimal DSH
  exact to installed old KCC. V172 private KCC96K guest6/6 PASS CLEAN
  with explicit compact DSH fixture and GCC witness. Working host KCC
  V178 installed; native bootstrap unchanged. V179 KCC-native contract
  and two-process writer guest7/7 CLEAN, 64 records/1984 words exact.
  V182 seven CPU HALT cut/clone-repair/reboot cycles CLEAN (zero block,
  map, summary, stage, first/last payload, FCB). Original EOF124 before
  publish, new EOF155 after publish; original disks preserved. V183
  seven-extents rejection/within-capacity/contiguous extension PASS,
  exact927 words, final seven extents/last length2. V184 applies exact
  V172 patch; all342 compared kernel/boot/libc sources match qualified
  snapshot. Source integration only; not torn-media immunity or full
  regular system release. V185 uses one SYS_WRITE_RECORD_APPEND per
  S6REC, validates the initial file via the append descriptor, never
  retries unknown outcomes, preserves valid prefix and RAM recall.
  Existing 16-entry/512-word cache and no permanent data increase.
  Host outcome/eviction tests and VI19/19 PASS, GCC heap-pressure
  SIMH/AAP PASS. GCC/KCC diagnostic29/29 each, identical 558-word
  history. V186 damaged suffix exact over two boots each6/6 CLEAN.
  V187 two CTY/DCS sessions, eight concurrent rounds each compiler,
  16 appended commands exact and old prefix intact; reboot recall PASS.
  Three-session CTY/DCS/GE first-command stall reproduced with old DSH;
  root cause and full pressure/release acceptance open. Source adopted,
  no install. Standard size still exceeds gate. No list/clear extension.
- [ ] Run source-matched editor/history/LOGIN and CTY/DCS/GE/DPY checks.
- [ ] Approved standard semantic completion (V144 follow-up):
  V188: all110 native/optional/external SIXMD pages normalized; strict
  source validator installed, 32 controls and native libhelp4/4 PASS,
  exact standard boot80 pages/3295 records/103 commands. Nine explicit
  classes and canonical optional/repeated operands. Ordinary OPTIONS or
  OPERANDS means unsupported semantic V1 grammar: decline descriptor,
  not infer. HELP renders both. Source preparation complete, no runtime
  descriptor generation/consumption yet. Existing HEAD count0 and DD
  unlimited failure-return defects recorded separately in PROJECT-STATE.
  V189 experimental generator/decoder source integrated, 92/110 pages,
  171 words; 18 declined. Source oracle and host/native controls pass
  with private GCC V190 correction, installed GCC v429 local-array DSE
  defect blocks qualification. See PROJECT-STATE and GCC TODO. No runtime
  link, package or ABI freeze at V189. V191 compiler fix now qualified,
  committed and installed (see PROJECT-STATE). V192 user-approved
  basename lookup; tolerate stale valid hints, no executable binding.
  Single name-indexed bundle64 entries/442 words, bounded binary-search
  reader, 83 keys and I/O/structural fault controls GCC/KCC x SIMH/AAP
  PASS. Host checker installed; explicit Make target works. No DSH link
  or root packaging yet at V192. V193 consumer linked and tested:
  policy bits from SIXMD ONCE/ANYWHERE headings (descriptor version2),
  context/option/operand/quote/escape/redirect and FD host controls;
  native descriptor/bundle/HELP12/12, actual GCC/KCC shell27/27 each
  on 96K disk kernel, CLEAN. Standard disk bundle packaging exact,
  minimal metadata excluded. Initial GCC21138, sampled VM22528/27648,
  BSS unchanged. No release; actual high-water/latency/pressure, worker
  exclusion and tape/overlay qualification remain open. No new language
  features planned before RAM-first optimization.
  SIXMD remains the authoritative source for documented semantic
  command-interface metadata, not a requirement for an executable. Extend
  the build-time validator/generator to derive compact versioned option
  and operand descriptors from anchored manual headings. Audit current
  manuals for explicit classes, optional/repeated operands and option
  values; do not infer classes from prose. Reuse descriptors with HELP
  and common option parsing where appropriate, without requiring metadata
  for ordinary command execution.
  DSH uses the command basename, then reads only its descriptor on
  demand. No executable freshness verification; installation maintains
  metadata. Completion never validates or executes the command. Complete valid options, required option values, positional
  operands and repeated operands. FILE,DIR,PATH,COMMAND,USER,DEVICE,
  PROCESS,NUMBER,STRING only; NUMBER/STRING have no name completion.
  PROCESS uses visible native process identifiers; no separate shell-job
  or variable completion in this feature. Use existing candidate/path
  streaming and lookup rules, no full resident index or candidate list,
  no helper process, no runtime SIXMD parse, no command-specific executable
  completion hooks. Missing, malformed or unsupported metadata
  disables metadata-driven completion; ordinary independent command/path
  completion and execution remain available. Structurally valid stale
  metadata is advisory and tolerated. Prefer 4-bit class codes;
  freeze the actual descriptor layout only after measuring consumers.
  Standard interactive profile only; minimal/tape and script workers
  carry no semantic-completion code/data. No code reload on TAB (metadata
  reads allowed). Test quote/escape and operator context, options and
  operands, ambiguity, failures and FD cleanup, GCC/KCC native execution,
  stack/RAM and TAB latency. Preserve 12/16KW release goals; the V193
  integration is now subject to phase 1 optimization and acceptance.

### Approved language extensions - implementation checkpoints and open acceptance

- [ ] V117-V122 native EXEC: implemented in regular/compact source.
  V2 close-on-commit mask, shared RUN packing, V1 compatible. V119 traced
  the inherited VM_NONE executive-continuation deadlock; V120 retains the
  transaction hold and protects the replacement startup vector across
  provider sleep. Forced 256K V1/V2 plain and block-compressed replacements
  PASS; 18 selector cases + 2 mutants, V121 real dispatcher/close-loop
  boundary test including sleep clobber and refusal + unsafe mutant PASS.
  Kernel object TEXT delta +46 versus pre-V117, unchanged BSS.
  V122 reserves private FDs >=3, preserves originally closed stdio, retains
  saved FILE on refused restore and aborts evaluation, no extra BSS. All
  eight stdio patterns + inherited FD7 native PASS; compact initial10788
  (+122), executor5378. V120 kernel96K V122 guest18/18 EXEC and7/7 FD CLEAN.
  V125 RUN omits absent standard mappings using one presence snapshot;
  compact initial10838 (+50), executor5428, unchanged BSS. All 16 actual
  RUN child cases (8 stdio patterns with/without stdout redirection, inherited
  FD7 and live script reader) PASS, EXEC18/18 and FD7/7 CLEAN. Shared
  history/completion ownership and host close-refusal tests PASS. Regular
  GCC/KCC standard links PASS; history-on GCC initial14330, live test
  blocked at DCS LOGIN before shell start (no history acceptance).
  Remaining real provider-failure/terminal shutdown acceptance, native
  history retry, full native compact KCC/tape/pressure and final
  regular integration.
- [x] P0 V123/V124/V126 host DLINK MRES-only output and DATA extent guard.
  V124 qualified and installed; V126 closes a reproduced 18-bit package
  DATA-length overflow, twelve boundary cases PASS. Both rebinds preserve
  all 2700 image/map pairs and 612 dependency links, 378 DXR cases including
  72 rejects, 126 independent MRES-only and 126 paired cases, 9 negatives.
  V126 installed atomically, V338/V124 backups retained. Three package
  build rules migrated; normal GCC96K build works. Tape diagnostics read
  actual MRES1 package plus two-bit map; reader129/18 mutants PASS. Legacy
  fixed-address physical trace replays require original matching fixtures.
  KCC changed concurrently during second link audit; exact historical
  object/log anchors retained, no new KCC qualification inferred.
- [ ] V116 COMMAND/WHENCE implemented: prefix bypasses target alias/function,
  retains builtin-first resolution; WHENCE/COMMAND -V report alias, builtin,
  function or first existing path without RUN. No DXR admission claim from
  STAT alone. Supports --, nested prefixes and external pipeline stages.
  Private V115-derived executor4877->5086 TEXT, initial10487 (+209),
  normal/STRIP verified and four hashes replayed. Real GCC compact and
  regular KCC monolithic96K disk21/21 each CLEAN; 30 host name cases and
  packed RUN suite pass. Remaining full native compact KCC/standard/tape/
  pressure and regular integration acceptance.
- [ ] V127 bounded GETOPTS: common libc/s6_getopt-v1.c/.h scanner,
  also included as a separate libc archive member. Borrowed SIXBIT views,
  zero heap/globals, groups, required arguments, --, unknown/missing errors.
  DSH adapter owns OPTIND/OPTARG/name publication and one offset word;
  successful user assignment/unset of OPTIND resets cursor. Native GCC/KCC
  SIMH/AAP scanner23/23, host23/23, compact GCC96K guest24/24 CLEAN,
  builtin34, regular GCC/KCC links and independent libc archive build PASS.
  Exact V125 control: scanner198 TEXT, executor5428->5762, BSS+1,
  initial10838->11412 (+574); rounded initial12288, sampled PS13312.
  Regular monolithic GCC13302/KCC16954; KCC exceeds the 16K target.
  Full profile/tape/pressure and compact KCC acceptance pending. Static
  library reuse is not a shared-runtime or RAM reduction. No installation.
  On resource failure returns2; multiple variable publications are not
  atomic. Later generated utility descriptors can use same scanner.
- [ ] V128 extended parameter expansion implemented with existing SIXBIT
  bracket syntax $[NAME:-WORD], :=, :+, :?. Lazy operands share the packed
  expansion engine and its quote masks, four bracket levels, 64-char word
  limit unchanged. := preserves export and resets OPTIND cursor; :? fails
  the command with status2, not the entire shell. Prompts retain read-only
  V115 syntax. Compact repeated-token sharing excludes bracket expansion
  to preserve assignment order. Exact V127 controls env336->716 TEXT,
  executor5762->5795 TEXT, no DATA/BSS increase, initial11412->11825 (+413).
  Real GCC96K guest24/24 CLEAN, host25/25, six legacy host suites including
  126016 ordinary expansion comparisons and18 prompt checks PASS. Regular
  GCC/KCC minimal links PASS, initial13648/17326; KCC still above16K.
  Full native profile/tape/pressure and nested stack high-water open.
  Already completed assignments are not rolled back after later failure.
  No install. Next native events/traps, bounded locals, BREAK/CONTINUE.
- [ ] V129 BREAK/CONTINUE implemented in regular/compact executor, optional
  positive level bounded by active loop depth. FOR/WHILE/UNTIL share normal
  control-flow unwinding; LIST/IF/AND/OR/NOT respect pending control. Correct
  existing RETURN/EXIT handling in loop condition. Function/SOURCE isolate
  caller loop depth; invalid level/outside loop returns2. Two BSS words,
  executor5795->5892 TEXT; initial11825->11924 (+99), rounded12288 unchanged.
  Exact V128 control, both overlay pairs verified; compact, regular GCC,
  regular KCC each26/26 native guest probes CLEAN on GCC96K kernel, builtin
  classification38/38. Regular initial13734/17428, PS samples15360/19456;
  compact PS13312. Full pressure/profile/tape and compact KCC remain open.
- [ ] Native EXIT/INT/TERM/HUP traps using native events, no shell-local
  async system. Kernel prerequisite V130/V131 implemented: owner-only
  PROCCTL EVENTMASK055, mask0..7/query010 in CRED bits32..34, zero added
  process words. GETEVENTS drains caught and nonfatal only. Default and
  mandatory fatal delivery preserved; accepted fatal wakes job-stopped
  private continuations without discarding MM stops/active provider I/O.
  WAIT/PIPE/TTY/SLEEP interruption; undispatched FS lease refusal; RUN
  default, failed EXEC retains mask, successful EXEC resets mask and
  tests pending default-fatal events before entering replacement. GCC/KCC
  kernel96K DCS7/7 each CLEAN, actual Ctrl-C, forced HUP session test PASS.
  Exact assembly object sizes +122 TEXT, DATA/BSS unchanged (not final
  folded-link delta). Full swap/physical provider acceptance remains open;
  legacy extracted regressions need preexisting fixture dependency repairs.
  V132/V133 DSH adapter implemented: TRAP EVENT FUNCTION / TRAP EVENT -,
  stable function slots, three BSS words, deferred safe-boundary dispatch,
  native RAW+SIGNALS for caught INT, interrupted WAIT retains live job,
  READ preserves target, EXIT once on normal finalization. V132 20/20,
  V133 24/24 real GCC96K guest probes CLEAN. Initial11924->12317 (+393),
  sampled PS14336. Negative EVENTMASK argument check added to kernel.
  Recursive event/substitution interruption and full pressure/tape/KCC
  acceptance remain open. No install or runtime reload.
- [ ] V134/V135 bounded LOCAL NAME [VALUE]: four locals per function,
  empty default, initially unexported, dynamic scope including SOURCE,
  duplicate declaration in frame/outside function/fifth local status2.
  Original descriptor and payload retained; two spare descriptor bits
  mark reserved local and hidden-on-UNSET, excluded from get/list/export.
  Allocation-free LIFO restoration of original value/export/OPTIND cursor.
  13-word frame plus saved frame pointer on native stack; one BSS pointer.
  V135 also preserves last file/SOURCE status at EOF (previous empty
  finalization reset it to0). Exact V133->V134->V135 controls, compact
  initial12317->12620->12621; exec6254->6544 TEXT, var261->274 TEXT,
  BSS+1. Eight native full-table/forced-failure combinations PASS;
  V135 GCC96K DCS37/37 CLEAN; regular GCC/KCC minimal links PASS
  initial14437/18249. Sampled PS14336, not high water. Full native stack
  pressure/profile/tape/compact KCC qualification open. No install.
- [ ] V136 READ NAME [NAME ...] implemented, up to 23 destinations and
  existing 64-char input limit; one name retains the entire line, multiple
  names split on SIXBIT space with trimmed remainder in final name.
  Validate all names before consuming; missing fields empty, no assignment
  on empty EOF/invalid record/overflow/interruption. Nonempty TTY ^D
  assigns partial line and returns1. Drain overlong TTY line. Stores are
  left-to-right; earlier successful stores survive allocation failure.
  Shared stdin S6REC/no read-ahead unchanged; private SOURCE unchanged.
  Kernel READCHAR now retains one-shot empty READY EOF after final byte
  of partial ^D, no extra per-TTY storage. Exact V135 control; exec6544->6714,
  compact initial12621->12791 (+170), no DATA/BSS increase. GCC96K guest
  37/37 READ +24/24 trap regression CLEAN, actual raw/cooked ^D, multi-name
  caught TERM preserves targets; host22/22 and packed-reader regression
  2896 cases each in full and packed-only. Regular GCC/KCC minimal links
  PASS initial14609/18433. Sampled PS14336, no high-water proof. Full
  standard/tape/compact KCC/pressure qualification open; no install.
- [ ] V137-V145 ordered FD redirection: 2>, 2>>, 2>&1, 1>&2, at most
  three operations in source order. V144 shared-cursor patch integrated
  into five regular source files in V145, byte-identical tested source.
  Ordinary DUP/DUP2/RUN retain independent offsets unless explicitly
  promoted via SYS_DUP2_SHARE_CURSOR; same two-word FILE descriptor,
  three-word dynamic cursor, one MM extent, no permanent DATA/BSS.
  DSH promotes file redirections and explicit duplication sources.
  Integrated FILE baseline +29 cases each GCC/KCC x SIMH/AAP PASS;
  K02 v1722 actual commit/drop extraction and both mutants PASS.
  Fresh integrated GCC96K build; real MM/D6FS7/7 (160 reuse cycles),
  compact DSH31/31 CLEAN. Compact initial14531, sampled PS16384;
  FILE +142 TEXT. Native feature implemented; full regular DSH runtime,
  KCC kernel, pressure/STOP/CONT/physical refusal and release acceptance
  remain open. Other historical extraction fixtures not all requalified.
  No install or commit.
- [ ] V138 limited history substitution implemented when history enabled:
  whole primary-prompt line !!, !1..16 by recency, !PREFIX; one pass,
  prints and saves expanded line; no script or PS2 expansion. History-only
  GCC override with minimal harness12/12 CLEAN; all-profile qualification open.
- [ ] V139 bounded literal here-doc implemented: one per physical command
  line, last << DELIM, max8 S6REC words including headers (42 chars in a
  single line), prefill one native pipe, no additional writer or persistent
  state. Reject overflow, drain through delimiter. Compact GCC96K17/17 CLEAN.
  V147/V148 regular background group now uses the same validated postfix
  0137 wire as compact, preserving literal here bodies and export-only
  group state. Active subtree materialization preserves SOURCE budget.
  Both receivers drain the promised body on allocation refusal; host
  8/8 each. GCC96K regular diagnostic and compact 32/32 each CLEAN.
  V149 integrates explicit SYS_WRITE_PIPE_NOEVENT for control writes:
  broken reader returns -1, ordinary PIPE still fatal. Kernel +12 TEXT,
  compact +1 TEXT; no DATA/BSS/descriptor growth. Native7/7 CLEAN,
  compact regression32/32 CLEAN, V150 immediate receiver-death injection
  11/11 CLEAN; both exact host transport suites10/10. Regular V149 gate
  rejects16713 initial; regular diagnostic32/32 CLEAN with background
  SOURCE output redirected and checked after WAIT (first fixture suffered
  TTY output/input interleaving). General indirect descendant cancellation,
  full profile/KCC/pressure and terminal interleaving remain open.
- [ ] V140 builtins/functions in pipelines implemented with isolated native
  RUN snapshot (no extra control pipe or kernel ABI), includes visible vars,
  export, aliases, functions, positional view, status/option cursor. Counted
  full-word chunks, total existing 192-word RUN bound, reject oversize before
  launch. Worker ordinary child commands inherit process group, no inherited
  jobs/traps/locals restoration. V146 nested foreground stages inherit
  worker group, exact PID WAIT and direct child cancellation, 18/18 and
  12/12 native CLEAN plus 4 host cases. Background inside pipeline worker
  remains refused. V151 private connected-subtree TERM prototype:
  two-pass bounded parent walks, mandatory deferred TERM, native GCC96K
  7/7 CLEAN twice (stopped/catching leaf, sibling isolation, invalid root,
  atomic cross-domain refusal). +101 TEXT, no permanent state growth.
  V152 private replacement: explicit inherited SYS_RUN_SCOPED bit in
  CRED, defer EXIT until all direct children fully finalize (transitive),
  retain scoped parent for zombies, mandatory deferred TERM, old INIT
  adoption unchanged. Late RUN publication fatal gate before FD refs.
  Native GCC96K7/7 twice CLEAN including EXEC and unmarked adoption;
  SIMH/AAP actual RUN publication5/5 each and two detected mutants.
  +91 TEXT total, zero per-process/static words. Not integrated: need
  mandatory scoped-root cancellation, DSH background lifetime policy,
  scope permission review and real suspended RUN/pressure qualification.
  V153 private mandatory direct scoped-root cancel implemented (+43 TEXT),
  native7/7 twice CLEAN, explicit lifetime survives domain change while
  normal TERM remains denied. V154 private scoped stage/group DSH exact
  PID cleanup, normal compact45/45 + group12/12 CLEAN. V155 private local
  background supervisors inherit outer pgrp, atomic complete shell-state
  snapshot + validated postfix body, WAIT/JOBS/%slot, normal worker exit
  cancels unwaited jobs, FG/BG inside worker return126. Compact and regular
  native20/20 and22/22 each CLEAN, initial14734/16854; +134 kernel TEXT
  vs V149, no extra permanent state. 8-file integration patch checked,
  not applied. V156 refusal cleanup WAITs all accepted then refused
  exact PIDs, host8/8 PASS, +18 TEXT, initial14752; KCC96K kernel scope
  witness7/7 CLEAN with GCC compact fixture. V156 jobs22/22 CLEAN once,
  but unexpected ROOT HALT004370 reproduced in reduced V157 two-job
  probe; history proves DSK read PI5 CONI001105004020 (DRL), request
  event-1, return-5, D6FS block read failure. V158 reproduces on V155
  and V156; actual DRM PI2 DONE/wakeup delays DCT PI3 691 units. V160
  driver-only fix integrated: PDP6 DRM PI4 shared chain, active+PIA guard,
  +6 DRM TEXT, KCORE unchanged, native DMA/guard/AC/watchdog PASS;
  V155/V156 each18/18 CLEAN (24 pairs, no DRL); unguarded mutant fails.
  V159 unguarded intermediate timeout after four successful pairs open;
  independent live kernel/KCC/KA10 regression remains. Root fail-stop
  unchanged. V155 full jobs control22/22 CLEAN. Review pipeline scope/cross-domain policy,
  real late RUN, STOP/CONT, swap, physical close/MM refusal, pressure,
  full KCC DSH and release qualification still open. V156 private patch
  git apply --check PASS. V166 fresh GCC/KCC96K snapshot with V160 fix:
  actual MonitorFS SWAP state before normal EXIT and mandatory cancel,
  both7/7 CLEAN, descendant slots/pipe EOF/FILE and process counts,
  sibling isolation, EXEC, caught TERM, stopped leaf; actual parent BRK
  growth6144 normal,16384/18432 forced, three SWAP observations each.
  V167 exact eight-file V156 patch integrated, byte-identical to snapshot.
  Physical backstore/MM refusal and exact extent audit, actual late RUN,
  full profile/KCC DSH and release qualification remain open.
  Compact native GCC96K16/16 CLEAN, V138+V139 regressions34/34 CLEAN;
  V141 fixes compact alias pair serialization; final native bounds39/39
  CLEAN (aliases, nested functions, oversized snapshot and partial launch
  cleanup). Compact initial14530, sampled PS16384. V140 regular GCC size gate fails17016,
  KCC links above limit; regular functional and pressure/job-control tests
  remain open. No install. Planned language implementation complete in
  regular sources V167: worker-local background jobs and scoped cleanup;
  shared regular-file offsets V145; here group V148. Interactive editor,
  history and semantic completion next; full release gates unchanged.
  No optimization begun.
  Advanced job refs %+/%-, full LOCAL/TYPESET, exported functions, advanced
  globs, nested substitution and full CSH/KSH are still non-goals.

### Release gate

- [ ] Reconfirm current probe inventory and actual source-linked
  CAT/MAKE, CTY/DCS/GE dependencies; do not publish stale counts.
- [ ] Synchronize DSH.SIXMD, USER/DSH.MD and USER/DSH_DESIGN.MD;
  complete current-source host/guest/pressure/profile/tape and clean
  shutdown evidence. Intermediate checkpoint is not final acceptance.
