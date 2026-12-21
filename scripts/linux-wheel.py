"""Build a policy-checked wheel on a native Ubuntu/Debian glibc runner."""
import argparse
import hashlib
import json
import sys
import platform
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile


def run(*args):
    subprocess.run(args, check=True)


def command(*args):
    return subprocess.check_output(args, text=True)


def repair(work, wheel, target):
    # auditwheel 6.8.2 allows these on the host, but slim images lack them.
    # Tighten only the external library list. Keep every symbol version check.
    from auditwheel.policy import _POLICY_JSON_MAP, Libc
    from auditwheel.main import main
    policy = _POLICY_JSON_MAP[Libc.GLIBC]
    rules = json.loads(policy.read_text())
    bundle = {'libglib-2.0.so.0', 'libgobject-2.0.so.0', 'libatomic.so.1', 'libexpat.so.1'}
    for rule in rules:
        rule['lib_whitelist'] = sorted(set(rule['lib_whitelist']) - bundle)
    custom = work / policy.name
    custom.write_text(json.dumps(rules))
    argv = sys.argv
    try:
        _POLICY_JSON_MAP[Libc.GLIBC] = custom
        sys.argv = ['auditwheel', 'repair', '--strip', '--plat', target, '-w', str(work), str(wheel)]
        if main():
            raise RuntimeError('wheel repair failed')
    finally:
        sys.argv = argv
        _POLICY_JSON_MAP[Libc.GLIBC] = policy


def notices(folder, engine):
    # Map auditwheel's hashed SONAMEs back to the installed packages. Do not
    # silently ship a grafted library whose copyright file cannot be located.
    dependencies = {}
    for path in re.findall(r'=> (/\S+)', command("ldd", engine)):
        f = Path(path).resolve()
        if f.is_file():
            dependencies[hashlib.sha256(f.read_bytes()).hexdigest()[:8]] = f
    dest = next(folder.glob('*.dist-info')) / 'licenses' / 'linux'
    dest.mkdir(parents=True)
    lines = []
    for lib in sorted((folder / 'domcore.libs').glob('*')):
        digest = re.search(r'-([0-9a-f]{8})\.', lib.name)[1]
        original = dependencies[digest]
        package = command("dpkg-query", "-S", str(original)).split(':')[0]
        info = command("dpkg-query", "-W", "-f=${Package} ${Version} ${source:Package} ${source:Version}", package)
        copyright = Path('/usr/share/doc') / package / 'copyright'
        (dest / (package + '.txt')).write_bytes(copyright.read_bytes())
        lines.append(f'{lib.name} {info}')
    (dest / 'packages.txt').write_text('\n'.join(lines) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wheel', type=Path)
    parser.add_argument('--out', type=Path, default=Path('wheelhouse'))
    parser.add_argument('--glibc', default='2_38')
    args = parser.parse_args()
    arch = platform.machine()
    if platform.system() != 'Linux' or arch not in ('aarch64', 'x86_64'):
        parser.error("Use an x86-64 or ARM64 Linux runner")
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        repair(work, args.wheel, f'manylinux_{args.glibc}_{arch}')
        fixed, = work.glob('*.whl')
        run('wheel', 'unpack', fixed, '-d', work)
        unpacked, = [p for p in work.iterdir() if p.is_dir()]
        # Resolve original system libraries against the unmodified build,
        # before patchelf redirected the wheel to its own vendored copies.
        with zipfile.ZipFile(args.wheel) as original:
            original.extract('domcore/libdomcore.so', work/'original')
        notices(unpacked, work/'original/domcore/libdomcore.so')
        args.out.mkdir(exist_ok=True, parents=True)
        run('wheel', 'pack', unpacked, '-d', args.out)
        run('auditwheel', 'show', args.out/fixed.name)
