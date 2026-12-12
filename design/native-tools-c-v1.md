# Native C replacements for the optional assembler tools

The 18 unique tools are ordinary independently linked native executables:
TR UNIQ REV OD ASCII2SIX SIX2ASCII DIS DXRINFO BENCH CPUSPEED ARGS SLEEP
YES FACTOR PRIME RAND SUM CRC. `userland/exec/native_tools.c` selects one
implementation at compile time. There is no runtime command dispatcher.

The userland build, public manual manifest, and full D6FS boot executable
manifest include all 18 under `/SYSTEM/EXEC`. The reduced TSFS root retains
its existing curated command set. The optional ASMUTILS sources, native
Makefile, duplicate commands and optional manual fallbacks are removed.
Main ECHO, FALSE, MKDIR, MV, RMDIR, SORT, TOUCH and TRUE remain unchanged.

The actual previous `.S` implementations and SIXMD pages were inspected
before removal. Notable contracts retained:

- ARGS prints argv[0], with indexes beginning at zero.
- TR uses the first matching source position; missing destination positions
  leave characters unchanged. There are no range or deletion options.
- REV, TR, UNIQ and SIX2ASCII reject records over 120 characters. Empty
  records are significant. UNIQ ignores unused payload padding.
- ASCII2SIX drops CR, splits at LF, preserves empty lines and a final nonempty
  line, and truncates each line to 120 characters. Conversion uses the low
  seven input bits and subtracts SPACE modulo 64, without case folding.
- SIX2ASCII writes character streams with CRLF. CRC reads character streams;
  its initial state is 0xffff, polynomial 0x1021, no final XOR. Regular files
  in this OS support word I/O; use pipes or terminals for character I/O.
- OD and DIS consume words, print 12-digit octal values and six-digit offsets.
  DIS prints numeric fields, including six digits for each small field.
- DXRINFO reads two V1 header words, checks magic 0447062, and prints header
  fields only. Its relocation count is ceil(image_words / 36).
- SUM wraps at 36 bits. RAND accepts an octal seed and decimal count and uses
  `state = (state * 040715 + 1) & 0777777777777`.
- FACTOR and PRIME accept 0 through 262143. FACTOR prints 0 and 1 unchanged;
  PRIME identifies them as composite and returns 2 for invalid input.
- BENCH defaults to 100000 iterations. CPUSPEED uses batches of 1000. Their
  volatile C counters prevent loop removal. TIME36 timing is coarse, in
  multiples of 60 ticks, with modulo-day subtraction across midnight.

Numeric overflow is rejected rather than wrapping the old argument parsers.
SLEEP rejects values beyond 2184 seconds before multiplying, respecting the
kernel's 0377777-tick limit. BENCH zero performs zero increments. YES stops
with status 1 on output failure. Output, read and close errors propagate.

No heap allocation or temporary files are used by the utilities. Shared
`u_text_getpacked_fd` reads exactly one record without consuming the next
pipeline record, and `u_write_words_all` handles short writes. Word tools
read bounded 16-word batches. Packed records use at most 21 words, with
20 additional words for UNIQ's previous payload. The packed libc text object
is linked only into tools that read S6REC. All source is ASCII and C89 syntax.

## Validation

With the installed PDP10_PREFIX tools on PATH:

```
make -C userland native-tools
make -C userland native-tools COMPILER=kcc BUILD_ROOT=/tmp/native-tools-kcc
make -C userland native-tools-host-check
```

The host check defaults TMPDIR to HOME/tmp; this restricted session explicitly
used TMPDIR=/tmp because HOME/tmp is outside its writable roots. It compiles
all 18 selections as C89 with pedantic, Wall, Wextra and Werror, using the real
libc C sources and syscall fixtures. It covers numeric boundaries, exact
formats, the CRC reference vector, word checksum overflow, midnight wrap,
empty and malformed records, 120/121-character boundaries, changing UNIQ
record sizes, short reads/writes and injected I/O failures. It does not
substitute for guest execution.

All 18 DXRs compile, assemble, link and pass dxrcheck with both installed GCC
and KCC. GCC image sizes are 821..1167 words; KCC sizes are 1025..1560 words.
`manual-check` passes. Adapted sibling testkit tests pass native inventory
(95 public pages), profile inventory (97 main pages plus four external pages),
35 profile rejection/acceptance controls, 84 descriptors plus malformed and
oversized descriptor controls, and recursive RM structural coverage.

Guest execution was blocked before reaching the simulator:

- Standard GCC DSH: image 044261, BSS 000352, initial VM 19883 words.
- Minimal GCC DSH: image 036324, BSS 000351, initial VM 16845 words.
  Both exceed the existing 16K initial VM and/or 036000 image checks.
- KCC minimal boot: existing DTFS MRES link reports
  `LH18 relocation needs fixed-base DXR linking` at `dtfs-mres.dobj`.

No size checks were bypassed and no compiler workarounds were introduced.
Session logs: `/tmp/daimos-native-build.log`, `/tmp/daimos-native-kcc.log`,
`/tmp/daimos-native-host.log`, `/tmp/daimos-native-image.log`,
`/tmp/daimos-native-minimal.log`, `/tmp/daimos-native-guest.log`,
`/tmp/daimos-native-profile.log`, `/tmp/daimos-native-descriptors.log`.

The sibling testkit is readable but outside this agent's permitted write
roots. `tools/tests/daimos-testkit-native-tools.patch` contains ten prepared
updates: existing runtime, storage, RM, manual and TTY checks are retained
and adapted to native paths, and a host regression entry point is added.
The runtime test also checks conversion round trips and exact RAND, FACTOR
and YES results. Staged versions were checked under
`/tmp/daimos-testkit-native-tools`. Matching updates subsequently appeared
in the sibling through concurrent work, including its own host fixtures;
those files were preserved and their host, inventory and RM tests verified
directly. The saved patch is a review artifact and must not be applied again
to that already-updated working tree. No existing useful test file is deleted.

## Dhrystone feasibility only

A separate C Dhrystone port appears feasible with the existing allocation,
string and integer output support, but is not implemented or qualified here.
A credible result needs a sufficiently long calibrated run to overcome
TIME36's one-second resolution, verified final benchmark state, explicit
compiler/optimization settings and identification of the 36-bit integer ABI.
BENCH and CPUSPEED are coarse diagnostics and do not claim Dhrystone scores.
MKSWAP and an online packer remain outside this change.
