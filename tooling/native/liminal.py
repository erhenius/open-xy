"""Composition rules for the local Liminal Operator base. No devices or network."""
from pathlib import Path
from ..formats import require, sha
from ..pipeline import ROOT, document

PINS = document(ROOT / 'liminal/sources.json')
UNITS = {'liminal_bar': ('bar_navigation', 'Bar.cpp'),
         'liminal_aux': ('aux_modulation', 'AuxMod.cpp')}


def fingerprint(root):
    """Hash a portable inventory including the extension entry points and tests."""
    root = Path(root).resolve(strict=True)
    records = []
    for path in root.rglob('*'):
        require(not path.is_symlink() and path.resolve() == path, 'Redirected Liminal input')
        if path.is_dir():
            continue
        name = path.relative_to(root).as_posix()
        require(path.is_file() and all(c.isprintable() for c in name), 'Invalid Liminal input')
        records.append(f'{name} {sha(path.read_bytes())}\n')
    return sha(''.join(sorted(records)).encode('utf-8'))


def selections(stage, machines):
    """Only enable an adapter for its reviewed local provider and owning extension."""
    items = {p.name: p for p in stage.items}
    selected = {}
    for step, (provider, _) in UNITS.items():
        item = items.get(provider)
        if not item:
            continue
        key = step.removeprefix('liminal_')
        pin = PINS[key]
        owner = Path(pin['folder']).name
        matches = [e for e in machines.extensions if e.id == owner]
        require(len(matches) == 1, f'{provider} needs one {owner} extension')
        extension = matches[0]
        root = extension.root.resolve()
        require(item.root == root / 'platform' / provider and
                stage.owners.get(root) == ['platform/' + provider] and
                not item.redirects and not item.symbols and not item.record.get('patches') and
                not extension.live_input and not extension.live_input_controls and
                fingerprint(root) == pin['sha256'], f'Unreviewed Liminal extension: {owner}')
        selected[step] = item
    return selected


def unit_source(stage, step, includes, defines):
    """Give each unit only its own extension headers and any selected shared input."""
    provider, source = UNITS[step]
    items = {p.name: p for p in stage.items}
    paths = [*includes, str(items[provider].headers)]
    flags = tuple(defines)
    if provider == 'aux_modulation' and 'liminal_triggers' in items:
        paths.append(str(items['liminal_mic'].headers))
        flags += ('-DLO_SHARED_MIC=1',)
    return 'cxx', str(ROOT / 'liminal' / source), paths, flags

def project_providers():
    """Local selections share the SDK's single companion writer, even with no controller."""
    from ..local_platform import ACTIVE
    stage = ACTIVE.get()
    names = {'liminal_projects', 'liminal_notes', 'bar_navigation', 'aux_modulation'}
    return names.intersection(item.name for item in stage.items) if stage else set()
