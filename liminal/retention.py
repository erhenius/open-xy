"""Round-trip public and synthetic project pairs with the actual SDK C++ writer."""
import base64
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / 'tests')]
from test_projects import host_writer
from tooling import projects
from tooling.formats import require

DRIVER = r"""
#define main fixtureMain
#include "storage_fixture.cpp"
#undef main
#ifdef OPXY_LIMINAL_BAR
#include "Bar.hpp"
namespace bar = liminal::bar;
bar::Position position{4, 2, 1, 0, 8, 0};
bool editor() {
    return bar::bind({[](){ return position; }, [](){}, [](const auto&, unsigned){}, [](const auto&, unsigned){}});
}
bool acceptBank(const bar::Position&, const bar::Bank&) { return true; }
bool rejectBank(const bar::Position&, const bar::Bank&) { return false; }
#endif
#ifdef OPXY_LIMINAL_AUX
#include "AuxMod.hpp"
#endif
int main(int argc, char** argv) {
    if (argc != 5) return 3;
    const std::string mode = argv[4];
    if (mode != "fixture" && mode != "live" && mode != "late") sdk_control_machine_count = 0;
    auto row = sdk_control_machines_rows[0];
    if (mode == "live" || mode == "late") {
        row.name = "morphcapture";
        if (mode == "late") row.ready = [](){ return 0; };
        sdk_control_machines = &row;
        sdk_control_machine_count = 1;
    }
    const auto result = fixtureMain(4, argv);
    if (result) return result;
    if (mode == "clear") sdk_project_clear(0, 0, 0);
    if (mode == "random") sdk_project_clear_random(0, 0, 0);
    if (mode == "other") sdk_control_kept_load("missing.xy");
    if (mode == "full") {
        simulatedLocks = 50000;
        return sdk_project_save(nullptr, saving) == 0 ? 0 : 4;
    }
#ifdef OPXY_LIMINAL_AUX
    namespace gui = liminal::aux::gui;
    namespace mod = liminal::aux::mod;
    const auto id = gui::currentProject();
    if (!id.id) return 5;
    if (mode == "edit") {
        const mod::Context fx{id.id, id.generation, 5, mod::Target::FxI, true, false, false};
        if (!gui::open(fx) || gui::choose(fx, mod::Family::Random) != mod::Edit::Changed) return 6;
    }
    if (mode == "reload") {
        sdk_control_kept_load(saving);
        opxy::u8 bytes[48];
        if (gui::save(id, bytes)) return 7;
    }
#endif
#ifdef OPXY_LIMINAL_BAR
    if (mode == "bank" || mode == "empty" || mode == "reload") {
        const auto token = bar::session();
        bar::Bank bank{};
        if (!editor() || !token || bar::storeBank(token, position, nullptr, 0) ||
            bar::openBank(token, position, rejectBank, bank)) return 8;
        for (unsigned t = 0; t < 8; ++t) {
            position.track = t;
            if (!bar::openBank(token, position, acceptBank, bank) || bank.version != 2 ||
                bank.rows != ((t == 3 || t == 4) ? 119u : 120u)) return 9;
        }
        position.track = 0;
        if (!bar::openBank(token, position, acceptBank, bank)) return 10;
        unsigned char row[12] = {};
        if (bar::storeBank(token, position, row, 1) || bar::storeBank(token, position, row, 121)) return 11;
        for (unsigned i = 0; i < 12; ++i) row[i] = bank.data[i];
        ++position.pattern;
        if (bar::storeBank(token, position, row, 1) || bar::openBank(token, position, acceptBank, bank)) return 12;
        --position.pattern;
        if (!bar::storeBank(token, position, row, mode == "empty" ? 0 : 1)) return 13;
        bar::detach();
        if (mode == "reload") {
            sdk_control_kept_load(saving);
            if (!editor() || bar::storeBank(token, position, row, 1) || token == bar::session()) return 14;
        }
    }
#endif
    return fixtureMain(3, argv);
}
"""


def writer_for(tmp, aux, bar):
    # The fixture normally has no step locks. Inject a controllable byte count
    # to force overflow before the fake stock save. The SDK sources stay intact.
    fixture = (ROOT / 'tests/fixtures/project_companion.cpp').read_text(encoding='utf-8')
    old = 'sdk_project_locks_size(void*, opxy::u32) { return 0; }'
    require(fixture.count(old) == 1, 'Lock fixture changed')
    source = 'static unsigned simulatedLocks;\n' + fixture.replace(old, old.replace('return 0', 'return simulatedLocks'))
    (tmp / 'storage_fixture.cpp').write_text(source, encoding='utf-8')
    driver = tmp / ('aux.cpp' if aux else 'base.cpp')
    driver.write_text(DRIVER, encoding='utf-8')
    flags = ['-DOPXY_LIMINAL_PROJECTS=1']
    if bar:
        folder = ROOT / 'local/liminal/bar/sdk2/bar_controls/platform/bar_navigation'
        flags += ['-DOPXY_LIMINAL_BAR=1', '-I' + str(folder / 'include'), '-I' + str(ROOT / 'liminal'),
                  str(ROOT / 'liminal/Bar.cpp'), str(folder / 'Controller.cpp')]
    if aux:
        folder = ROOT / 'local/liminal/aux-mod/sdk2/aux_lfo/platform/aux_modulation'
        flags += ['-DOPXY_LIMINAL_AUX=1', '-I' + str(folder / 'include'), '-I' + str(ROOT / 'liminal'),
                  str(ROOT / 'liminal/AuxMod.cpp'), str(folder / 'Controller.cpp'), str(folder / 'Audio.cpp')]
    return host_writer(tmp, driver, flags=flags)


def read_pair(xy):
    doc = projects.parse(xy.with_suffix('.oxy').read_bytes())
    require(doc['project'] == projects.binding(xy.read_bytes()), 'Project binding mismatch')
    return doc


def banks(doc):
    return {key: value for key, value in doc['sections'].items() if key.startswith('open-xy.bar-notes')}


def encode(data):
    return base64.b64encode(bytes(data)).decode('ascii')


def check(source, tmp, aux, bar):
    writer = writer_for(tmp, aux, bar)
    xy = tmp / 'copy.xy'
    oxy = xy.with_suffix('.oxy')
    expected = banks(read_pair(source))
    notes = sum(len(base64.b64decode(v['notes'], validate=True)) for v in expected.values()) // 12
    require(len(expected) == 8 and notes == 958, 'Unexpected OCTET reference')

    def save(mode, hold=False):
        env = dict(os.environ)
        for k in ('HOLD', 'NOAUX'):
            env.pop(k, None)
        env['HOLD' if hold else 'NOAUX'] = '1'
        result = subprocess.run([writer, xy, '1', 'read', mode], check=True, stdout=subprocess.PIPE,
                                timeout=30, cwd=tmp, env=env)
        return result.stdout.strip()

    xy.write_bytes(source.read_bytes())
    oxy.write_bytes(source.with_suffix('.oxy').read_bytes())
    save('none')
    saved = read_pair(xy)
    require(banks(saved) == expected, 'Original banks lost without a controller')
    fixed = xy.read_bytes()
    modes = bytes([3, 5, 7] * 16)
    morph = bytes(range(256)) * 28 + bytes(range(156))
    cv = {'11': {'15': encode(range(32))}}
    saved['sections'][projects.CONTROL] = {
        'version': 1, 'lfoModes': encode(modes), 'aux': cv,
        'machines': {'morphcapture': encode(morph), 'morph': encode(b'stat\xff')}}
    original = projects.canonical(saved)
    for mode in ('fixture', 'none', 'late', 'live', 'reload', 'edit', 'release'):
        oxy.write_bytes(original)
        output = save(mode, hold=mode == 'release')
        after = read_pair(xy)
        require(fixed == xy.read_bytes() and banks(after) == expected, 'Unchanged fixture or bank mismatch')
        control = after['sections'][projects.CONTROL]
        target = bytearray(modes)
        if aux and mode == 'edit':
            target[21] = 8
        require(control['lfoModes'] == encode(target), 'Incorrect AUX modes')
        if mode == 'release':
            require(set(control['aux']['11']) == {'0', '10'}, 'Released CV row resurrected')
        else:
            require(control['aux'] == cv, 'Lost dormant CV controls')
        wanted = {'morphcapture': b'stat\xff' if mode == 'live' else morph}
        if mode == 'fixture':
            require(output == b'73746174ff/5', 'Fixture controller did not reload')
            wanted['morph'] = b'stat\xff'
        require(projects.kept_data(after, fixed) == wanted, f'Controller mismatch in {mode}')
    if bar:
        for mode in ('bank', 'empty'):
            oxy.write_bytes(original)
            save(mode)
            changed = read_pair(xy)
            track = 'open-xy.bar-notes-1'
            notes = expected[track]['notes'][:16] if mode == 'bank' else ''
            require(banks(changed) == {**expected, track: dict(version=2, notes=notes)},
                    'BAR edit did not stay on its track')
            require(projects.kept_data(changed, fixed) == {'morphcapture': morph}, 'Bank edit changed Morph')
            require(changed['sections'][projects.CONTROL]['lfoModes'] == encode(modes), 'Bank edit changed AUX')
    for mode in ('clear', 'random', 'other', 'crc', 'size', 'oversize'):
        data = fixed
        if mode == 'crc':
            data = bytes([fixed[0] ^ 1]) + fixed[1:]
        elif mode == 'size':
            data += b'x'
        xy.write_bytes(data)
        oxy.write_bytes(original + (b' ' * 65536 if mode == 'oversize' else b''))
        save(mode)
        after = read_pair(xy)
        require(not banks(after) and projects.CONTROL not in after['sections'], f'Stale data in {mode}')
    xy.write_bytes(source.read_bytes())
    oxy.write_bytes(source.with_suffix('.oxy').read_bytes())
    save('full')
    require(xy.read_bytes() == source.read_bytes() and oxy.read_bytes() == source.with_suffix('.oxy').read_bytes(),
            'Capacity refusal must precede both writes')
    xy.write_bytes(fixed)
    sections = saved['sections']
    names = list(expected)
    sections[names[0]] = dict(version=1, row='00' * 12)
    sections[names[1]] = dict(version=2, notes='')
    sections[names[2]] = dict(version=2, notes=encode(range(13)))
    sections[names[3]] = dict(version=1, row='!' * 24)
    sections[names[4]] = dict(version=2, notes=encode(bytes(121 * 12)))
    sections[names[5]] = dict(version=3, notes='')
    sections[names[6]] = dict(version=1, row='')
    sections[projects.CONTROL] = {'version': 1, 'lfoModes': encode([10] * 48),
                                  'machines': {'morphcapture': encode(bytes(8193))},
                                  'aux': {'11': {'3': encode(bytes(31))}}}
    oxy.write_bytes(projects.canonical(saved))
    save('none')
    after = read_pair(xy)
    require(banks(after) == {names[i]: sections[names[i]] for i in (0, 1, 6, 7)}
            and projects.CONTROL not in after['sections'], 'Malformed field handling')
    print('PASS |', 'BAR live |' if bar else 'BAR absent |', 'AUX live' if aux else 'AUX absent', '| 958 notes, 8 banks, 48 modes, CV, Morph, '
          'late owner, reset, invalid data and overflow')


def main():
    source = ROOT / 'local/liminal/bar/fixtures/OCTET.xy'
    require(source.is_file(), 'Run liminal/workspace.py --fetch bar aux first')
    with tempfile.TemporaryDirectory(dir=ROOT / 'local') as work:
        for aux in (False, True):
            for bar in (False, True):
                check(source, Path(work), aux, bar)


if __name__ == '__main__':
    main()
