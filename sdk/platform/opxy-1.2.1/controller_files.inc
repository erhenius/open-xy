#include <opxy/controller_files.hpp>
namespace {
bool file_owner() { return callback_machine() && !input.muted && !muted(input.track); }
bool controller_path(char (&path)[64],const char* suffix) {
    if (!suffix || !file_owner()) return false;
    const auto* m=hosts[input.track];
    const u32 n=m->file_prefix_length;
    if (!n || n>16 || !m->name) return false;
    for (u32 j=0;j<sdk_control_machine_count;++j) {
        const auto& other=sdk_control_machines[j];
        if (&other==m || other.file_prefix_length!=n || !other.name) continue;
        u32 i=0;
        while(i<n && m->name[i] && other.name[i]==m->name[i]) ++i;
        if(i==n)return false;
    }
    const char root[]="/fat32/";
    u32 pos=0;
    for (char c:root) if(c)path[pos++]=c;
    for(u32 i=0;i<n;++i){
        const char c=m->name[i];
        if(!((c>='a' && c<='z') || (c>='0' && c<='9')))return false;
        path[pos++]=c;
    }
    path[pos++]='-';
    bool extension=false;
    for(u32 i=0;pos+1<sizeof path;++i){
        const char c=suffix[i];
        if(!c){path[pos]=0;return i && extension && suffix[i-1]!='.';}
        if(c=='.'){if(!i || extension)return false;extension=true;}
        else if(!((c>='a' && c<='z') || (c>='0' && c<='9') || c=='-'))return false;
        path[pos++]=c;
    }
    return false;
}
void* file_open(const char* path,const char* mode){return stock<void*(const char*,const char*)>(0x8fed0348)(path,mode);}
int file_close(void* f){return stock<int(void*)>(0x8fed00ae)(f);}
u32 file_read(void* f,u8* p,u32 n){return stock<u32(void*,u32,u32,void*)>(0x8fed05bc)(p,1,n,f);}
void* scan_open(const char* path,bool create) {
    void* f=file_open(path,"rb");
    if(f || !create)return f;
    f=file_open(path,"ab");
    if(!f || file_close(f) || !file_owner())return nullptr;
    return file_open(path,"rb");
}
}
namespace opxy { namespace control { namespace files {
u32 read(const char* suffix,u8* data,u32 capacity,bool create) {
    char path[64];
    if(!data || !capacity || capacity>8192 || !controller_path(path,suffix))return error;
    void* f=scan_open(path,create);
    if(!f)return create?error:0;
    u8 extra;
    const u32 n=file_read(f,data,capacity), tail=file_read(f,&extra,1);
    return file_close(f) || tail || !file_owner()?error:n;
}
bool empty(const char* suffix){
    char path[64];
    if(!controller_path(path,suffix))return false;
    void* f=scan_open(path,true);
    if(!f)return false;
    u8 extra;const u32 n=file_read(f,&extra,1);
    return !file_close(f) && !n && file_owner();
}
bool write(const char* suffix,const u8* data,u32 size,bool append_if_empty){
    char path[64];
    if(!data || !size || size>8192 || !controller_path(path,suffix) ||
       (append_if_empty && !empty(suffix)))return false;
    void* f=file_open(path,append_if_empty?"ab":"wb");
    if(!f)return false;
    const u32 n=stock<u32(const void*,u32,u32,void*)>(0x8fed0780)(data,1,size,f);
    return !file_close(f) && n==size && file_owner();
}
}}}
