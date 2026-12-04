// Include from a player's player.cpp to enable the same-player routing adapter.
#pragma once
#include "player.hpp"
#define OPXY_PLAYER_ROUTES 1
namespace opxy { namespace player {
// Save a destination when scheduling an attack. A rebuilt or reset slot
// declines an attack addressed to the old instance.
struct Destination { u32 track, generation; };
struct Gate { u32 serial; u8 source, slot; };
}}
