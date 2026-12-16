#pragma once

#include <cstdint>
#include <cstring>

namespace tessera
{

/** Finite check that survives -ffast-math / /fp:fast (which let compilers assume std::isfinite is always true). */
inline bool isFiniteSafe (float x) noexcept
{
    std::uint32_t bits;
    std::memcpy (&bits, &x, sizeof (bits));
    return (bits & 0x7f800000u) != 0x7f800000u;
}

inline bool isFiniteSafe (double x) noexcept
{
    std::uint64_t bits;
    std::memcpy (&bits, &x, sizeof (bits));
    return (bits & 0x7ff0000000000000ull) != 0x7ff0000000000000ull;
}

} // namespace tessera
