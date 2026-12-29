#pragma once
#include "Recipe.h"
#include <span>

namespace blanda
{
// Screened on two pitches plus a held-out strike on the standard recipe.
// Only used if the worker has no group ready. No control values enter the draw.
struct StrikeProfile
{
    Seed id;
    std::uint8_t values[15];
};
inline std::span<const StrikeProfile> strikePool(int family)
{
    static constexpr StrikeProfile profiles[]{
#include "StrikeProfiles.inc"
    };
    static_assert(std::size(profiles)==11*140);
    if(family<0 || family>=11)return {};
    return {profiles+family*140,140};
}
}
