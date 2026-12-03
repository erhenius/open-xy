// Stock only exposes matrix setters on leaves. Move each bound leaf on a
// visibility transition and keep the inactive grid out of the playhead frame.
struct GridView {
    typedef opxy::u32 u32;
    typedef opxy::i32 i32;
    typedef opxy::screen::Leaf Leaf;
    typedef opxy::screen::Base Base;
    struct Item { Leaf* node; i32 x; bool shown; };
    enum { number, knob, cell, on, ink, dim, play, cellParts };
    enum { back, rule, title, bankLabel, hint, mode, pressIcon, orderLabel, captureIcon, captureLabel, cancelIcon, commonCount };
    Item common[commonCount], cells[8][cellParts];
    i32 previous[8];
    u32 bank, timing;
    bool shuffled, recording, wasSpray;
    static void bind(Item& item,Base* base,const char* name,bool text) {
        using namespace opxy::screen;
        void* node=find(base,name);
        if (text) item.node=text_node(node);
        else if (PathNode* p=path_node(node)) item.node=&p->leaf;
        if (item.node) item.x=item.node->matrix[6];
        item.shown=true;
    }
    static void show(Item& item,bool visible) {
        if (!item.node || item.shown==visible) return;
        const u32 at[1]={6};
        const i32 value[1]={item.x+(visible?0:(640<<10))};
        opxy::screen::set_words(item.node,at,value);
        item.shown=visible;
    }
    static void write(Item& item,const char* value) {
        if (item.node) opxy::screen::set_text(item.node,value);
    }
    void init(Base* base) {
        static const char* const names[]={"grid_back","grid_rule","grid_title","grid_bank","grid_hint","grid_mode","grid_k1","grid_order","grid_k3","grid_capture","grid_k4"};
        for (u32 k=0;k<commonCount;++k) bind(common[k],base,names[k],k>=title && k!=pressIcon && k!=captureIcon && k!=cancelIcon);
        static const char prefixes[][12]={"grid_num","grid_knob","grid_cell","grid_on","grid_ink","grid_dim","grid_play"};
        for (u32 i=0;i<8;++i) {
            previous[i]=100;
            for (u32 k=0;k<cellParts;++k) {
                char id[16];
                u32 j=0;
                for (;prefixes[k][j];++j) id[j]=prefixes[k][j];
                id[j++]='0'+i; id[j]=0;
                bind(cells[i][k],base,id,k==number || k==ink || k==dim);
            }
        }
        bank=3;
    }
    void frame(const hocket::Grid& g,bool rest,u32 cursor,bool spray) {
        const u32 page=g.page;
        if (!page && !bank) return;
        const bool visible=page!=0;
        if (bank!=page) {
            for (u32 k=0;k<commonCount;++k) show(common[k],visible);
            if (visible) write(common[bankLabel],page==1?"slots 1-4":"slots 5-8");
        }
        if (visible && (bank!=page || timing!=rest)) write(common[mode],rest?"Rest":"Skip");
        if (visible && (bank!=page || shuffled!=g.shuffle || wasSpray!=spray)) {
            shuffled=g.shuffle;
            write(common[orderLabel],shuffled?"Shuffle":(spray?"Scatter":"Forward"));
        }
        const bool armed=visible && g.capture.armed();
        show(common[cancelIcon],armed);
        hocket::Take take={};
        if (armed && !g.capture.read(take)) return;
        if (visible && (bank!=page || recording!=armed || wasSpray!=spray)) {
            write(common[captureLabel],armed?"Keep":"Capture");
            write(common[hint],armed?"Cancel":"shift-turn mute");
            write(common[title],armed?"capture / play notes":(spray?"spray / semitones":"arp / semitones"));
        }
        recording=armed;
        wasSpray=spray;
        const u32 mask=armed?take.mask():g.mask();
        for (u32 i=0;i<8;++i) {
            Item* parts=cells[i];
            const bool enabled=(mask&(1u<<i))!=0;
            show(parts[number],visible); show(parts[cell],visible);
            show(parts[knob],visible && page==1+i/4);
            show(parts[on],visible && enabled);
            show(parts[ink],visible && enabled);
            show(parts[dim],visible && !enabled);
            show(parts[play],visible && !armed && cursor==i+1);
            const i32 value=armed?take.pitch(i):g.pitch(i);
            if (visible && previous[i]!=value) {
                previous[i]=value;
                write(parts[ink],pitch_text(previous[i]));
                write(parts[dim],pitch_text(previous[i]));
            }
        }
        timing=rest;
        bank=page;
    }
};
