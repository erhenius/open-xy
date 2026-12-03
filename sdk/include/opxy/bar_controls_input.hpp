#pragma once

namespace bar_controls {

// Physical order is 1 through 9, then 0. Stock uses the same order for scale.
inline unsigned accidental_index(unsigned key) {
    constexpr unsigned char numbered[] = {27, 29, 31, 34, 36, 39, 41, 43, 46, 48};
    for (unsigned i = 0; i < sizeof(numbered); ++i)
        if (numbered[i] == key) return i;
    return 10;
}

// Stock owns shorter patterns, including its original duplicate choices.
// For upper pages repeat the corresponding bar of the first four-bar phrase.
template <class Stock>
unsigned grow(Stock& stock, bool duplicate) {
    const unsigned track = stock.track();
    if (track >= 16 || !stock.ready()) return 1;
    const unsigned count = stock.bar_count(track);
    if (count >= 1 && count < 4) return stock.original(duplicate);
    if (count < 4 || count >= 8) return 1;
    if (duplicate && !stock.copy_bar(track, count - 4, count)) return 1;
    stock.set_count(track, count + 1);
    stock.notify_track(track);
    return 1;
}

template <class Stock>
unsigned press(Stock& stock, bool shifted_dispatch) {
    const unsigned key = stock.key();
    if (key == 54) return grow(stock, shifted_dispatch); // BAR controller + key
    const unsigned index = accidental_index(key);
    if (index == 10 || !stock.bar_held()) return stock.original(shifted_dispatch);

    const bool scale = shifted_dispatch || stock.shift_held();
    // BAR alone reserves only the first eight keys for page navigation.
    if (index >= 8 && !scale) return stock.original(false);

    // Disarm only the automatic page advance on a short BAR release.
    stock.cancel_bar_tap();
    const unsigned track = stock.track();
    if (track >= 16) return 1;
    if (scale) return stock.original(false);

    const unsigned count = stock.bar_count(track);
    if (count <= 8 && index < count) stock.select_page(track, index);
    return 1;
}
}
