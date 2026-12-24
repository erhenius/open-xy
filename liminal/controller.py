"""Exercise the pinned R31 controller against this branch's companion reader on the host."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / 'tests')]
from platform_fixture import copy_unit
from test_extension_runtime import map_stock
from tooling import platform_files
from tooling.adapters import generate_control, generate_display, generate_screen_order
from tooling.machines import machine_at
from liminal.workspace import checkout


def main():
    sdk2 = checkout('morph', False) / 'sdk2'
    with tempfile.TemporaryDirectory(dir=ROOT / 'local') as work:
        folder = Path(work)
        # Host fixtures replace native inputs. Leave the actual checkout and manifest intact.
        source = folder / 'morphcapture'
        shutil.copytree(sdk2 / 'morphcapture', source, ignore=shutil.ignore_patterns('platform'))
        path = source / 'machine.json'
        spec = json.loads(path.read_text(encoding='utf-8'))
        spec.pop('platformExtensions')
        path.write_text(json.dumps(spec), encoding='utf-8')
        machine = machine_at(source)
        map_stock(folder)
        for name in ('TrackControl.cpp', 'InstrumentPanel.hpp', 'GuardedEdits.inc',
                     'PerformanceSources.inc', 'PresetStorage.inc', 'TrackControlProject.cpp',
                     'LiminalProjects.inc', 'ProjectFiles.hpp', 'ProjectCompanion.hpp'):
            copy_unit(folder, name)
        generate_control(folder, machine)
        generate_display(folder, machine=machine)
        generate_screen_order(folder)
        flags = ('SDK_V2', 'INSTRUMENT_SCREEN', 'INSTRUMENT_INPUT', 'INSTRUMENT_MAPPING', 'GUARDED_EDITS',
                 'PERFORMANCE_SOURCES', 'PERFORMANCE_MIDI', 'PERFORMANCE_PAD', 'PRESET_STORAGE', 'LIMINAL_PROJECTS')
        binary = folder / 'controller'
        command = [os.environ.get('CXX', 'c++'), '-std=c++17', '-Wall', '-Werror', '-O1',
                   *['-DOPXY_' + flag + '=1' for flag in flags], '-DMORPH_TEST_PRINT=1',
                   '-I' + str(source), '-I' + str(ROOT / 'sdk/include'),
                   '-I' + str(sdk2 / 'morphcapture/platform/liminal_notes'),
                   '-I' + str(ROOT / 'sdk/platform/opxy-1.2.1/player'),
                   '-I' + str(source / 'tests'), '-I' + str(folder), '-I' + str(ROOT / 'tests/fixtures'),
                   *platform_files.FLAGS, sdk2 / 'tests/controller_test.cpp',
                   folder / 'display_binding.cpp', folder / 'TrackControlProject.cpp',
                   folder / 'screen_order.cpp', '-o', binary]
        subprocess.run(command, cwd=ROOT, check=True, timeout=240)
        cases = ('live', 'sweep', 'edit', 'capture', 'return', 'clean', 'mute', 'deferred', 'timed', 'timedmute')
        tests = [[], *[['return', case] for case in cases],
                 *[[engine] for engine in ('late', 'sweep', '2', '3', '30')]]
        for args in tests:
            subprocess.run([binary, *args], cwd=folder, check=True, timeout=60)
        print(f'PASS | R31 controller on shared storage | {len(tests)} host runs')


if __name__ == '__main__':
    main()
