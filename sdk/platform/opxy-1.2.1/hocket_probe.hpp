#pragma once
#include <opxy/types.hpp>
extern "C" {
void sdk_hprobe_poll(opxy::u32,opxy::u32) __asm__("sdk_hprobe_poll");
void sdk_hprobe_step(void*) __asm__("sdk_hprobe_step");
void sdk_hprobe_release(opxy::u32,opxy::u32,opxy::u32,opxy::u32,opxy::u32) __asm__("sdk_hprobe_release");
void sdk_hprobe_stamp(void*,opxy::u32,opxy::u32,opxy::u32,opxy::u32,opxy::u32,opxy::u32) __asm__("sdk_hprobe_stamp");
opxy::u32 sdk_hprobe_last(opxy::u32) __asm__("sdk_hprobe_last");
opxy::u32 sdk_hprobe_status(opxy::u32) __asm__("sdk_hprobe_status");
}
