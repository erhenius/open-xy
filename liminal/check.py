"""Check one Liminal selection or every nonempty subset. No network, stock OS or device."""
import argparse
from dataclasses import replace
from itertools import combinations, permutations
from pathlib import Path
import os
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tooling import extensions, local_platform, native
from tooling.formats import require
from tooling.native.liminal import PINS, fingerprint
from tooling.native.mic_transport import with_transport
from tooling.native.package import check_boot_size

HERE = ROOT / 'liminal'


def rejected(action, reason):
    try:
        action()
    except ValueError as exc:
        require(reason in str(exc), f'Unexpected refusal: {exc}')
        return
    raise ValueError(f'Expected refusal: {reason}')


def inputs(paths, names):
    return [{'path' if k == 'morph' else 'extension': str(paths[k])} for k in names]


def collection(entries, layout):
    # Reuse the normal SDK discovery and subscription logic. Stop before stock authentication.
    ext = [extensions.extension_at(e['extension']) for e in entries if 'extension' in e]
    members = extensions.check_collection(ext + local_platform.subscribers())
    return native.Collection(native.collection(entries, layout), members)


def check_conflicts(stage, machines):
    def altered(ext):
        return native.Collection(machines, ext)

    profile = native.config()
    for name in ('mic_triggers', 'aux_modulation', 'mic_trigger', 'mictriggers'):
        other = extensions.Extension(name, ROOT, (), (), {})
        bad = altered([*machines.extensions, other])
        rejected(lambda: with_transport(profile, stage, bad), 'Duplicate owner')
    if any(e.id == 'aux_lfo' for e in machines.extensions):
        bad = altered([replace(e, live_input=True) if e.id == 'aux_lfo' else e
                       for e in machines.extensions])
        rejected(lambda: with_transport(profile, stage, bad), 'Unreviewed Liminal')
    else:
        bad = altered([*machines.extensions, extensions.Extension('aux_lfo', ROOT, (), (), {})])
        rejected(lambda: with_transport(profile, stage, bad), 'Duplicate owner')


def inspect(paths, order, negative):
    entries = inputs(paths, order) or [{'extension': str(HERE / 'projects')}]
    morph = 'morph' in order
    layout = native.read_layout(paths['morph'].parent / 'layout.json') if morph else None
    with local_platform.session(entries, True) as stage:
        machines = collection(entries, layout)
        if morph:
            require(layout == {'morphcapture': dict(engine=68, page=228)}, 'Unexpected reference layout')
            require(len(machines) == 1 and machines[0].identity == layout['morphcapture'],
                    'Unexpected controller assignment')
            if negative:
                check_conflicts(stage, machines)
        else:
            require(not machines, 'Unexpected machine dependency')
        profile, shared = with_transport(native.config(), stage, machines)
        require(shared == morph, 'Mic transport selection mismatch')
        expected = set() if order else {'liminal_projects'}
        if morph:
            expected.update(('auxperformance', 'liminal_mic', 'liminal_triggers', 'liminal_notes'))
        if 'bar' in order:
            expected.add('bar_navigation')
        if 'aux' in order:
            expected.add('aux_modulation')
        require({item.name for item in stage.items} == expected, 'Unexpected platform dependency')
        steps = [step for _, _, step in native.plan(machines, profile)]
        for key in ('aux', 'bar'):
            require(steps.count('liminal_' + key) == int(key in order), f'Wrong {key} unit count')
        require(steps.count('prototype_liminal_mic_0') == int(morph), 'Mic owner count')
        require(steps.count('control') == int(morph), 'Controller count')
        require(steps.count('track_control_project') == 1, 'Expected one project service')
        flags = native.sdk_unit_defines(profile, machines)
        require('-DOPXY_LIMINAL_PROJECTS=1' in flags, 'Missing persistence flag')
        require(('-DOPXY_LIMINAL_AUX=1' in flags) == ('aux' in order), 'Wrong AUX storage owner')
        require(('-DOPXY_LIMINAL_BAR=1' in flags) == ('bar' in order), 'Wrong BAR storage owner')
        services = native.active_services(profile, native.service_users(machines))
        resolve = native.sdk_unit_source(machines, (), set(), services, 'dev')
        for step in (s for s in steps if s.startswith('liminal_')):
            kind, source, includes, flags = resolve(stage.root, step)
            require(kind == 'cxx' and Path(source).is_file(), 'Missing adapter')
            require(('-DLO_SHARED_MIC=1' in flags) == (step == 'liminal_aux' and morph),
                    'Wrong mic subscriber')
            require(all(Path(p).is_dir() for p in includes if Path(p).is_absolute()), 'Missing headers')
        stage.verify()
        return sorted(steps)


def host(paths, group, sanitize):
    if set(group) == {'morph'}:
        return  # The controller has its own pinned full regression suite.
    flags = [os.environ.get('CXX', 'c++'), '-std=c++17', '-Wall', '-Wextra', '-Werror',
             '-Iliminal', '-Isdk/include', '-Isdk/platform/opxy-1.2.1']
    units = [HERE / 'tests/Selection.cpp']
    if sanitize:
        flags.extend(['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                      '-fno-omit-frame-pointer'])
        if sys.platform.startswith('linux'):
            flags.append('-no-pie')
    if 'bar' in group:
        bar = paths['bar']
        folder = bar / 'platform/bar_navigation'
        flags.extend(['-DTEST_BAR', '-I' + str(folder / 'include')])
        units.extend([bar / 'extension.cpp', folder / 'Controller.cpp', HERE / 'Bar.cpp',
                      HERE / 'tests/Bar.cpp'])
    shared = 'aux' in group and 'morph' in group
    if 'aux' in group:
        aux = paths['aux']
        folder = aux / 'platform/aux_modulation'
        flags.extend(['-DTEST_AUX', '-I' + str(folder / 'include')])
        units.extend([aux / 'extension.cpp', folder / 'Controller.cpp', folder / 'Audio.cpp',
                      HERE / 'AuxMod.cpp', HERE / 'tests/AuxMod.cpp'])
    if shared:
        mic = paths['morph'] / 'platform/liminal_mic'
        flags.extend(['-DLO_SHARED_MIC=1', '-I' + str(mic), '-I' + str(mic / 'include')])
        units.append(HERE / 'tests/Observer.cpp')
    with tempfile.TemporaryDirectory(dir=ROOT / 'local') as work:
        binary = Path(work) / 'test'
        subprocess.run([*flags, *units, '-o', binary], check=True, cwd=ROOT, timeout=180)
        subprocess.run([binary], check=True, timeout=30)
        if shared:
            subprocess.run([binary, 'aux-first'], check=True, timeout=30)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in PINS:
        parser.add_argument('--' + name, type=Path, help='Local repository root')
    parser.add_argument('--matrix', action='store_true', help='All subsets of supplied sources')
    parser.add_argument('--sanitize', action='store_true', help='ASan and UBSan on host adapters')
    args = parser.parse_args()
    paths = {}
    for key, pin in PINS.items():
        repo = getattr(args, key)
        if repo is not None:
            root = (repo / pin['folder']).resolve(strict=True)
            require(fingerprint(root) == pin['sha256'], f'Unexpected {key} source tree')
            paths[key] = root
    require(paths, 'Choose at least one of --morph, --bar or --aux')
    limit = 8 * 1024 * 1024
    check_boot_size(range(limit))
    rejected(lambda: check_boot_size(range(limit + 1)), '8 MiB')
    groups = [tuple(paths)]
    if args.matrix:
        groups = [s for n in range(1, len(paths)+1) for s in combinations(paths, n)]
    inspect(paths, (), False)
    print('PASS storage alone | no controller')
    orders = 0
    for group in groups:
        planned = None
        for i, order in enumerate(permutations(group)):
            steps = inspect(paths, order, i == 0)
            require(planned is None or planned == steps, 'Order changed the selected objects')
            planned = steps
            orders += 1
        host(paths, group, args.sanitize)
        print('PASS', ' + '.join(group), '| source plan and dependencies' +
              (' | host adapters' if set(group) != {'morph'} else ''), flush=True)
    print(f'PASS | {len(groups)} selections | {orders} orders | 8 MiB boundary | no firmware or device')


if __name__ == '__main__':
    main()
