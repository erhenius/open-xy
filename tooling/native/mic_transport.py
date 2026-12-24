"""Keep one physical mic owner. AUX may subscribe to the R31 input service."""
from ..formats import require


def with_transport(profile, stage, machines):
    if not stage:
        return profile, False
    from .liminal import selections
    selected = selections(stage, machines)
    providers = {p.name:p for p in stage.items}
    app = providers.get('liminal_triggers')
    if not app:
        return profile, False
    source = providers.get('liminal_mic')
    notes = providers.get('liminal_notes')
    require(source and notes and not app.redirects and not app.symbols and
            app.record.get('requires')==[source.name,notes.name] and
            any(m.id=='morphcapture' and m.manifest_kind=='controller' and all(
                m.root.resolve()/'platform'/p.name==p.root for p in (notes,source,app)) for m in machines),
            'Expected one Morph controller, mic input and trigger subscriber')
    # A separate OS-free compiler fixture carries no hardware inputs at all.
    live = 'auxperformance' in providers
    names = ('aux_lfo_mic_input_lane','aux_lfo_observe_mic')
    require(tuple(h['to'] for h in source.redirects)==(names if live else ()) and
            all(h['kind']=='call' for h in source.redirects) and not source.symbols and
            not source.record.get('patches') and source.record['units']==[
                dict(source='aux_lfo_element.cpp', role='audio')], 'Incomplete microphone input pair')
    require(not any(h['to'] in names for p in stage.items if p!=source for h in p.redirects),
            'Duplicate internal microphone consumer registration')
    forbidden = {'mic_trigger','mic_triggers','mictriggers','aux_lfo','aux_modulation'}
    if 'liminal_aux' in selected:
        forbidden.remove('aux_lfo')  # Authenticated passive reader, never a second owner.
    require(not any(e.id in forbidden for e in machines.extensions),
            'Duplicate owner of the input or mic transport')
    services = dict(profile['services'])
    for service in ('audio_tick','telemetry'):
        require('audioTransport' in services[service] and 'extension' not in services[service],
                'Unexpected SDK transport service declaration')
        services[service] = [*services[service],'extension']
    return {**profile, 'services':services}, True
