"""OS 1.2.1 AUX modulation service, enabled only by the selected extension."""
from .pipeline import check_patch_boundaries

def configure(profile):
    profile['services']['aux_lfo'] = ['aux_lfo']
    profile.setdefault('extension_private_services', {})['aux_lfo'] = 'aux_lfo'
    for name, address, offset, before, symbol in (
        ('Stock duck display parameters on AUX', '0x8d542946', '0x179ba2', 'fce351aa', 'sdk_aux_lfo_draw_duck'),
        ('Stock element display parameters on AUX', '0x8d53fade', '0x176d3a', 'fce385c1', 'sdk_aux_lfo_draw_element'),
        ('Stock random display parameters on AUX', '0x8d540a9a', '0x177cf6', 'fce3a7b9', 'sdk_aux_lfo_draw_random'),
        ('Stock value display parameters on AUX', '0x8d543220', '0x17a47c', 'fce3e4a5', 'sdk_aux_lfo_draw_value'),
        ('AUX source and destination', '0x8d50f3f6', '0x146652', 'ffe3a9ff', 'sdk_aux_lfo_resolve'),
        ('Microphone input lane used in this block', '0x8d4ff38c', '0x1365e8', 'fee3ecdf', 'aux_lfo_mic_input_lane'),
        ('Physical mic observer', '0x8d4ff3c8', '0x136624', '00e300d8', 'aux_lfo_observe_mic'),
    ):
        profile['patches'].append(dict(kind='hook', name=name, address=address, file_offset=offset,
                                       length=4, before=before, symbol=symbol, call=True, service='aux_lfo'))
    profile['patches'].append(dict(
        kind='hook', name='Shift+M4 opens the AUX modulation chooser',
        address='0x8c08f704', file_offset='0xc6940', length=8, before='01e8000008601000',
        symbol='sdk_aux_lfo_shift_m4_hook', call=True, service='aux_lfo'))
    check_patch_boundaries(profile, len(profile['patches']))
