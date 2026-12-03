"""BAR press actions for the stock OP-XY 1.2.1 GUI role."""
from .pipeline import check_patch_boundaries


def configure(profile):
    service = 'bar_controls'
    profile['services'][service] = [service]
    profile.setdefault('extension_private_services', {})[service] = service
    for address, offset, before, symbol in (
        ('0x8c08425c', '0xbb498', '00e80000f4052132', 'sdk_bar_press'),
        ('0x8c0844ac', '0xbb6e8', '093200e80000fd05', 'sdk_bar_shift_press'),
    ):
        profile['patches'].append(dict(kind='hook', address=address, file_offset=offset,
            length=8, before=before, symbol=symbol, call=False, service=service))
    for address, offset, before, symbol in (
        ('0x8d5214d8', '0x158734', 'ffe368ef', 'sdk_bar_finish_frame'),
        ('0x8d547698', '0x17e8f4', '00e3dca4', 'sdk_bar_roll_notes'),
        ('0x8d592dec', '0x1ca048', 'ffe3eea3', 'sdk_bar_step_notes'),
        ('0x8d54763c', '0x17e898', 'fee3f0c3', 'sdk_bar_draw_strip'),
    ):
        profile['patches'].append(dict(kind='hook', address=address, file_offset=offset,
            length=4, before=before, symbol=symbol, call=True, service=service))
    profile['patches'].append(dict(kind='hook', address='0x8d588190', file_offset='0x1bf3ec',
        length=8, before='00deed8fb4520000', symbol='sdk_bar_new_slots', call=True, service=service))
    profile['patches'].append(dict(kind='hook', address='0x8d588a08', file_offset='0x1bfc64',
        length=8, before='00deed8fb4520000', symbol='sdk_bar_new_slots', call=True, service=service))
    profile['patches'].append(dict(kind='hook', address='0x8d599b10', file_offset='0x1d0d6c',
        length=8, before='00e80800e3055730', symbol='sdk_bar_dense_load', call=False, service=service))
    profile['patches'].append(dict(kind='hook', address='0x11a0aadc', file_offset='0xe16c',
        length=8, before='00de5a8d00b80000', symbol='sdk_bar_dense_clock', call=True, service=service))
    # Accept all eight zero-based pages. Keep the stock three-bit DEPOSIT and
    # its out-of-range fallback. 390e is the unsigned compare used at 8d538130.
    profile['patches'].append(dict(kind='limit', address='0x8d5874a2',
        file_offset='0x1be6fe', length=2, before='190d', after='390e', service=service))
    check_patch_boundaries(profile, len(profile['patches']))


def companion_unit(platform, folder):
    """Extend the already composed SDK serializer, including other machines' sections."""
    source = (platform / 'project_companion.cpp').read_text()

    def edit(before, after):
        nonlocal source
        if source.count(before) != 1:
            raise ValueError(f'Unexpected project serializer on SDK 1.17 near {before!r}')
        source = source.replace(before, after)

    edit('// The control service', 'int bar_edit_saved(void*,opxy::u8*,unsigned*,unsigned);\n'
         'void bar_edit_loaded(void*,const opxy::u8*,unsigned,unsigned,unsigned);\n// The control service')
    edit('    void number(u32 v)', '    bool complete = true;\n    void number(u32 v)')
    edit('if (length_) file_write(text, length_, 1, file_);',
         'if (length_ && file_write(text,length_,1,file_)!=1) complete=false;')
    edit('void write_companion(void* project,', '#include "bar_edit_write.inc"\n\n'
         'void write_companion(BarSave& state, void* project,')
    edit('const u32 locks = sdk_project_locks_size(project, locks_budget());',
         'const u32 budget=locks_budget(), reserve=state.reserve;\n'
         '    const u32 locks=sdk_project_locks_size(project,budget>reserve ? budget-reserve : 0);')
    edit('sdk_companion_reserved = locks;', 'sdk_companion_reserved = locks+reserve;')
    edit("    // Track control's section goes here", "    write_bar_row(w,state);\n    // Track control's section goes here")
    edit('    file_close(file);\n}\n\n// Reading,', '    state.complete=stock<int(File*)>(0x8fed00ae)(file)==0 && w.complete;\n}\n\n// Reading,')
    edit('// Other owners\' sections whose last value', '#include "bar_edit_read.inc"\n\n// Other owners\' sections whose last value')
    edit('    Parser p(file);','    reset_track_reads();\n    Parser p(file);')
    edit("        sections = p.peek()", "        reset_track_reads();\n        sections = p.peek()")
    edit('            if (!section_name(name))', '''            const int bar_track=section_track(name);
            if (bar_track>=0) {
                bool ok;
                if (!edit_section(p,ok,edit_tracks[bar_track])) return false;
                if (!note_section(name,ok)) valid=false;
                return true;
            }
            if (!section_name(name))''')
    edit('    if(machines_apply)remap(', '    if (machines_apply) load_track_reads(project);\n    if(machines_apply)remap(')
    edit('    const u32 saved = save(project, path);', '    static BarSave state;\n    state.capture(project);\n    const u32 saved = save(project, path);')
    edit('        write_companion(project,', '        write_companion(state,project,')
    edit('    return saved;', '    return state.reserve && !state.complete ? 0 : saved;')
    target = folder / 'bar_project_companion.cpp'
    target.write_text(source)
    return target
