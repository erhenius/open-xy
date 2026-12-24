"""Measure companion retention with the SDK host writer. No user files or device access."""
import base64
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / 'tests')]
from test_projects import host_writer
from tooling import projects
from tooling.formats import require

# One process. Use the SDK's unmodified stdio fixture for both phases.
DRIVER = """#define main fixtureMain
#include "project_companion.cpp"
#undef main
int main(int argc, char** argv) {
    if (argc != 4) return 3;
    const auto result = fixtureMain(argc, argv);
    return result ? result : fixtureMain(3, argv);
}
"""


def read_pair(xy):
    doc = projects.parse(xy.with_suffix('.oxy').read_bytes())
    require(doc['project'] == projects.binding(xy.read_bytes()), 'Project binding mismatch')
    return doc


def banks(doc):
    return {key: value for key, value in doc['sections'].items() if key.startswith('open-xy.bar-notes')}


def main():
    source = ROOT / 'local/liminal/bar/fixtures/OCTET.xy'
    require(source.is_file(), 'Run liminal/workspace.py --fetch bar first')
    original = read_pair(source)
    expected = banks(original)
    notes = sum(len(base64.b64decode(v['notes'], validate=True)) for v in expected.values()) // 12
    require(len(expected) == 8 and notes == 958, 'Unexpected OCTET reference')
    with tempfile.TemporaryDirectory(dir=ROOT / 'local') as work:
        tmp = Path(work)
        driver = tmp / 'roundtrip.cpp'
        driver.write_text(DRIVER, encoding='utf-8')
        writer = host_writer(tmp, driver)
        xy = tmp / 'copy.xy'
        oxy = xy.with_suffix('.oxy')
        # First use the actual pair. Then repeat with deterministic fixture bytes
        # on both sides of the save, so changing the .xy cannot explain the result.
        xy.write_bytes(source.read_bytes())
        oxy.write_bytes(source.with_suffix('.oxy').read_bytes())
        subprocess.run([writer, xy, '1', 'read'], check=True, capture_output=True, timeout=30)
        saved = read_pair(xy)
        print(f'OCTET | {notes} extra notes | {len(banks(saved))}/8 bank names after host save')
        original_kept = banks(saved) == expected
        fixed = xy.read_bytes()
        modes = base64.b64encode(bytes([3, 5, 7] * 16)).decode('ascii')
        saved['sections'].update(expected)
        saved['sections'][projects.CONTROL]['lfoModes'] = modes
        oxy.write_bytes(projects.canonical(saved))
        before = read_pair(xy)
        result = subprocess.run([writer, xy, '1', 'read'], check=True, capture_output=True, timeout=30)
        require(result.stdout.strip() == b'73746174ff/5', 'Fixture controller did not reload')
        after = read_pair(xy)
        require(fixed == xy.read_bytes(), 'Host fixture changed the second project')
        require(projects.kept_data(before, fixed) == projects.kept_data(after, fixed) ==
                {'morph': b'stat\xff'}, 'Fixture controller bytes changed')
        kept = sum(banks(after).get(k) == v for k, v in expected.items())
        aux = after['sections'][projects.CONTROL].get('lfoModes') == modes
        print(f'Unchanged fixture .xy | matching banks {kept}/8 | AUX modes retained {aux} | controller matched')
        if kept != 8 or not aux or not original_kept:
            print('Do not overwrite projects with legacy BAR or AUX data in a device build.')
        else:
            print('Host retention matched. Device behavior remains untested.')


if __name__ == '__main__':
    main()
