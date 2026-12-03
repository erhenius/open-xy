"""Native Hocket voice-probe hooks for a selected Hocket player on stock OS 1.2.1."""
from functools import wraps
from .formats import require
from .pipeline import check_patch_boundaries

# The file offset and the original instruction are also verified by the OS assembler.
SITES = (
    (0x8d57d6c8, 0x1b4924, "00e338c0", "sdk_hprobe_emit_hook"),
    (0x8d4dc4de, 0x11373a, "00dea011c00e0000", "sdk_hprobe_queue"),
    (0x8d5b1598, 0x1e87f0, "ffe364fe", "sdk_hprobe_dispatch"),
    (0x8d5b171e, 0x1e8976, "ffe3a1fd", "sdk_hprobe_dispatch"),
    (0x8d51a8cc, 0x151b28, "00de0204c4300000", "sdk_hprobe_fresh"),
    (0x8d51add2, 0x15202e, "aee66400", "sdk_hprobe_pending_hook"),
    (0x8d51ae14, 0x152070, "00de0204c4300000", "sdk_hprobe_promote"),
    (0x8d51c7a6, 0x153a02, "ffe302fa", "sdk_hprobe_render"),
)


def extend(profile):
    require(profile['stock_sha256'] == '60358afdaa9b58ed40411602f6d5d4e1e3e02553ff2da7e25038e71dd002b52f',
            'Hocket voice probe requires stock 1.2.1')
    patches = [dict(kind='hook', address=hex(site), file_offset=hex(offset), length=len(before)//2,
                    before=before, symbol=symbol, call=True, service='hocket_probe')
               for site, offset, before, symbol in SITES if symbol != 'sdk_hprobe_render']
    # Reuse the SDK's two project-clear sites whether control, Hocket or both are selected.
    clears = {'sdk_project_clear': 'sdk_hocket_new', 'sdk_project_clear_random': 'sdk_hocket_random'}
    existing = [dict(item, service='hocket_project_clear', symbol=clears[item['symbol']])
                if item.get('symbol') in clears else item for item in profile['patches']]
    services = dict(profile['services'], hocket_probe=['hocket_probe'],
                    hocket_project_clear=[*profile['services']['control'], 'hocket_probe'])
    # Staging's optional idle cut also wraps the stock voice renderer. Keep one
    # instruction edit. Hocket calls the idle renderer when its unit is linked.
    site, offset, before, symbol = next(row for row in SITES if row[3] == 'sdk_hprobe_render')
    matches = [i for i, patch in enumerate(existing) if patch.get('address') == hex(site)]
    require(len(matches) == 1, 'Expected one SDK voice renderer hook')
    i = matches[0]
    idle = existing[i]
    require(idle.get('service') == 'idle' and idle.get('symbol') == 'sdk_idle_render' and
            idle.get('before') == before and int(idle['file_offset'], 16) == offset and idle.get('call') is True,
            'Unrecognized SDK voice renderer hook')
    services['hocket_voice_render'] = [*services['idle'], 'hocket_probe']
    existing[i] = dict(idle, service='hocket_voice_render', symbol=symbol,
                       symbols={'hocket_probe': symbol, 'idle': idle['symbol']})
    expanded = dict(profile, services=services, patches=existing + patches)
    check_patch_boundaries(expanded, len(expanded['patches']))
    return expanded

def units():
    """The two platform units are needed exactly when Hocket is in this link."""
    return [('sdk/' + step + '.o', None, step)
            for step in ('hocket_probe', 'hocket_probe_hooks')]


def with_service(standard_users):
    """Keep the SDK and extension service choices, then add Hocket's own."""
    @wraps(standard_users)
    def users(machines):
        selected = standard_users(machines)
        if any(m.kind == 'player' and m.id == 'hocket' for m in machines):
            return selected + ['hocket_probe']
        return selected
    return users
