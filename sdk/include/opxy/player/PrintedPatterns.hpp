/// @file Project-local protection for committed print destinations.
#pragma once
#include <opxy/core/Types.hpp>

namespace opxy::routing {
/// One bit per physical pattern slot. Only these bits belong in saved project state.
struct PrintedPatterns {
    static constexpr u32 tracks = hardware::kInstrumentTracks; ///< Instrument lanes.
    static constexpr u32 slots = 16; ///< Physical slots in each lane.
    u16 bits[tracks]; ///< Zero-based physical pattern masks.

    /// @return True when no slot has been printed.
    constexpr bool empty() const
    {
        for (auto mask : bits) if (mask) return false;
        return true;
    }

    /// Set on commit, clear on successful undo or before external slot reuse.
    void set(u32 track, u32 slot, bool value)
    {
        if (track >= tracks || slot >= slots) return;
        const u32 flag = 1u << slot;
        bits[track] = static_cast<u16>(value ? bits[track] | flag : bits[track] & ~flag);
    }

    /// @return Active destinations for the selected physical rows in a scene.
    template<class Row> constexpr u8 mask(const Row* rows) const
    {
        u8 result = 0;
        for (u32 t = 0; t < tracks; ++t) {
            const u32 slot = rows[t];
            if (slot < slots && (bits[t] & (1u << slot))) result |= 1u << t;
        }
        return result;
    }
};
static_assert(sizeof(PrintedPatterns) == 16);

/// Serial project owner. Never persist the pointer, selection or writer epoch.
/// @pre Detach before replacing controller storage. Select only after project validation.
class PrintBinding {
    PrintedPatterns* state_{};
    u32 epoch_{};
    u16 selected_[PrintedPatterns::tracks]{};
    bool controllerRows_{};

public:
    /// Invalidate outstanding edit and undo tickets, even if the same address is reused.
    void detach()
    {
        controllerRows_ = false;
        state_ = nullptr;
        ++epoch_;
    }

    /// Use the validated project and refresh the currently selected physical slots.
    template<class Row> void select(PrintedPatterns& state, const Row* rows)
    {
        if (state_ != &state) {
            detach();
            state_ = &state;
        }
        controllerRows_ = false;
        for (u32 t = 0; t < PrintedPatterns::tracks; ++t) {
            const u32 slot = u32(rows[t]);
            selected_[t] = slot < PrintedPatterns::slots ? u16(1u << slot) : 0;
        }
    }

    /// The controller invalidates its row selection on scene changes. An
    /// intervening writer or undo also invalidates it, even at the same tick.
    template<class Row> void follow(PrintedPatterns& state, const Row* rows, bool changed)
    {
        if (!changed && controllerRows_ && state_ == &state) return;
        select(state, rows);
        controllerRows_ = true;
    }

    /// @return Storage of the matched project, or null between projects.
    PrintedPatterns* current() const { return state_; }
    /// @return Token for the writer's transient pin and undo receipts.
    u32 epoch() const { return epoch_; }
    /// @return The printed destinations at the next routing boundary.
    u8 active() const
    {
        // Only the selected slot masks are stable. Read the actual marks
        // every time so that same-tick print, undo and invalidation still win.
        if (!state_) return 0;
        u8 result = 0;
        for (u32 t = 0; t < PrintedPatterns::tracks; ++t)
            if (state_->bits[t] & selected_[t]) result |= 1u << t;
        return result;
    }
};
} // namespace opxy::routing
