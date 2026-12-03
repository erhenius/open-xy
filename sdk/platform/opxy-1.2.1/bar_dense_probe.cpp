// dev.7 qualification of the stock playback reader. Project files are read only.
#include "bar_edit.hpp"
#include "stock.hpp"
using namespace opxy;
using namespace opxy::platform;
using bar_dense::Image;
using opxy::platform::notes::Container;

extern "C" {
u32 sdk_bar_dense_load(u8*,const char*) __asm__("sdk_bar_dense_load");
u32 sdk_bar_dense_stock_load(u8*,const char*) __asm__("sdk_bar_dense_stock_load");
void* sdk_bar_dense_clock(void*) __asm__("sdk_bar_dense_clock");
}

namespace {
struct Probe {
    Image image;
    bar_edit::State edit;
    const Container* owner;
    u32 revision;
    bool checked;
};
struct ProjectBank {
    const u8* project;
    Probe tracks[8];
    void clear() {
        for (auto& track : tracks) {
            track.owner=nullptr;
            track.edit.enabled=false;
            track.edit.count=0;
            track.checked=false;
        }
    }
};
ProjectBank banks[2]; // Pending and playing projects have separate views.
ProjectBank* find_bank(const void* project) {
    for (auto& bank : banks) if (bank.project==project) return &bank;
    return nullptr;
}
u8* track_pattern(void* project,unsigned track) {
    return static_cast<u8*>(project)+0xd7c+track*0x53f44;
}

unsigned fixture_rows(const char* path) {
    if (!path) return 0;
    unsigned n = 0, start = 0;
    while (n < 256 && path[n]) {
        if (path[n] == '/') start = n + 1;
        ++n;
    }
    if (n == 256 || n - start != 7) return 0;
    const char* s = path + start;
    if (s[0] != 'N' || s[4] != '.' || s[5] != 'x' || s[6] != 'y') return 0;
    if (s[1] == 'E' && s[2] == 'D' && s[3] == '1') return 121;
    if (s[1] == '1' && s[2] == '2' && s[3] == '1') return 1;
    if (s[1] == '2' && s[2] == '4' && s[3] == '0') return 120;
    return 0;
}

void activate(Probe& probe, u8* project, const char* path) {
    const unsigned rows = fixture_rows(path);
    if (!rows) return;
    u8* pattern = project + 0xd7c + 3*0x53f44;
    if (*reinterpret_cast<const u32*>(pattern+0x53f40)!=1 || pattern[0]!=128) return;
    auto* source = reinterpret_cast<const Container*>(pattern+0x457c);
    if (bar_dense::build(probe.image,*source,rows == 121 ? 1 : rows)) {
        probe.edit.enabled = rows == 121;
        probe.edit.limit = 1;
        probe.checked = false;
        probe.owner = source;
    }
}
}

u32 sdk_bar_dense_load(u8* project,const char* path) {
    // Stock deserializes into its pending buffer. An address reused for
    // another song must lose its old view, also on a failed/partial load.
    ProjectBank* dest = nullptr;
    const Address active = word(0x840a0524);
    for (auto& probe : banks) {
        if (probe.project == project) { dest = &probe; break; }
        if (!dest && reinterpret_cast<Address>(probe.project) != active) dest = &probe;
        if (!probe.project) dest = &probe;
    }
    if (dest) dest->clear();
    const u32 ok = sdk_bar_dense_stock_load(project,path);
    if (ok && project && dest && reinterpret_cast<Address>(project) != active) {
        dest->project = project;
        activate(dest->tracks[3],project,path);
    }
    return ok;
}

void* sdk_bar_dense_clock(void* clock) {
    auto* src = stock<Container*(void*)>(0x8d5ab800)(clock);
    auto* bank=find_bank(reinterpret_cast<const void*>(word(0x840a0524)));
    if (!src || !bank || word(0x840a0528)) return src;
    for (auto& p : bank->tracks) {
        if (!p.owner || p.owner != src) continue;
        if (p.edit.enabled) {
            if (!p.edit.count) return src;
            if (!p.checked || !bar_edit::current(p.image,*src,p.edit)) {
                p.checked=bar_edit::project_view(p.image,*src,p.edit);
                if (!p.checked) return src;
            }
            return &p.image;
        }
        if (src->count != 120) return src;
        const u32 revision = word(0x840a0530);
        if (!p.checked || p.revision != revision) {
            if (!bar_dense::rows_match(*src,p.image)) { p.owner=nullptr; return src; }
            p.revision = revision;
            p.checked = true;
        }
        return &p.image;
    }
    return src;
}

bool bar_edit_page(unsigned track, unsigned page, Container* selected) {
    if (track>=8) return false;
    const Address active=word(0x840a0524);
    if (!selected || !active) return false;
    // An ordinary eight-bar, single-pattern instrument track can opt in when it fills.
    // Page presses in other layouts do not assign or reuse pattern storage.
    auto* project=reinterpret_cast<u8*>(active);
    auto* pattern=track_pattern(project,track);
    if (selected!=reinterpret_cast<Container*>(pattern+0x457c)) return false;
    ProjectBank* bank=find_bank(project);
    if (!bank && !word(0x840a0528)) {
        for (auto& candidate:banks) if (!candidate.project) {
            candidate.project=project;
            bank=&candidate;
            break;
        }
    }
    Probe* owner=bank ? &bank->tracks[track] : nullptr;
    if (owner && !owner->owner && selected->count==120 && pattern[0]==128 &&
        *reinterpret_cast<const u32*>(pattern+0x53f40)==1 && bar_dense::clearable(*selected)) {
        owner->owner=selected;
        owner->edit.count=0;
        owner->edit.limit=120;
        owner->edit.enabled=true;
        owner->checked=false;
    }
    if (!owner || !owner->edit.enabled || owner->owner!=selected) return false;
    // A dev.8 take keeps its original layout until a full bank needs more room.
    if (owner->edit.limit==1 && owner->edit.count==1 && selected->count==120 &&
        !bar_edit::on_page(owner->edit.parked[0],page) && bar_dense::clearable(*selected))
        owner->edit.limit=120;
    if (!bar_edit::select(owner->edit,*selected,page,owner->image)) return false;
    owner->checked=false;
    return true;
}

// Return the row count, or -1 for a project without an edit bank.
int bar_edit_saved(void* project,u8* out,unsigned* limit=nullptr,unsigned track=3) {
    ProjectBank* bank=find_bank(project);
    if (!bank || !project || track>=8) return -1;
    const Probe& p=bank->tracks[track];
    if (!p.edit.enabled || !p.owner) return -1;
    if (limit) *limit=p.edit.limit;
    for (unsigned i=0;i<p.edit.count;++i) {
        const u8* row=reinterpret_cast<const u8*>(&p.edit.parked[i]);
        for (unsigned j=0;j<11;++j) out[i*12+j]=row[j];
        out[i*12+11]=0;
    }
    return int(p.edit.count);
}
void bar_edit_loaded(void* project,const u8* bytes,unsigned length,unsigned limit=1,unsigned track=3) {
    if (!project || track>=8 || (limit!=1 && limit!=120) || length%12 || length>limit*12) return;
    auto* pattern=track_pattern(project,track);
    if (*reinterpret_cast<const u32*>(pattern+0x53f40)!=1 || pattern[0]!=128) return;
    auto* c=reinterpret_cast<Container*>(pattern+0x457c);
    bool used[120];
    if (!bar_dense::valid(*c,used)) return;
    int previous=-1;
    for (unsigned pos=0;pos<length;pos+=12) {
        bar_dense::Note note;
        __builtin_memcpy(&note,bytes+pos,12);
        if (!bar_edit::supported(note) || note.padding || note.position<previous) return;
        previous=note.position;
    }
    ProjectBank* bank=find_bank(project);
    if (!bank) return;
    Probe& p=bank->tracks[track];
    if (length) __builtin_memcpy(p.edit.parked,bytes,length);
    p.edit.count=length/12;
    p.edit.limit=limit;
    p.edit.enabled=true;
    p.owner=c;
    p.checked=false;
}
extern "C" void sdk_bar_forget_active() __asm__("sdk_bar_forget_active");
void sdk_bar_forget_active() {
    if (word(0x840a0528)) return;
    const Address active=word(0x840a0524);
    auto* bank=find_bank(reinterpret_cast<const void*>(active));
    if (bank) bank->clear();
}

// Both project initializers reach this first slot-constructor call only after
// the stock loading guard. Preserve the original five constructor arguments.
extern "C" u32 sdk_bar_new_slots(u32,u32,u32,u32,u32) __asm__("sdk_bar_new_slots");
u32 sdk_bar_new_slots(u32 a,u32 b,u32 c,u32 d,u32 e) {
    sdk_bar_forget_active();
    return stock<u32(u32,u32,u32,u32,u32)>(0x8fed52b4)(a,b,c,d,e);
}

namespace bar_display {
// GUI readers supply separate storage. Never publish their snapshot into the
// scheduler cache or exchange editor slots while the transport is running.
const Container* snapshot(unsigned track,const Container* resident,Image& storage) {
    if (!resident || track>=8 || word(0x840a0528)) return resident;
    const auto* active=reinterpret_cast<const void*>(word(0x840a0524));
    const ProjectBank* bank=active ? find_bank(active) : nullptr;
    if (!bank) return resident;
    const Probe& p=bank->tracks[track];
    if (p.owner!=resident || !p.edit.enabled || !p.edit.count ||
        p.edit.count>opxy::platform::notes::capacity) return resident;
    bool used[opxy::platform::notes::capacity];
    if (!bar_dense::valid(*resident,used)) return resident;
    for (unsigned n=0;n<p.edit.count;++n) storage.more[n].note=p.edit.parked[n];
    bar_dense::merge(storage,*resident,p.edit.count);
    return &storage.base;
}
}
