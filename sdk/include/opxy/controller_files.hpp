#pragma once
#include <opxy/types.hpp>
namespace opxy { namespace control { namespace files {
const u32 error = ~0u;
// Files live under the controller's registered filename prefix. Pass a suffix
// such as "bank-01.dat". Each operation transfers at most 8192 bytes and
// requires the live unmuted controller callback. Reads reject oversized files.
u32 read(const char* suffix, u8* data, u32 capacity, bool create_if_missing);
bool empty(const char* suffix);
bool write(const char* suffix, const u8* data, u32 size, bool append_if_empty);
}}}
