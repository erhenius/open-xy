"""Open-XY native / settings."""
import sys
from pathlib import Path
from .. import (
    audio_telemetry, data_moves, extensions, hot_code, knowledge, l2_loader, load_governor, release_floor,
    rom_float, runtime, stock_limits, stock_tables
)
from ..firmware import active_services, patch_active
from ..formats import require
from ..language import DEVICE_STD
from ..machines import COLLECTION_INPUTS, collection
from ..memory import STANDARD, memory_profile
from ..pipeline import ROOT, config, document


LINKER = 'linker/opxy-1.2.1.ld'
TARGET = 'opxy-1.2.1'
# The stock instrument catalog every build extends, kept in the repository for
# development: the builder distributes it too. Firmware always comes from the device.
STOCK_CONTENT = ROOT / 'profiles/opxy-1.2.1/content'
DEFINITIONS = dict(stock_catalog_insert=0x8d5bd928, stock_gui_role=0x8d5c3eac, stock_sample_classify_tail=0x8d5b79c6,
                   stock_sample_key_tail=0x8d589214, stock_drum_classify_tail=0x8d5b79f6, stock_player_factory_tail=0x8d57ee70,
                   stock_player_load_tail=0x8d588d98, stock_player_load_kept=0x8d588da2,
                   stock_player_name_tail=0x8d5bdddc, stock_player_id_tail=0x8d5bde64, stock_sample_slice_receive_tail=0x8d5b1264)
# The stock calls the audio transport's hooks run first or forward to (profile service
# 'telemetry'); defined only for a build that links them.
TELEMETRY_DEFINITIONS = dict(stock_telemetry_tick=0x8d4d6a10, stock_telemetry_receive=0x8d4d669e)
TEMPLATES = 'sdk/platform/opxy-1.2.1/'
RUNTIME_ASM, RUNTIME_CXX = 'sdk/platform/blackfin/divide.s', 'sdk/platform/blackfin/memory.cpp'
# The sample kernel (opxy/sample_kernel.hpp): linked only for a machine that includes it.
KERNEL_ASM = 'sdk/platform/blackfin/sample_kernel.s'
ALLOWED_SECTIONS = {'.text', '.rodata', '.data', '.bss'}
MAX_COMPILER_FILE = 64 << 20
ANALYSIS = ['analysis/compile-report.json']
# Freestanding: no C++ runtime, no static constructors, no unwind tables.
CXX_FLAGS = [runtime.TABLES, '-mcpu=bf707', '-O2', DEVICE_STD, '-ffreestanding', '-fno-exceptions', '-fno-rtti',
             '-fno-threadsafe-statics', '-fno-use-cxa-atexit', '-fno-asynchronous-unwind-tables',
             '-fno-unwind-tables', '-fno-common', '-fno-tree-loop-distribute-patterns',
             '-fomit-frame-pointer', '-nostdinc++', '-Wall', '-Werror', '-Wno-unused-variable']


class Collection(list):
    """A build's machines, in firmware order, the extensions it links, in callback order
    (`extensions`), and the files it names for build capabilities (`inputs`,
    machines.COLLECTION_INPUTS). A subset of its machines keeps both."""

    def __init__(self, machines=(), extensions_=(), inputs=None):
        super().__init__(machines)
        self.extensions = tuple(extensions_)
        self.inputs = dict(inputs or {})


def collection_inputs(machines):
    """The build-capability files a machine list carries: none for a plain list."""
    return getattr(machines, 'inputs', {})


def extensions_of(machines):
    """The extensions a machine list carries: none for a plain list."""
    return getattr(machines, 'extensions', ())


def linked_extensions(machines):
    """The extensions whose code a build links; settings extensions link none."""
    return tuple(e for e in extensions_of(machines) if e.linked)


def build_settings(machines):
    """Capability settings a build's extensions choose: the first extension that sets one wins."""
    settings = {}
    for e in extensions_of(machines):
        for name, value in getattr(e, 'settings', {}).items():
            settings.setdefault(name, value)
    return settings


def fixed_after(patch, services, profiling, chosen):
    """An edit's bytes in a build when no module symbol decides them: stock for an inactive
    edit, the chosen value's reviewed bytes for a capability setting; else None."""
    if not patch_active(patch, services, profiling):
        return patch['before']  # inactive hooks retain stock code
    if 'setting' in patch:
        return chosen[patch['address']]  # the reviewed bytes of the chosen value
    return None


def subset(machines, chosen, chosen_extensions=None):
    """Some of a collection's machines, with all of its extensions, or with those in
    chosen_extensions when it is given."""
    carried = extensions_of(machines)
    return Collection(chosen, carried if chosen_extensions is None else [e for e in carried if e in chosen_extensions],
                      collection_inputs(machines))


# Private native service for one reviewed Morph collection. These are SDK
# declarations, never addresses or instructions supplied by an extension.
# Keep the ordinary profile and the general local hook schema unchanged.
LIMINAL_PROVIDER = 'liminal_notes'
LIMINAL_SERVICE = 'liminal_final_notes'
LIMINAL_FILES = 'e36f039e977c606b3335ea1a986e50771b25259d1fef6e6511f33e2d5174ae72'
LIMINAL_SITES = (
    ('liminal_final_attack',  0x8d4dc4de, 0x11373a),
    ('liminal_final_release', 0x8d4dc526, 0x113782),
    ('liminal_final_clear',   0x8d4dc5b2, 0x11380e),
)


def instrument_sample_input(profile, machines):
    """Reuse the SDK's sampler M1 event for a controller-only collection."""
    from ..firmware import active_services
    from .services import service_users
    if not any('instrumentInput' in getattr(m, 'experimental', ()) for m in machines):
        return profile
    if 'samples' in active_services(profile, service_users(machines)):
        return profile
    service = 'liminal_sampler_input'
    rows = list(profile['patches'])
    found = [i for i, p in enumerate(rows) if p.get('symbol') == 'sdk_sample_page_turn']
    require(len(found) == 1 and service not in profile['services'], 'Expected one SDK sampler turn')
    row = rows[found[0]]
    require(row.get('service') == 'samples' and row.get('call') and not row.get('symbols'),
            'Review sampler dispatch on this SDK')
    rows[found[0]] = dict(row, service=service, symbol='sdk_instrument_sample_turn')
    return {**profile, 'patches': rows,
            'services': {**profile['services'], service: ['controlNotes']}}


SPRAY_SERVICE = 'liminal_spray_voice'


def spray_profile(profile, item):
    """Reuse the original Hocket audio registrations. Keep the existing renderer
    slot unique and independent from the deprecated idle send optimization."""
    import json
    from ..formats import sha
    raw = (item.root/'SpraySites.json').read_bytes()
    require(sha(raw)=='980f7f9488d400a7215d26388150697668a51e335f5d9375076c6803039e1603',
            'Review Hocket audio source declarations')
    info = json.loads(raw)
    rows = list(profile['patches'])
    services = dict(profile['services'])
    require(SPRAY_SERVICE not in services and not any(
        p.get('symbol','').startswith('sdk_hprobe_') for p in rows), 'Duplicate Spray provider')
    renderer = [p for p in rows if p.get('symbol')=='sdk_idle_render']
    require(len(renderer)==1, 'Expected one SDK voice renderer')
    old = renderer[0]
    require(old.get('service')=='idle' and old.get('call') is True and not old.get('symbols') and
            [old['address'],old['file_offset'],old['before'],'sdk_hprobe_render']==info[-1],
            'Review the voice renderer against the Hocket source')
    # This profile exists only during an authenticated liminal_notes session.
    # Hocket delegates to idle when it is linked. Never enable idle as a dependency.
    services[SPRAY_SERVICE]=['extension']
    rows[rows.index(old)]=dict(old, service=SPRAY_SERVICE, symbol=info[-1][-1])
    for address,offset,before,symbol in info[:-1]:
        rows.append(dict(kind='hook',address=address,file_offset=offset,before=before,
                         length=len(bytes.fromhex(before)),call=True,service=SPRAY_SERVICE,symbol=symbol))
    return {**profile, 'patches':rows, 'services':services}


def liminal_profile(profile, stage, machines):
    """Select all three reviewed calls or none. Preserve SDK reconstruction and stock validation."""
    from ..formats import sha
    from ..pipeline import check_patch_boundaries, reviewed_profile_sha256
    items = [i for i in stage.items if i.name == LIMINAL_PROVIDER]
    if not items:
        return profile
    require(len(items) == 1 and profile['id'] == TARGET and reviewed_profile_sha256() ==
            '753ee24b9d492ec3a70d3712d5f0f773e0a74e39f7dc88cb695018539d48126e',
            'Review final note delivery against this SDK profile')
    item = items[0]
    require(not item.redirects and any(m.id == 'morphcapture' and m.manifest_kind == 'controller' and
            {'store', 'play'} <= set(m.definition['resources'].get('trackControl', {}).get('writes', [])) and
            m.root.resolve() / 'platform' / LIMINAL_PROVIDER == item.root for m in machines)
            and any(e.id == LIMINAL_PROVIDER for e in linked_extensions(machines)),
            'Final notes require the private Morph controller and its clock')
    stage.verify()
    files = ''.join(f'{name} {digest}\n' for name, digest in sorted(item.files.items()))
    expected = '08bba4722b170472fb6de92798fb147fe17a3d68a71f6e5072b7faf2cc551eff' if any(i.name=='liminal_triggers' for i in stage.items) else LIMINAL_FILES
    require(sha(files.encode()) == expected, 'Review changed final note provider sources')
    names = {name for name, _, _ in LIMINAL_SITES}
    require(LIMINAL_SERVICE not in profile['services'] and not any(
        p.get('symbol') in names or names.intersection(p.get('symbols', {}).values())
        for p in profile['patches']), 'Duplicate final note service or symbol')
    # The pinned 1.46 senders each use one absolute CALL.A. All eight bytes
    # participate in normal SDK preimage validation and reconstruction.
    extra = [dict(kind='hook', address=hex(address), file_offset=hex(offset),
                  length=8, before='00dea011c00e0000', symbol=symbol,
                  service=LIMINAL_SERVICE, call=True)
             for symbol, address, offset in LIMINAL_SITES]
    result = {**profile, 'patches': [*profile['patches'], *extra],
              'services': {**profile['services'], LIMINAL_SERVICE: ['extension']}}
    # The full sample service already offers physical turns to InstrumentPanel.
    # An isolated controller needs only that one existing SDK input path.
    result = instrument_sample_input(result, machines)
    result = spray_profile(result, item)
    check_patch_boundaries(result, len(profile['patches']) + 3 + 5)
    return result


def configuration(entries=None, layout=None, memory=STANDARD, late=False):
    """The profile for the chosen memory (memory.memory_profile), the collection's machines
    numbered by the layout (a Collection, carrying its extensions), and their link-time IDs.
    Entries are machines.read_collection's. `late`: a hardware-profiling package's late-block
    counter (the late_blocks service), which the manifest records."""
    from . import (
        CPU_EXTENSION, LATE_BLOCKS, active_services, check_unit_sources, service_users,
        shipped_hot_code_plan
    )
    require(type(late) is bool, 'Late blocks must be a boolean')
    profile = config()
    knowledge.check_profile(include_docs=False)
    stock_tables.check_profile(profile)
    stock_limits.check_profile(profile)
    release_floor.check_profile(profile, document(ROOT / extensions.PROFILE)['capabilities'])
    load_governor.check_profile(profile, document(ROOT / extensions.PROFILE)['capabilities'])
    data_moves.check_profile(profile)
    l2_loader.check_profile(profile)
    extensions.check_profile(profile)
    rom_float.check_profile(profile)
    check_unit_sources()
    require([p['kind'] for p in profile['patches']].count('startup') == 1, 'Expected one startup label edit')
    from .. import local_platform
    machines = Collection(collection(entries, layout), extensions.check_collection(
        [extensions.extension_at(e['extension']) for e in entries or () if 'extension' in e] + local_platform.subscribers()),
        {**{key: e[key] for e in entries or () for key in COLLECTION_INPUTS if key in e},
         **({LATE_BLOCKS: True} if late else {})})
    extensions.check_coverage(profile, machines.extensions)
    # The deprecated idle's send hook (SendFx.cpp) reads stock data fast_memory moves at its stock addresses.
    require(not {'idle', data_moves.SERVICE} <= {c for e in machines.extensions for c in e.capabilities},
            'fast_memory and the deprecated idle cannot be built together: the idle send hook reads the data '
            'fast_memory moves where stock keeps it')
    # hot_code never builds without its step: selected, it runs with a plan or the build stops (the step itself stops
    # on a plan that does not match the stock firmware). The SDK's cpu extension always runs with the SDK's shipped
    # plan for the firmware (shipped_hot_code_plan): a plan the collection names is ignored, said on stderr when it
    # differs (a fetched catalog names the shipped one). Another extension selecting hot_code runs with the
    # collection's plan, else the shipped one. A plan offers hot_code only with an extension that selects it
    # (hot_code_offered); without one it is unused, so a fetched catalog builds without the cpu extension as before.
    if hot_code.SERVICE in active_services(profile, service_users(machines)):
        shipped, named = shipped_hot_code_plan(profile), machines.inputs.get(hot_code.SERVICE)
        cpu = any(e.id == CPU_EXTENSION for e in machines.extensions if hot_code.SERVICE in e.capabilities)
        require(shipped is not None or (named is not None and not cpu),
                f'hot_code is selected but the SDK ships no hot-code plan for {profile["id"]} '
                f'(profiles/{profile["id"]}-hot-code.json){"" if cpu else " and the collection names none"}: '
                'the build stops rather than run without hot code (docs/cpu-capabilities.md#hot_code)')
        if cpu or named is None:
            if named is not None and document(Path(named)) != document(shipped):  # same plan, any spelling
                print(f'WARNING: the cpu extension always builds hot code with the SDK plan: ignoring the '
                      f'collection plan {named} (docs/cpu-capabilities.md#hot_code)', file=sys.stderr)
            elif named is None:
                print(f'INFO: hot_code runs with the SDK plan, {shipped.relative_to(ROOT).as_posix()} '
                      '(docs/cpu-capabilities.md#hot_code)', file=sys.stderr)
            machines.inputs[hot_code.SERVICE] = str(shipped)
    # The reviewed profile passes every check above; the larger layout moves only the module
    # base and the heap edits' immediates.
    # With it, a heap synth keeps its voices in module memory (voice_heap.on_heap), as the
    # builder's larger-memory option links its units built for it (builder/core.mjs memoryKit).
    profile = memory_profile(profile, memory)
    if stage := local_platform.ACTIVE.get():
        profile = liminal_profile(stage.profile(profile), stage, machines)
    definitions = dict(DEFINITIONS)
    from .mic_transport import with_transport
    profile, mic_transport = with_transport(profile, stage, machines)
    if mic_transport or audio_telemetry.users(machines):
        definitions.update(TELEMETRY_DEFINITIONS)
    if rom_float.users(machines):
        definitions.update(rom_float.definitions(profile))
    for m in machines:
        if m.kind == 'player':
            definitions[m.prefix + '_player_id'] = m.identity['player']
            definitions[m.prefix + '_page_id'] = m.identity['page']
        elif m.kind == 'effect':
            definitions[m.prefix + '_fx_id'] = m.identity['effect']
            definitions[m.prefix + '_fx_page_id'] = m.identity['page']
        else:
            definitions[m.prefix + '_engine_id'] = m.identity['engine']
            definitions[m.prefix + '_page_id'] = m.sample_page if m.kind == 'sample' else m.identity['page']
            if m.kind == 'sample' and m.display != 'stock':   # a sample engine's own screen
                definitions[m.prefix + '_screen_page_id'] = m.identity['page']
    return profile, machines, definitions
