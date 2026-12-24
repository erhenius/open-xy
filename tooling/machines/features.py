"""Feature availability is independent of the definition schema and compiler target."""
from ..formats import require

# An unlisted, otherwise valid feature is stable. A retired name stays here for diagnostics.
LIFECYCLE = {
    'romFloat': 'experimental',
    'hidePages': 'experimental',
    'step': 'experimental',
    'instrumentScreen': 'experimental',
    'instrumentInput': 'experimental',
    'instrumentMapping': 'experimental',
    'guardedEdits': 'experimental',
    'performanceSources': 'experimental',
    'presetStorage': 'experimental',
    'globalState': 'experimental',
    'ampEnvelope': 'experimental',
    'settled': 'experimental',
    'usbHost': 'experimental',
    'parameterEdit': 'removed',
}
EXPERIMENTAL = frozenset(name for name, state in LIFECYCLE.items() if state == 'experimental')


def opt_ins(record, version, supported):
    """Validate the list before turning it into compiler options or enabling an adapter."""
    if 'experimental' not in record:
        return ()
    require(version[0] == 2, 'experimental requires an SDK 2.x range')
    names = record['experimental']
    require(isinstance(names, list) and all(isinstance(x, str) and x in supported for x in names)
            and len(set(names)) == len(names),
            f'expected distinct experimental feature names from {sorted(supported)}')
    return tuple(sorted(names))


def machine_features(record, version, definition, timed_step):
    names = opt_ins(record, version, EXPERIMENTAL - {'usbHost'})
    prefix = definition['resources'].get('trackControl', {}).get('presetPrefix')
    if prefix is not None or 'presetStorage' in names:
        require('presetStorage' in names and prefix and definition['id'].startswith(prefix),
                'presetStorage requires SDK 2 opt-in and a presetPrefix from the machine ID')
    if version[0] == 1:
        return names
    resources = definition['resources']
    require('parameterEdit' not in resources, 'SDK 2.x replaces parameterEdit with modelEdit')
    used = {key for key in ('romFloat', 'globalState', 'ampEnvelope') if resources.get(key)}
    for feature in ('guardedEdits', 'performanceSources', 'presetStorage'):
        if feature in names:
            control = resources.get('trackControl', {})
            require(control.get('unique') and control.get('aux'),
                    f'{feature} requires unique trackControl with an AUX assignment')
    if 'instrumentMapping' in names:
        require('instrumentInput' in names, 'instrumentMapping requires instrumentInput')
    if 'instrumentInput' in names:
        require('instrumentScreen' in names, 'instrumentInput requires instrumentScreen')
    if 'instrumentScreen' in names:
        control = resources.get('trackControl', {})
        require(control.get('unique') and control.get('aux'),
                'instrumentScreen requires unique trackControl with an AUX assignment')
    if definition.get('hidePages'):
        used.add('hidePages')
    if timed_step:
        used.add('step')
    allowed = used | ({'settled'} if record.get('kind') in ('synth', 'drum') else set())
    if record.get('kind') == 'controller':
        allowed |= {'instrumentScreen', 'instrumentInput', 'instrumentMapping',
                    'guardedEdits', 'performanceSources', 'presetStorage'}
    unused = set(names) - allowed
    require(not unused, f'Remove unused experimental features from machine.json: {sorted(unused)}')
    for name in sorted(used):
        require(name in names, f'add "{name}" to experimental in machine.json')
    return names
