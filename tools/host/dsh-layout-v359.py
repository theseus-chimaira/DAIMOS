#!/usr/bin/env python3
"""Reproduce V342's closed-C minimal DSH frame and startup layout.

Reuse the V300/V301 frame passes; only reorder existing generated bodies.
Inputs are built by the normal userspace recipes, never cached research DXRs.
The ordinary non-minimal link does not use this layout.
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


def receiver(source):
    names = ('check', 'pf62_validate', 'dsh_pipe_count_v239',
             'dsh_pipe_next', 'dsh_pipe_vector_v213', 'dsh_pipe_unpack_v214',
             'dsh_pipe_receive_v313', 'dsh_pipe_load_functions',
             'dsh_ir_receive_v313')
    chunks = []
    for name in names:
        m = list(re.finditer(r'^' + name + r':\n', source, re.M))
        if len(m) != 1:
            raise ValueError('receiver entry changed: ' + name)
        start = m[0].start()
        end = re.search(r'^(?:[A-Za-z_][A-Za-z0-9_]*:|\s*\.(?:globl|text|data|bss)\b)',
                        source[m[0].end():], re.M)
        stop = m[0].end() + end.start() if end else len(source)
        block = source[start:stop]
        if re.search(r'^\s*\.(?:globl|text|data|bss)\b', block, re.M):
            raise ValueError('receiver block changed: ' + name)
        chunks.append(block)
        source = source[:start] + source[stop:]
    pos = source.rindex('\t.bss')
    return (source[:pos] + '\t.data\n\t.globl dsh_receive_begin_v313\n'
            '\t.globl dsh_receive_end_v313\ndsh_receive_begin_v313:\n' +
            ''.join(chunks) + 'dsh_receive_end_v313:\n' + source[pos:])


def login(source):
    start = source.index('dsh_s6_literal:\n')
    stop = source.index('%LLC2:\n', start)
    chunk = source[start:stop]
    source = source[:start] + source[stop:]
    start = source.index('%LLC4:\n')
    chunk += source[start:]
    source = source[:start]
    if not all(name + ':' in chunk for name in
               ('dsh_login_profile', 'dsh_login_profiles',
                'dsh_interactive_enter_tty', 'dsh_interactive_begin')):
        raise ValueError('login layout changed')
    return (source + '\n.data\n.globl dsh_login_begin_v314\n'
            '.globl dsh_login_end_v314\ndsh_login_begin_v314:\n' + chunk +
            'dsh_login_end_v314:\n')


def initializer(source):
    if source.count('\t.text\n') != 1:
        raise ValueError('initializer layout changed')
    return (source.replace('\t.text\n', '\t.data\n\t.globl dsh_init_begin_v305\n'
                           'dsh_init_begin_v305:\n') +
            '\n.data\n.globl dsh_init_end_v305\ndsh_init_end_v305:\n')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--map', type=Path, required=True)
    p.add_argument('--fold', type=Path, required=True)
    p.add_argument('--linker', default='dlink')
    p.add_argument('--fold-tool', default='p10fold')
    p.add_argument('objects', nargs='+', type=Path)
    args = p.parse_args()
    root = Path(__file__).resolve().parent
    # The only objects admitted to the existing native71 frame passes.
    c_names = {'u', 'text_direct_v331', 'dsh_s6', 'dsh_s6_text_v257',
               'dsh_lex', 'dsh_postfix_parse_v197', 'dsh_env', 'dsh_heap',
               'dsh_exec', 'dsh', 'dsh_interactive', 'dsh_init'}
    objs = [q.resolve() for q in args.objects]
    c_objs = [q for q in objs if q.stem in c_names]
    if {q.stem for q in c_objs} != c_names:
        raise ValueError('incomplete closed-C DSH input')
    tmp = Path(os.environ.get('TMPDIR') or str(Path.home() / 'tmp'))
    tmp.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='dsh-layout-v359.', dir=tmp) as name:
        work = Path(name)
        write_list(work / 'c.list', c_objs)
        run(sys.executable, root / 'p10frame-share-v300.py', work / 'c.list',
            work / 'frame300', '--mode', 'both', '--closed-c-domain')
        run(sys.executable, root / 'p10frame-extend-v301.py',
            work / 'frame300/objects.list', work / 'frame301',
            '--mode', 'all', '--closed-c-domain')
        lookup = {re.sub(r'^\d\d-', '', q.stem): q for q in
                  read_list(work / 'frame301/objects.list')}
        for unit, layout, transform in (
                ('dsh_exec', 'dsh_exec_layout_v313', receiver),
                ('dsh_interactive', 'dsh_interactive_layout_v314', login),
                ('dsh_init', 'dsh_initdata_v306', initializer)):
            source = work / (layout + '.s')
            source.write_text(transform(lookup[unit].with_suffix('.s').read_text()))
            dest = source.with_suffix('.dobj')
            run('das', '-F', '-C', '-O', dest, source)
            lookup[unit] = dest
        objs = [lookup[q.stem] if q in c_objs else q
                for q in objs if q.stem != 'dsh_init']
        objs.extend(lookup[n] for n in ('p10frame_helpers_v300',
                                       'p10frame_small_v301', 'dsh_init'))
        fold, image, mapping = (work / n for n in ('dsh.fold', 'dsh.dxr', 'dsh.map'))
        with (work / 'fold.log').open('w') as log:
            run(args.fold_tool, '-m', '1', '-P', fold, *objs,
                stdout=log, stderr=subprocess.STDOUT)
        run(args.linker, '--strip-unused', '--daimos-uuo-relax', '-b', '020',
            '--fold-plan', fold, '-o', image, '-M', mapping, *objs)
        # Preserve the existing V342 build-time adjacency check.
        syms = {n: int(v, 8) for n, v in
                (line.split() for line in mapping.read_text().splitlines())}
        _, h, _ = struct.unpack('<3Q', image.read_bytes()[:24])
        if not (syms['dsh_receive_end_v313'] == syms['dsh_login_begin_v314'] and
                syms['dsh_login_end_v314'] == syms['dsh_init_begin_v305'] and
                syms['dsh_init_end_v305'] == syms['dsh_heap_reserve_v276'] ==
                0o20 + (h >> 18) and not h & 0o200000):
            raise ValueError('non-PURE startup/heap adjacency changed')
        for src, dst in ((fold, args.fold), (mapping, args.map), (image, args.output)):
            dst.parent.mkdir(parents=True, exist_ok=True)
            new = dst.with_name(dst.name + '.new')
            shutil.copyfile(src, new)
            new.replace(dst)


if __name__ == '__main__':
    main()
