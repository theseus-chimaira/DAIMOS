# makedepend DAIMOS port status — 2026-10-09

Upstream: X.Org makedepend 1.0.10, from
https://xorg.freedesktop.org/releases/individual/util/makedepend-1.0.10.tar.xz
The imported implementation and original COPYING are retained without
claiming that the original host-side Unix API is implemented by DAIMOS.

The portable host reference builds and scans includes. Native compilation is
currently BLOCKED by missing DAIMOS libc/PDP-6 interfaces, including
`fcntl.h`, `unistd.h`, `signal.h`, POSIX fd/stat interfaces, and a working
stdio implementation. The KCC self/include headers are compiler interfaces,
not evidence that all routines are implemented in the native libc.

Native port decisions, implementation requirements and acceptance work
are now maintained in [TODO_USERSPACE.MD, phase 5](../../TODO_USERSPACE.MD).
The host reference remains useful even if dependency extraction is
implemented through KCC instead of porting upstream unchanged.

The included Makefile intentionally exposes only the tested host reference.
