#include <opxy/controller_project.hpp>
namespace {
struct Assignment { u32 project, generation; const ControlMachine* machine; };
Assignment assignments[control::all_tracks];
u32 next_assignment;
bool assigned(control::project::Ref ref) {
    if (!ref.generation || ref.host >= control::all_tracks || word(kProjectLoading)) return false;
    const auto& a=assignments[ref.host];
    return a.generation==ref.generation && a.project==word(0x840a0524) &&
           a.machine==hosts[ref.host] && a.machine==owner(ref.host);
}
const u32 pattern_stride=0x53f4, track_stride=0x53f44;
u32 track_first(u32 project,u32 track) { return project+0xd7c+track*track_stride; }
bool pattern_at(control::project::Ref ref,u32 track,u32 number,u32 count,u32& block) {
    if (track>=control::tracks || number>=count || count>16 || !assigned(ref) ||
        !control::project::in_callback(ref) || muted(ref.host)) return false;
    const u32 first=track_first(assignments[ref.host].project,track);
    if (word(first+0x53f40)!=count) return false;
    block=first+number*pattern_stride;
    return true;
}
}
namespace opxy { namespace control { namespace project {
Ref acquire() {
    const auto* m=callback_machine();
    if (!m) return {};
    const u32 host=input.track, p=word(0x840a0524);
    auto& a=assignments[host];
    if (!a.generation || a.project!=p || a.machine!=m) {
        if (!++next_assignment) ++next_assignment;
        a={p,next_assignment,m};
    }
    return {host,a.generation};
}
bool scene(Ref ref,u32& number,bool& is_muted) {
    if (!assigned(ref)) return false;
    number=byte(assignments[ref.host].project+6);
    is_muted=muted(ref.host);
    return true;
}
bool in_callback(Ref ref) {
    return input.read_stored && ref.host==input.track && assigned(ref);
}
static bool selected_for(Ref ref,u32 track,Pattern& pattern) {
    const u32 first=track_first(assignments[ref.host].project,track);
    const u32 block=pattern_block(track), count=word(first+0x53f40);
    if (!block || block<first || count>16 || (block-first)%pattern_stride) return false;
    const u32 number=(block-first)/pattern_stride;
    if (number>=(count?count:1)) return false;
    pattern={number,count,word(block+0x18),word(block+0x28)};
    return true;
}
bool selected_pattern(Ref ref,u32 track,Pattern& pattern) {
    return (track<tracks || track==ref.host) && assigned(ref) && selected_for(ref,track,pattern);
}
static void shift_row(u32 track,ShiftRow& row) {
    row={};row.engine=track_engine(track);
    // SDK catalog membership is immutable. Read readiness and row values
    // again, including after an assignment or instrument change.
    static u32 engines[tracks], first_row[tracks];
    u32 first=0;
    if (first_row[track] && engines[track]==row.engine) first=first_row[track]-1;
    else {
        while(first<sdk_synth_control_count && sdk_synth_controls[first].engine()!=row.engine) ++first;
        engines[track]=row.engine;first_row[track]=first+1;
    }
    for (u32 n=first;n<sdk_synth_control_count;++n) {
        const auto& m=sdk_synth_controls[n];
        if (m.engine()!=row.engine || m.effect || m.ready()!=1 || !m.synth_shift) continue;
        const auto& s=*m.synth_shift;
        row.count=s.count<8?s.count:8;
        for(u32 i=0;i<8;++i) {
            row.choices[i]=i<row.count?s.choices[i]:1;
            row.defaults[i]=i<row.count?s.defaults[i]:0;
        }
        break;
    }
}
bool snapshot(Ref ref,Snapshot& current) {
    if(!assigned(ref))return false;
    current.scene=byte(assignments[ref.host].project+6);
    if(!selected_for(ref,ref.host,current.host))return false;
    for(u32 t=0;t<tracks;++t){
        if(!selected_for(ref,t,current.instruments[t]))return false;
        shift_row(t,current.rows[t]);
    }
    return assigned(ref) && current.scene==byte(assignments[ref.host].project+6);
}
bool read_current(Ref ref,u32 t,const u32* indices,u32 count,i32* values){
    if(!in_callback(ref) || input.muted || t>=tracks || !indices || !values || !count ||
       count>track_parameters)return false;
    const u32 block=pattern_block(t), scene=byte(assignments[ref.host].project+6);
    if(!block)return false;
    for(u32 i=0;i<count;++i)if(indices[i]>=track_parameters)return false;
    for(u32 i=0;i<count;++i)values[i]=stored_word(block,indices[i]);
    return in_callback(ref) && byte(assignments[ref.host].project+6)==scene && pattern_block(t)==block;
}
bool departed(Ref ref,u32 t,u32 number,u32 count,Pattern& pattern) {
    u32 block;
    if (!pattern_at(ref,t,number,count,block) || block==pattern_block(t)) return false;
    pattern={number,count,word(block+0x18),word(block+0x28)};
    return true;
}
bool stored(Ref ref,u32 t,const Pattern& p,u32 index,i32& value) {
    if (index>=track_parameters || !in_callback(ref) || input.muted) return false;
    u32 block;
    if (!p.count && !p.number) {
        Pattern current;
        if(!selected_pattern(ref,t,current) || current.count || current.number) return false;
        block=pattern_block(t);
    } else if (!pattern_at(ref,t,p.number,p.count,block)) return false;
    if (word(block+0x18)!=p.engine || word(block+0x28)!=p.filter) return false;
    value=stored_word(block,index);
    return true;
}
bool restore(Ref ref,u32 t,const Pattern& p,u32 index,i32 expected,i32 value) {
    u32 block;
    if (index>=track_parameters || value<0 || !pattern_at(ref,t,p.number,p.count,block) ||
        block==pattern_block(t) || word(block+0x18)!=p.engine || word(block+0x28)!=p.filter ||
        stored_word(block,index)!=expected) return false;
    *at<i32>(block+0x3864+index*4)=value;
    return true;
}
}}}
