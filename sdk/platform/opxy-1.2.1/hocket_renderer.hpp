// Included inside the generated Hocket unit's anonymous namespace.
static const char* pitch_text(opxy::i32 n) {
    static const char* const names[]={
        "-48","-47","-46","-45","-44","-43","-42","-41","-40","-39","-38","-37",
        "-36","-35","-34","-33","-32","-31","-30","-29","-28","-27","-26","-25",
        "-24","-23","-22","-21","-20","-19","-18","-17","-16","-15","-14","-13",
        "-12","-11","-10","-9","-8","-7","-6","-5","-4","-3","-2","-1",
        "0","+1","+2","+3","+4","+5","+6","+7","+8","+9","+10","+11",
        "+12","+13","+14","+15","+16","+17","+18","+19","+20","+21","+22","+23",
        "+24","+25","+26","+27","+28","+29","+30","+31","+32","+33","+34","+35",
        "+36","+37","+38","+39","+40","+41","+42","+43","+44","+45","+46","+47",
        "+48"
    };
    return names[n+48];
}
#include "hocket_panel.hpp"
struct Renderer {
    using u32=opxy::u32;
    using i32=opxy::i32;
    using Node=hocket_panel::Node;
    using Base=opxy::screen::Base;
    using Leaf=opxy::screen::Leaf;
    struct Item { Leaf* node; i32 x,y; const char* previous; };
    struct Object {
        Base base;
        Item items[hocket_panel::nodeCount];
        bool editorOpen, chartReady, chartVisible;
        u32 chartMask;
        i32 chartPitches[8];
        // Only positions that depend on a fractional semitone scale use Q10.
        void plot(Node id,bool visible,i32 dy=0,i32 slope=0) {
            const Item& item=items[id];
            if (!item.node) return;
            const u32 at[]={1,6,7};
            const i32 value[]={slope,item.x+(visible?0:640*1024),item.y+dy};
            opxy::screen::set_words(item.node,at,value);
        }
        void chart(const hocket::Grid& grid,bool visible) {
            using namespace hocket_panel;
            constexpr i32 unit=hocket_axis::unit, home=136*unit;
            const u32 mask=grid.mask();
            bool changed=!chartReady || visible!=chartVisible || chartMask!=mask;
            for (u32 i=0;i<8;++i) {
                const i32 pitch=grid.pitch(i);
                if (chartPitches[i]!=pitch) changed=true;
                chartPitches[i]=pitch;
            }
            if (!changed) return;
            chartReady=true; chartVisible=visible; chartMask=mask;
            hocket_axis::Axis axis;
            axis.build(chartPitches,visible?mask:0);
            bool root=false;
            for (u32 i=0;i<8;++i) {
                const bool active=(mask&(1u<<i))!=0;
                const bool inRange=axis.contains(chartPitches[i]);
                const i32 dy=inRange?axis.mark(chartPitches[i])-home:0;
                show(laneIds[i],visible);
                plot(stepOnIds[i],inRange && active,dy);
                plot(stepOffIds[i],inRange && !active,dy);
                if (i<axis.count) {
                    const i32 mark=axis.mark(axis.pitches[i]), label=axis.labels[i];
                    plot(semiIds[i],true,label-home);
                    text(semiIds[i],pitch_text(axis.pitches[i]));
                    plot(axisTickIds[i],true,label-home,(mark-label)/8);
                    root|=axis.pitches[i]==0;
                } else {
                    plot(semiIds[i],false); plot(axisTickIds[i],false);
                }
            }
            plot(zeroLine,root,root?axis.mark(0)-home:0);
        }
        void show(Node id,bool visible,i32 dx=0,i32 dy=0) {
            Item& item=items[id];
            if (!item.node) return;
            const u32 at[]={6,7};
            const i32 values[]={item.x+(visible?dx:640)*1024,item.y+dy*1024};
            opxy::screen::set_words(item.node,at,values);
        }
        void text(Node id,const char* value) {
            Item& item=items[id];
            if (item.node && item.previous!=value) {
                opxy::screen::set_text(item.node,value);
                item.previous=value;
            }
        }
        // Stock measures the current string when drawing a middle-anchored leaf.
        // Anchor both colour variants to the box, including after a bank change.
        void centre_in_cell(Node id,Node box) {
            Item& label=items[id];
            if (!label.node || !items[box].node) return;
            opxy::screen::anchor_middle(label.node);
            label.x=items[box].x+24*1024; // 48-unit grid box
            const u32 at[]={6};
            const i32 value[]={label.x};
            opxy::screen::set_words(label.node,at,value);
        }
        void footer(u32 knob,bool editor,const char* label) {
            using namespace hocket_panel;
            const bool visible=label && *label;
            show(editor?gridPressIds[knob]:mainPressIds[knob],visible);
            show(editor?gridPressBracketIds[knob]:mainPressBracketIds[knob],visible);
            const Node id=editor?gridFootIds[knob]:mainFootIds[knob];
            show(id,visible);
            if (visible) text(id,label);
        }
        void editor(bool open) {
            if (open==editorOpen) return;
            for (u32 i=hocket_panel::editorBack;i<hocket_panel::nodeCount;++i)
                show(static_cast<Node>(i),open);
            editorOpen=open;
        }
    };
    static void init(Object* o) {
        using namespace opxy::screen;
        using namespace hocket_panel;
        clear(o);
        if (!o->base.svg) return;
        for (u32 i=0;i<nodeCount;++i) {
            const Binding& binding=bindings[i];
            void* raw=find(&o->base,binding.name);
            Item& item=o->items[i];
            if (binding.text) item.node=text_node(raw);
            else if (PathNode* p=path_node(raw)) item.node=&p->leaf;
            if (item.node) { item.x=item.node->matrix[6]; item.y=item.node->matrix[7]; }
        }
        for (u32 i=0;i<8;++i) {
            o->centre_in_cell(inkIds[i],cellOnIds[i]);
            o->centre_in_cell(dimIds[i],cellOnIds[i]);
        }
        for (u32 i=0;i<8;++i)
            if (Leaf* label=o->items[semiIds[i]].node) opxy::screen::set_text_anchor(label,2);
        o->chartReady=false;
        o->editorOpen=true;
        o->editor(false);
    }
    static void edit(Object& o,const hocket::Grid& grid,bool shift,bool spray,u32 cursor) {
        using namespace hocket_panel;
        const bool armed=grid.capture.armed();
        hocket::Take take={};
        if (armed && !grid.capture.read(take)) return;
        static const char* const counts[]={"0 / 8","1 / 8","2 / 8","3 / 8","4 / 8","5 / 8","6 / 8","7 / 8","8 / 8"};
        o.text(editorTitle,armed?"capture":(spray?"spray editor":"arp editor"));
        o.text(editorHeading,armed?"Play notes":(grid.editEnabled?"Steps on/off":"Semitones"));
        o.text(editorHint,armed?counts[take.count]:(shift?"5-8":"Hold Shift for 5-8"));
        o.show(editorShift,shift && !armed); o.show(editorShiftText,shift && !armed);
        const u32 mask=armed?take.mask():grid.mask();
        for (u32 i=0;i<8;++i) {
            const bool on=(mask&(1u<<i))!=0;
            const bool selected=!armed && (i>=4)==shift;
            o.show(tabSelIds[i],selected); o.show(countSelIds[i],selected);
            o.show(countIds[i],!selected); o.show(bankKnobIds[i],selected);
            o.show(cellOnIds[i],on); o.show(inkIds[i],on); o.show(dimIds[i],!on && !armed);
            const char* value=pitch_text(armed?take.pitch(i):grid.pitch(i));
            o.text(on?inkIds[i]:dimIds[i],value);
        }
        const u32 slot=cursor?cursor-1:0;
        o.show(editorCursor,!armed && cursor && cursor<=8,slot*52+(slot>=4?4:0));
        o.footer(0,true,armed?"":(grid.shuffle?"Shuffle":(spray?"Scatter":"Forward")));
        o.footer(1,true,armed?"":"Playhead");
        o.footer(2,true,armed?"Keep":"Capture");
        o.footer(3,true,armed?"Cancel":(grid.editEnabled?"Edit on/off":"Edit pitch"));
    }
    static void frame(Object* o,i32) {
        using namespace opxy::screen;
        using namespace hocket;
        using namespace hocket_panel;
        const u32 track=selected_track();
        if (track>=8 || !o->base.svg) return;
        void* object=opxy::platform::player_object(track,hocket_player_vtable);
        if (!object) return;
        const auto c=authored_controls(object);
        const Grid& grid=settings(track).grid;
        const State& s=state(object);
        const Playhead mode=playhead(c);
        const bool note=mode==Playhead::note, spray=mode==Playhead::spray, shift=c.shift;
        o->editor(grid.page!=0);
        if (grid.page) { edit(*o,grid,shift,spray,s.cursor); opxy::screen::draw(&o->base); return; }
        o->text(pageName,shift?"handoffs":"playhead");
        o->show(shiftBadge,shift); o->show(shiftBadgeText,shift);
        static const char* const forks[]={"Off","16","24","32","40","48","56","64","72","80","88","96","104","112","120"};
        static const char* const swings[]={"-95%","-90%","-85%","-80%","-75%","-70%","-65%","-60%","-55%","-50%","-45%","-40%","-34%","-30%","-25%","-20%","-15%","-10%","-5%","0%","+5%","+10%","+15%","+20%","+25%","+30%","+34%","+40%","+45%","+50%","+55%","+60%","+65%","+70%","+75%","+80%","+85%","+90%","+95%"};
        static const char* const nudges[]={"0%","5%","10%","15%","20%","25%","30%","35%","40%","45%","50%","55%","60%","65%","70%","75%","80%","85%","90%","95%","100%"};
        o->text(mainLabelIds[1],note?"Vel fork":(spray?"Nudge":"Swing"));
        const char* values[]={note?"Note":(spray?"Spray":"Arp"),note?forks[grid.fork]:(spray?nudges[grid.nudge]:swings[grid.swing+swingMax]),
                              rates[timing_index<rateChoices>(c.value[2])],note?"Held":gates[timing_index<gateChoices>(c.value[3])]};
        for (u32 i=0;i<4;++i) {
            const bool visible=i!=2 || !note;
            o->show(mainLabelIds[i],visible); o->show(mainValueIds[i],visible);
            o->show(mainKnobIds[i],visible && !shift && !(i==3 && note));
            if (visible) o->text(mainValueIds[i],values[i]);
        }
        for (u32 i=0;i<3;++i) o->show(modeIconIds[i],i==static_cast<u32>(mode));
        o->text(originTrack,tracks[track+1]); o->show(noteWire,note);
        o->chart(grid,!note);
        const u32 slot=s.cursor?s.cursor-1:0;
        o->show(cursor,!note && s.cursor && s.cursor<=8,slot*15+(slot>=4?4:0));
        for (u32 i=0;i<2;++i) {
            const u32 target=choice(c.shift_value[2*i],9);
            o->show(branchOnIds[i],target); o->show(branchOffIds[i],!target);
            o->show(destEditIds[i],shift && target);
            o->show(knockoutIds[i],shift);
            o->show(routeKnobIds[2*i],shift); o->show(routeKnobIds[2*i+1],shift);
            o->text(destIds[i],tracks[target]); o->text(delayIds[i],target?delays[choice(c.shift_value[2*i+1],delayChoices)]:"");
        }
        static const char* const tails[]={"Decay  1 s","Decay  2 s","Decay  3 s","Decay  5 s","Decay  250 ms","Decay  500 ms"};
        o->footer(0,false,!note && !shift?((c.clicks[0]&1)?"Steps":"Root"):"");
        o->footer(1,false,shift?"":"Semitones");
        o->footer(2,false,note || shift?"":(spray?tails[grid.tail]:((c.clicks[2]&1)?"Repeat":"Once")));
        o->footer(3,false,note || shift?"":((c.clicks[3]&1)?"Rest":"Skip"));
        static const char* const received[]={"received from T1","received from T2","received from T3","received from T4","received from T5","received from T6","received from T7","received from T8"};
        static const char* const sent[]={"sent to T1","sent to T2","sent to T3","sent to T4","sent to T5","sent to T6","sent to T7","sent to T8"};
        static const char* const missing[]={"no Hocket at T1","no Hocket at T2","no Hocket at T3","no Hocket at T4","no Hocket at T5","no Hocket at T6","no Hocket at T7","no Hocket at T8"};
        const char* status="";
        if (s.route==Route::received) status=received[s.routeTrack];
        if (s.route==Route::delivered) status=sent[s.routeTrack];
        if (s.route==Route::missing) status=missing[s.routeTrack];
        if (s.route==Route::full) status="Hocket queue full";
        if (s.route==Route::pending) status="handoff pending";
        o->text(statusLine,status); o->show(statusLine,shift);
        opxy::screen::draw(&o->base);
    }
};
