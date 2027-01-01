"""Install the portable zip with an isolated Python interpreter and no checkout on its import path."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--rom', type=Path, default=root/'build/inputs/baserom.us.z64')
parser.add_argument('--patch', type=Path, default=root/'build/inputs/source.bps')
args = parser.parse_args()
rom, patch = args.rom.resolve(), args.patch.resolve()
reference = root/'build/prototype/krusha-expansion.nrm'
with zipfile.ZipFile(reference) as archive:
    version = json.loads(archive.read('mod.json'))['version']
kit = root/f'build/local-kit/krusha-expansion-rekongpiled-v{version}.zip'

with tempfile.TemporaryDirectory(prefix='dk64 local install ') as temp:
    directory = Path(temp)
    with zipfile.ZipFile(kit) as archive:
        assert set(archive.namelist()) == {'assemble.py', 'krusha.recipe', 'README.md'}
        archive.extractall(directory)
    dest = directory/'new profile'/'krusha-expansion.nrm'

    def assemble(selected_rom, selected_patch, target):
        return subprocess.run([sys.executable, '-I', 'assemble.py', '--kit', 'krusha.recipe',
                               '--rom', selected_rom, '--patch', selected_patch, '--output', target],
                              capture_output=True, text=True, cwd=directory)

    first = assemble(rom, patch, dest)
    assert first.returncode == 0, first.stderr
    digest = hashlib.sha256(dest.read_bytes()).hexdigest()
    with zipfile.ZipFile(dest) as built, zipfile.ZipFile(reference) as expected:
        names = sorted(expected.namelist())
        assert sorted(built.namelist()) == names
        for name in names:
            assert built.read(name) == expected.read(name), name
    repeat = assemble(rom, patch, dest)
    assert repeat.returncode and 'already exists' in repeat.stderr
    assert hashlib.sha256(dest.read_bytes()).hexdigest() == digest
    bad = directory/'wrong-input.bin'
    bad.write_bytes(b'Wrong game or patch')
    for candidate, source, check in [(bad,patch,'Clean USA ROM'), (rom,bad,'v1.2.3 patch')]:
        target = directory/'rejected.nrm'
        result = assemble(candidate, source, target)
        assert result.returncode and check in result.stderr and not target.exists(), result.stderr
    print('Portable zip installed in an empty directory with spaces using isolated Python.')
    print(f'All {len(names)} NRM members match the compiler build. Reinstall preserved the existing file.')
    print('Incorrect ROM and incorrect BPS both rejected before writing a mod.')
    print('Assembled NRM SHA-256', digest)
