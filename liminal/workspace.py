"""Materialize only explicitly chosen public repositories under local/liminal."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tooling.formats import require
from tooling.native.liminal import PINS, fingerprint

HOME = ROOT / 'local/liminal'


def git(folder, *args):
    return subprocess.run(['git', '-C', folder, *args], check=True, stdout=subprocess.PIPE,
                          text=True, timeout=180, env={**os.environ, 'GIT_TERMINAL_PROMPT': '0'}).stdout.strip()


def verify(root, name):
    pin = PINS[name]
    require(root.resolve() == root and (root / '.git').is_dir() and not (root / '.git').is_symlink(),
            f'Expected an isolated checkout at {root}')
    require(git(root, 'rev-parse', 'HEAD') == pin['commit'], f'Unexpected {name} revision')
    actual = fingerprint(root / pin['folder'])
    require(actual == pin['sha256'], f'Unexpected {name} file fingerprint {actual}')
    require(not git(root, 'status', '--porcelain', '--untracked-files=all'),
            f'Keep your changes. Use a fresh workspace for {name}.')


def checkout(name, fetch):
    pin = PINS[name]
    dest = HOME / ('aux-mod' if name == 'aux' else name)
    require(HOME.resolve() == HOME and not dest.is_symlink(), 'Redirected source folder')
    if not dest.exists():
        require(fetch, f'Missing {name}. Use --fetch to download its pinned sources.')
        HOME.mkdir(exist_ok=True, parents=True)
        with tempfile.TemporaryDirectory(dir=HOME, prefix=name + '-') as tmp:
            work = Path(tmp) / 'source'
            work.mkdir()
            git(work, 'init', '--quiet')
            # text=auto still honors core.eol on Windows. The source pins cover exact LF bytes.
            git(work, 'config', 'core.autocrlf', 'false')
            git(work, 'config', 'core.eol', 'lf')
            git(work, 'fetch', '--depth=1', '--no-tags', 'https://github.com/' + pin['repository'] + '.git',
                pin['commit'])
            git(work, 'switch', '--quiet', '--detach', pin['commit'])
            verify(work, name)
            require(not dest.exists() and not dest.is_symlink(), 'Source folder appeared during checkout')
            work.rename(dest)
    verify(dest, name)
    return dest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('names', choices=tuple(PINS), nargs='+')
    parser.add_argument('--fetch', action='store_true', help='Fetch missing pinned public sources')
    parser.add_argument('--matrix', action='store_true', help='Check all subsets')
    parser.add_argument('--sanitize', action='store_true', help='Run host adapters with sanitizers')
    parser.add_argument('--compile', type=Path, metavar='OUT', help='SDK non-bootable development module')
    parser.add_argument('--stock-os', type=Path, help='Local authenticated stock input for Morph compile only')
    args = parser.parse_args()
    require(len(set(args.names)) == len(args.names), 'Duplicate selection')
    require(bool(args.stock_os) == bool(args.compile and 'morph' in args.names),
            'Supply --stock-os only when compiling a selection containing Morph')
    if args.compile:
        out = args.compile.absolute()
        require(out.name.endswith('-dev') and not out.exists() and not out.is_symlink() and
                out.parent.is_dir() and not out.resolve().is_relative_to(ROOT),
                'Choose a new -dev output directory outside this checkout')
    repos = {name: checkout(name, args.fetch) for name in args.names}
    if not args.compile:
        command = [sys.executable, '-IB', ROOT / 'liminal/check.py']
        for name, repo in repos.items():
            command.extend(['--' + name, repo])
        if args.matrix:
            command.append('--matrix')
        if args.sanitize:
            command.append('--sanitize')
    else:
        require(not args.matrix and not args.sanitize, 'Compile one selection at a time')
        command = [sys.executable, '-B', ROOT / 'sdk.py', 'compile', '--allow-local-platform-extensions',
                   '--profiling', 'off', '--out', out]
        for name, repo in repos.items():
            folder = repo / PINS[name]['folder']
            if name == 'morph':
                command.extend(['--machine', folder, '--layout', folder.parent / 'layout.json',
                                '--stock-os', args.stock_os.resolve(strict=True)])
            else:
                command.extend(['--extension', folder])
    subprocess.run(command, cwd=ROOT, check=True)


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        raise SystemExit(f'STOPPED | {error}')
