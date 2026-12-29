# DAIMOS RAM and execution-cost policy

The fixed-KCORE size-only campaign is closed. Retain the approximately
9.5 KW production baseline; correctness and release qualification take
priority. No 8K/9K gate, artificial padding, feature removal or forced
MRES extraction. Existing independent architectural limits remain.

## Optimization goal: zero register spills

Eliminate register spills in the kernel and userland under the current
ABI. Shorten live ranges, reuse computed values and avoid carrying
unneeded state across calls. Preserve correctness, features and
reentrancy. Do not hide spills in globals or explicit scratch storage.

Use allocator dumps to locate candidates and inspect generated code to
confirm spill stores and reloads. Count required argument slots, local
objects and callee saves separately. An unassigned pseudo alone does
not prove a spill. Include functions without calls in the review.

Retain the baseline for each supported build. Require passing tests and
no regression in RAM, code size or execution time. Record unresolved
spills and unmeasured paths. Close the goal only after confirming zero
spills across the kernel and userland.

## Measure actual cost

Use identical source, compiler, linker, machine, RAM and feature profile
when comparing alternatives. Report separately:

- Linked TEXT, DATA, BSS and fixed KCORE; selected MRES and combined
  resident configuration, not all available packages.
- Transient KINIT, boot stack and actual high-water/placement; process
  u-area, APR alignment/rounding, private memory, heap and stack.
- Actual free memory, largest extent, allocator overhead, fragmentation,
  persistent and transient storage/cache ownership.
- Native execution cost after RAM equivalence; disk size is secondary.

Prefer common code and data layout, elimination of dead state and
unnecessary work, shared library leaves and safe source-level folding.
Use the existing P10FOLD/DLINK relocation and control-flow safeguards.
For possible P10OBJOPT changes, establish existing Policy applicability
before adding verification. Do not exchange fixed RAM for greater
configured or live RAM merely to improve a headline metric. Do not move
mandatory EXEC/RUN or interrupt entry points into removable services.

Measure functional regressions with current sources. Preserve code,
ABI, ownership, failure atomicity and interrupt ordering; fix compiler
or assembler defects, not generated-code symptoms. No new size-only
campaign is authorized. User-space RAM/DSH goals and utility-specific
C/assembly rules are in TODO_USERSPACE.MD; kernel measurement work is
in TODO.MD. Current baseline is in PROJECT-STATE.MD. Historical
candidate lists, cold-path estimates and rejected experiments are in Git.
