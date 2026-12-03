#pragma once

namespace bar_controls {
struct View {
    unsigned count;
    unsigned number; // One-based bar shown on this surface. Zero means there is nothing to draw.
};

inline View view(unsigned count, unsigned page) {
    return count >= 1 && count <= 8 && page < count ? View{count, page + 1} : View{};
}

enum class Surface { strip, badge };

template<class Transport>
View surface_view(Transport& t, unsigned track, unsigned count, Surface surface) {
    if (track >= 16 || count < 1 || count > 8) return {};
    if (surface == Surface::badge && t.running()) {
        const int ticks = t.pattern_ticks(track);
        if (ticks < 0) return {};
        constexpr unsigned ticks_per_bar = 16u * 480u;
        return view(count, static_cast<unsigned>(ticks) / ticks_per_bar);
    }
    return view(count, t.edit_page(track));
}

inline bool communication(unsigned page) {
    return page == 42 || page == 67;
}

inline bool visible(unsigned primary, unsigned secondary, bool loaded, bool loading) {
    return loaded && !loading && !communication(primary) && !communication(secondary);
}

template<class Painter>
void fill(Painter& p, int left, int top, int right, int bottom, unsigned color) {
    for (int y = top; y <= bottom; ++y) p.span(left, right, y, color);
}

// Each set bit is a 2 x 2 pixel block. Submit adjacent blocks as one span.
template<class Painter>
void glyph(Painter& p, int center_x, int center_y, unsigned digit, unsigned ink) {
    static const unsigned char rows[8][5] = {
        {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
        {7,4,7,1,7}, {7,4,7,5,7}, {7,1,2,2,2}, {7,5,7,5,7}
    };
    if (digit < 1 || digit > 8) return;
    const int left = center_x - 3;
    for (int y = 0; y < 5; ++y) {
        const unsigned bits = rows[digit - 1][y];
        for (int x = 0; x < 3;) {
            if (!(bits & (4u >> x))) { ++x; continue; }
            const int first = x++;
            while (x < 3 && (bits & (4u >> x))) ++x;
            const int top = center_y - 5 + 2 * y;
            fill(p, left + 2 * first, top, left + 2 * x - 1, top + 1, ink);
        }
    }
}

template<class Painter>
void badge(Painter& p, View v) {
    if (!v.number) return;
    fill(p, 463, 158, 473, 172, 0xff171717u);
    glyph(p, 468, 165, v.number, 0xffffffffu);
}

template<class Painter>
void strip(Painter& p, View v) {
    if (!v.number) return;
    // bar.svg on 1.2.1: bar1..4 occupy x82.4..237.6, y43..78.2.
    // The neighboring stock scale and grid dividers start at x240 and y80.5.
    fill(p, 82, 42, 238, 79, 0xff171717u);
    for (unsigned i = 0; i < 8; ++i) {
        const int cx = 92 + 19 * int(i);
        const bool selected = i + 1 == v.number;
        if (selected) fill(p, cx - 7, 52, cx + 7, 68, 0xffeeeeeeu);
        const unsigned ink = selected ? 0xff101010u : (i < v.count ? 0xffeeeeeeu : 0xff606060u);
        glyph(p, cx, 60, i + 1, ink);
    }
}
}
