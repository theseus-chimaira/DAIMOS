#!/usr/bin/env python3
"""Link DSH with the existing native71 frame sharing passes.

Minimal retains its established PURE startup layout. Standard retains
normal image order and runtime archives. The
standard frame pass excludes the executor's inline assembly.
Inputs are rebuilt by the normal userspace recipes.
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile


def run(*args, **kw):
    subprocess.run([str(x) for x in args], check=True, **kw)


def read_list(path):
    return list(map(Path, path.read_text().splitlines()))


def write_list(path, entries):
    path.write_text(''.join(str(p) + '\n' for p in entries))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--map', type=Path, required=True)
    p.add_argument('--fold', type=Path, required=True)
    p.add_argument('--profile', choices=('minimal', 'standard'),
                   default='minimal')
    p.add_argument('--linker', default='dlink')
    p.add_argument('--fold-tool', default='p10fold')
    p.add_argument('objects', nargs='+', type=Path)
    args = p.parse_args()
    root = Path(__file__).resolve().parent
    # Explicitly admit only the existing compiler-generated DSH domain.
    # Standard retains the full packed reader and optional interactive C
    # modules. Never transform its inline-assembly executor or archives.
    common = {'u', 'dsh_s6', 'dsh_s6_text', 'dsh_lex',
              'dsh_postfix_parse', 'dsh_env', 'dsh_heap', 'dsh',
              'dsh_interactive', 'dsh_init', 'regsix-glob'}
    if args.profile == 'minimal':
        required = common | {'text_direct', 'dsh_exec'}
        allowed = required
    else:
        required = common | {'text', 'dsh_regex', 'regsix-comp',
                             'regsix-exec', 'regsix-capture'}
        allowed = required | {'edcore_line_s6',
                              'dsh_complete', 'dsh_semantic'}
    objs = [q.resolve() for q in args.objects]
    c_objs = [q for q in objs if q.suffix == '.dobj' and q.stem in allowed]
    if not required <= {q.stem for q in c_objs}:
        raise ValueError('incomplete closed-C DSH input')
    if args.profile == 'standard' and not any(
            q.stem == 'dsh_exec' for q in objs):
        raise ValueError('missing standard DSH executor')
    tmp = Path(os.environ.get('TMPDIR') or str(Path.home() / 'tmp'))
    tmp.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='dsh-layout.', dir=tmp) as name:
        work = Path(name)
        write_list(work / 'c.list', c_objs)
        run(sys.executable, root / 'p10frame-share.py', work / 'c.list',
            work / 'frame-shared', '--mode', 'both', '--closed-c-domain')
        run(sys.executable, root / 'p10frame-extend.py',
            work / 'frame-shared/objects.list', work / 'frame-small',
            '--mode', 'all', '--closed-c-domain')
        lookup = {re.sub(r'^\d\d-', '', q.stem): q for q in
                  read_list(work / 'frame-small/objects.list')}
        fold, image, mapping = (work / n for n in ('dsh.fold', 'dsh.dxr', 'dsh.map'))
        helpers = [lookup[n] for n in ('p10frame_helpers', 'p10frame_small')]
        if args.profile == 'minimal':
            objs = [lookup[q.stem] if q in c_objs else q
                    for q in objs if q.stem != 'dsh_init']
            objs.extend(helpers + [lookup['dsh_init']])
            # The zero-size heap marker must follow all BSS owners.
            marker, = [q for q in objs if q.stem == 'dsh_heap_padding']
            objs.remove(marker)
            objs.append(marker)
        else:
            # Preserve the ordinary standard object order, except for
            # appending the shared frame helpers before runtime archives.
            objs = [lookup[q.stem] if q in c_objs else q for q in objs]
            libraries = [q for q in objs if q.suffix == '.a']
            objs = [q for q in objs if q.suffix != '.a'] + helpers
        with (work / 'fold.log').open('w') as log:
            run(args.fold_tool, '-m',
                '1' if args.profile == 'minimal' else '2',
                '-P', fold, *objs, stdout=log, stderr=subprocess.STDOUT)
        flags = ['--strip-unused', '--daimos-uuo-relax']
        if args.profile == 'minimal':
            flags.insert(0, '--pure')
        else:
            objs.extend(libraries)
        run(args.linker, *flags, '-b', '020', '--fold-plan', fold,
            '-o', image, '-M', mapping, *objs)
        # Both flat profiles lend the gap below the EXEC stack to the heap.
        syms = {n: int(v, 8) for n, v in
                (line.split() for line in mapping.read_text().splitlines())}
        _, h, _ = struct.unpack('<3Q', image.read_bytes()[:24])
        if syms['dsh_heap_padding'] != 0o20 + (h >> 18) + (h & 0o77777):
            raise ValueError('heap padding is not at exclusive BSS end')
        if args.profile == 'minimal' and not (h & 0o200000):
            raise ValueError('minimal image requires PURE')
        for src, dst in ((fold, args.fold), (mapping, args.map), (image, args.output)):
            dst.parent.mkdir(parents=True, exist_ok=True)
            new = dst.with_name(dst.name + '.new')
            shutil.copyfile(src, new)
            new.replace(dst)


if __name__ == '__main__':
    main()
