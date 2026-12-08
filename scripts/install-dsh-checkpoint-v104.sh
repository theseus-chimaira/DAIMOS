#!/bin/sh
# Install the explicitly approved V102 intermediate checkpoint, not a
# production release. The matched media must have passed the smoke test.
# Usage: pair-directory smoke-directory bootstrap simulator
set -eu
: "${PDP10_PREFIX:?}"
export TMPDIR=${TMPDIR:-$HOME/tmp}
[ "$#" = 4 ] || exit 2
python3 - "$PDP10_PREFIX" "$@" <<'PY'
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

prefix,pair,smoke,bootstrap,simulator = map(lambda x: Path(x).resolve(),sys.argv[1:])
expected = {
    pair/'dsh.dxr': 'd498bf86a054f0d4695e3d2dd0adf075e120fd326384e2a368519804815e8899',
    pair/'DSHOVL02': 'b70ce3ac7db3e804b44d1cea31fd75ff210fce345f51982fd90aeb372eca3c8b',
    bootstrap: 'd63123bc8580c84df72389b6c90dfa355855f3bd1eb9b83f9c1c3a1339c5cca4',
    simulator: '74e47b7d6c5400647187c0cc9e28bf3d61f10d84281b1f84e88548d6922ea1fe',
}
for path,digest in expected.items():
    assert hashlib.sha256(path.read_bytes()).hexdigest() == digest, path
results = (smoke/'run/results.tsv').read_text().splitlines()
assert len(results)==5 and all(s.startswith('PASS\t') for s in results)
assert any(s.startswith('PASS\torderly-halt\t') for s in results)
assert 'state=CLEAN' in (smoke/'postflight.log').read_text()
assert int((smoke/'dsh-vm-words.txt').read_text()) == 11264
parent = prefix/'share/daimos'
parent.mkdir(parents=True,exist_ok=True)
dest = parent/'dsh-v102-20261208'
if dest.exists() or dest.is_symlink():
    raise SystemExit('refusing to overwrite '+str(dest))
with tempfile.TemporaryDirectory(prefix='.dsh-v102-install-v104.',dir=parent) as temp:
    stage = Path(temp)/'checkpoint'
    stage.mkdir()
    for name in ('dsh.dxr','DSHOVL02','dsh.map'):
        shutil.copy2(pair/name,stage/name)
    shutil.copy2(bootstrap,stage/'stage1-dsk.pt')
    shutil.copy2(simulator,stage/'pdp6-v40')
    # Preserve the sparse disk representation and never boot the installed
    # master media directly. The launch script copies it into TMPDIR.
    for name in ('media','extra-media'):
        subprocess.run(['cp','-a',str(smoke/name),str(stage/name)],check=True)
    ini = (smoke/'boot.ini').read_text()
    ini = ini.replace(str(bootstrap),'@CHECKPOINT@/stage1-dsk.pt')
    ini = ini.replace(str(smoke),'@RUN@')
    import re
    ini = re.sub(r'(?m)^attach -q dcs0 \d+$','attach -q dcs0 @DCS@',ini)
    ini = re.sub(r'(?m)^attach -q ge0 \d+$','attach -q ge0 @GE@',ini)
    assert str(smoke) not in ini and str(bootstrap) not in ini
    assert '@CHECKPOINT@/stage1-dsk.pt' in ini and '@DCS@' in ini and '@GE@' in ini
    (stage/'boot.ini.in').write_text(ini)
    for name in ('postflight.log','dsh-vm-words.txt'):
        shutil.copy2(smoke/name,stage/name)
    shutil.copy2(smoke/'run/results.tsv',stage/'smoke-results.tsv')
    (stage/'STATUS.MD').write_text('''# DSH V102 intermediate checkpoint (2026-12-08)\n\nExplicitly approved for intermediate installation; not a production release.\nInitial 10233 words; ordinary PS 11264; V103 pressure VM 13312 exceeds\nthe unchanged 12288-word runtime target. Minimal disk-root, 96 KW,\nmatched V91 GCC kernel and V40 PDP-6 simulator.\nDefault DAIMOS source build, standard/tape and existing installations\nare untouched. Run boot-v104.sh to boot a private writable copy.\n''')
    (stage/'boot-v104.sh').write_text('''#!/bin/sh
set -eu
export TMPDIR=${TMPDIR:-$HOME/tmp}
mkdir -p "$TMPDIR"
base=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
run=$(mktemp -d "$TMPDIR/dsh-v102-boot-v104.XXXXXX")
cp -a "$base/media" "$base/extra-media" "$run/"
sed -e "s|@CHECKPOINT@|$base|g" -e "s|@RUN@|$run|g" \\
    -e "s|@DCS@|${SIMH_DCS0_PORT:-1101}|g" \\
    -e "s|@GE@|${SIMH_GE0_PORT:-1201}|g" "$base/boot.ini.in" > "$run/boot.ini"
printf 'V102 checkpoint: %s\\n' "$run"
exec "$base/pdp6-v40" "$run/boot.ini"
''')
    (stage/'boot-v104.sh').chmod(0o755)
    # Verify all copied files, including actual boot media, before publish.
    lines=[]
    for path in sorted(stage.rglob('*')):
        if path.is_file():
            lines.append(hashlib.sha256(path.read_bytes()).hexdigest()+'  '+str(path.relative_to(stage)))
    (stage/'SHA256SUMS').write_text('\n'.join(lines)+'\n')
    subprocess.run([prefix/'bin/d6fsck','-n','4','-d',stage/'media/disk'],check=True)
    os.rename(stage,dest)
print('Installed intermediate checkpoint:',dest)
PY
