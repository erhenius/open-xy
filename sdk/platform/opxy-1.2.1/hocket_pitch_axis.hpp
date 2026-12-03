// Coordinates in Q10 screen units. Mark positions are linear in semitones;
// only the text moves when neighbouring labels need more space.
#pragma once
#include <opxy/types.hpp>
namespace hocket_axis {
using namespace opxy;
constexpr i32 unit=1024;
struct Axis {
    i32 pitches[8], labels[8];
    u32 count;
    i32 mark(i32 pitch) const {
        if (count<2) return 136*unit;
        const i32 range=pitches[0]-pitches[count-1];
        return 99*unit+(pitches[0]-pitch)*74*unit/range;
    }
    bool contains(i32 pitch) const {
        return count && pitch<=pitches[0] && pitch>=pitches[count-1];
    }
    void build(const i32* steps,u32 enabled) {
        count=0;
        for (u32 slot=0;slot<8;++slot) {
            if (!(enabled&(1u<<slot))) continue;
            const i32 p=steps[slot];
            u32 i=0;
            while (i<count && pitches[i]>p) ++i;
            if (i<count && pitches[i]==p) continue;
            for (u32 j=count;j>i;--j) pitches[j]=pitches[j-1];
            pitches[i]=p; ++count;
        }
        // Pool adjacent overlapping groups and split them with an eight-unit gap.
        i32 sums[8], sizes[8]; u32 groups=0;
        constexpr i32 gap=8*unit;
        for (u32 i=0;i<count;++i) {
            sums[groups]=mark(pitches[i])-static_cast<i32>(i)*gap;
            sizes[groups++]=1;
            while (groups>1 && sums[groups-2]*sizes[groups-1]>sums[groups-1]*sizes[groups-2]) {
                sums[groups-2]+=sums[groups-1];
                sizes[groups-2]+=sizes[groups-1];
                --groups;
            }
        }
        const i32 low=95*unit, high=177*unit-(static_cast<i32>(count)-1)*gap;
        u32 index=0;
        for (u32 i=0;i<groups;++i) {
            const i32 mean=sums[i]/sizes[i];
            const i32 origin=mean<low?low:(mean>high?high:mean);
            for (i32 j=0;j<sizes[i];++j,++index) labels[index]=origin+static_cast<i32>(index)*gap;
        }
    }
};
}
