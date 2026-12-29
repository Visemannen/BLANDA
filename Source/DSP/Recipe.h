#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cstdint>

namespace blanda
{
using Seed = juce::int64;
constexpr Seed bankSize = 10'000'000, highBank = 10 * bankSize, lastSeed = 10 * highBank - 1;
inline bool valid(Seed s)
{
    return s >= 0 && s <= lastSeed;
}
inline Seed parseSeed(const juce::String &s)
{
    if (s.isEmpty() || s.length() > 9 || !s.containsOnly("0123456789"))
        return -1;
    return s.getLargeIntValue();
}

// Recipe 11 also used this function recursively with 31-bit engine seeds.
inline Seed legacyStream(Seed seed, int lane) noexcept
{
    juce::Random r(seed + 10000019LL * lane);
    r.nextInt64();
    return r.nextInt() & 0x7fffffff;
}
// SplitMix64 finalizer. Unsigned arithmetic makes wraparound explicit.
// Mark new internal streams above the legacy 31-bit range.
inline Seed derive(Seed seed, int lane) noexcept
{
    uint64_t z = uint64_t(seed) + 0x9e3779b97f4a7c15ULL * (uint64_t(lane) + 1);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return Seed(((z ^ (z >> 31)) & 0x3fffffffffffffffULL) | (1ULL << 62));
}
inline Seed stream(Seed seed, int lane) noexcept
{
    return seed < bankSize ? legacyStream(seed, lane) : derive(seed, lane);
}
inline Seed engineStream(Seed seed, int lane) noexcept
{
    return seed <= 0x7fffffff ? legacyStream(seed, lane) : derive(seed, lane);
}
enum Kind
{
    Sub,
    Wave,
    FM,
    Noise,
    Attack
};
struct Family
{
    const char *name;
    int limit, voices, hint;
    std::array<Kind, 3> engine;
    std::array<float, 3> gain;
    float attack, release;
};
inline constexpr Family bank[]{
    {"Bass", 20, 1, 0, {Sub, Attack, Wave}, {1.43f, .36f, .20f}, .006f, .16f},
    {"Lead Classic", 34, 4, 1, {Sub, Attack, Wave}, {2.06f, .36f, .36f}, .016f, .54f},
    {"Lead FM", 45, 4, 1, {FM, Sub, Wave}, {.90f, .44f, .24f}, .012f, .28f},
    {"Lead Wave", 55, 4, 1, {Wave, FM, Sub}, {1.64f, .16f, .29f}, .014f, .28f},
    {"Stab", 64, 4, 4, {Sub, FM, Wave}, {1.70f, .20f, .22f}, .005f, .10f},
    {"Pluck", 73, 6, 5, {Wave, FM, Sub}, {1.48f, .20f, .22f}, .004f, .30f},
    {"Pad", 82, 8, 2, {Wave, Sub, Noise}, {1.55f, .70f, .24f}, .68f, 3.05f},
    {"Keys", 87, 8, 6, {Sub, FM, Wave}, {1.24f, .24f, .20f}, .008f, .55f},
    {"Strings", 92, 8, 7, {Wave, Sub, Noise}, {1.16f, .48f, .18f}, .18f, 1.3f},
    {"Texture", 97, 4, 3, {Noise, Wave, Sub}, {1.40f, .69f, .31f}, .56f, 1.8f},
    {"Wild", 100, 4, 1, {FM, Noise, Wave}, {.95f, .50f, .32f}, .024f, .56f}};
inline const Family &family(Seed seed) noexcept
{
    const int roll = juce::Random(seed < bankSize ? seed : derive(seed, 0)).nextInt(100);
    for (auto &f : bank)
        if (roll < f.limit)
            return f;
    return bank[0];
}

inline int familyIndex(Seed seed)
{
    return int(&family(seed) - bank);
}

// First layer carries the playable core even with both companions muted.
// The two alternatives trade attack, body or motion for each family.
struct Voicing
{
    std::array<Kind, 3> engines;
    std::array<float, 3> gains;
};
inline int articulation(Seed seed)
{
    return seed < highBank ? -1 : int(derive(seed, 93) % 3);
}
inline Family arrangement(Seed seed)
{
    auto f = family(seed);
    if (seed < bankSize)
        return f;
    static constexpr Voicing alternatives[][2]{
        {{{Sub, FM, Wave}, {1.38f, .34f, .26f}}, {{Sub, Wave, Attack}, {1.36f, .59f, .24f}}},
        {{{Sub, Wave, Noise}, {1.83f, .65f, .34f}}, {{Sub, FM, Wave}, {1.87f, .30f, .40f}}},
        {{{FM, Wave, Sub}, {.83f, .68f, .36f}}, {{FM, Attack, Wave}, {.92f, .42f, .45f}}},
        {{{Wave, Sub, FM}, {1.48f, .80f, .17f}}, {{Wave, Noise, Sub}, {1.62f, .72f, .42f}}},
        {{{Wave, Sub, FM}, {1.26f, .89f, .24f}}, {{Sub, Attack, Wave}, {1.74f, .45f, .40f}}},
        {{{Sub, Attack, Wave}, {1.46f, .49f, .31f}}, {{Wave, Attack, FM}, {1.42f, .43f, .15f}}},
        {{{Sub, Wave, Noise}, {1.63f, 1.04f, .36f}}, {{Wave, Noise, Sub}, {1.59f, 1.12f, .58f}}},
        {{{Wave, FM, Sub}, {1.24f, .27f, .41f}}, {{Sub, Attack, FM}, {1.38f, .50f, .20f}}},
        {{{Sub, Wave, Noise}, {1.40f, .81f, .25f}}, {{Wave, Noise, Sub}, {1.28f, .86f, .45f}}},
        {{{Noise, Sub, Wave}, {1.48f, .86f, .43f}}, {{Noise, FM, Sub}, {1.49f, .26f, .42f}}},
        {{{Wave, FM, Noise}, {1.45f, .49f, .56f}}, {{FM, Sub, Attack}, {.87f, .78f, .29f}}}};
    int variant = juce::Random(derive(seed, 4)).nextInt(3);
    if (variant)
    {
        auto &v = alternatives[familyIndex(seed)][variant - 1];
        f.engine = v.engines;
        f.gain = v.gains;
    }
    // Leave steady bass and lead cores alone. Compensate for short gates
    // and the smaller sustained body of the plucked and struck voices.
    switch (familyIndex(seed))
    {
    case 3:
        f.gain[0] *= 1.15f;
        break;
    case 4:
        f.gain[0] *= variant == 1 ? 1.12f : 1.28f;
        break;
    case 5:
        f.gain[0] *= variant == 1 ? 1.05f : variant == 2 ? 1.40f : 1.22f;
        break;
    case 7:
        f.gain[0] *= 1.16f;
        break;
    case 9:
        f.gain[0] *= 1.15f;
        break;
    }
    const int style = articulation(seed);
    if (style >= 0)
    {
        switch (familyIndex(seed))
        {
            case 0: f.engine = {Sub, style == 0 ? Attack : Wave, FM}; f.gain={1.39f,.39f,.18f}; break;
            case 1: f.engine = {Sub, style == 1 ? Wave : Attack, Noise}; f.gain={1.96f,.53f,.22f}; break;
            case 2: f.engine = {FM, style == 2 ? Wave : Sub, Attack}; f.gain={1.02f,.53f,.22f}; break;
            case 3: f.engine = {Wave, Sub, style == 1 ? Noise : FM}; f.gain={1.69f,.76f,.20f}; break;
            case 4: f.engine = {Sub, style == 2 ? Wave : Attack, FM}; f.gain={2.07f,.53f,.23f}; break;
            case 5: f.engine = {style == 1 ? Sub : Wave, Attack, FM};
                    f.gain={style==0 ? 2.10f : style==1 ? 1.65f : 1.43f,.52f,.18f}; break;
            case 6: case 8:
                f.engine={style==0 ? Sub : Wave, style==0 ? Wave : style==1 ? Sub : Noise, style==2 ? Sub : Noise};
                f.gain={f.hint==2 ? 1.45f : 1.24f,.83f,.32f}; break;
            case 7: f.engine = {FM, style==2 ? Sub : Attack, Wave};
                    f.gain={1.02f,style==2 ? .64f : .45f,.34f}; break;
            case 9: f.engine={Noise,style==1 ? Sub : Wave,Attack}; f.gain={1.38f,.94f,.26f}; break;
            case 10: f.engine={style==0 ? Sub : Wave,Noise,FM}; f.gain={1.46f,.89f,.25f}; break;
        }
    }
    return f;
}
// A voice owns one instance of each of the five engines. Number the three
// original engines first and the two spares last. A local roll can then
// borrow a spare without moving either neighbour, even on a held chord.
// Each three-bit field is zero for the original recipe, or a one-based
// slot in this permutation. Base-seed automation preserves uniqueness.
struct LayerRoutes
{
    int bits = 0;
    int field(int layer) const { return (bits >> (3 * layer)) & 7; }
    int slot(int layer) const { return field(layer) ? field(layer) - 1 : layer; }
    bool valid() const
    {
        if (bits < 0 || bits > 511) return false;
        int used = 0;
        for (int i = 0; i < 3; ++i)
        {
            if (field(i) > 5 || (used & (1 << slot(i)))) return false;
            used |= 1 << slot(i);
        }
        return true;
    }
    LayerRoutes next(int layer, Seed variation) const
    {
        int choice = int(derive(variation, 104 + layer) & 1);
        for (int i = 0; i < 5; ++i)
        {
            if (i == slot(0) || i == slot(1) || i == slot(2)) continue;
            if (choice-- == 0)
                return {(bits & ~(7 << (layer * 3))) | ((i + 1) << (layer * 3))};
        }
        return *this;
    }
    Family apply(Family family) const
    {
        if (!bits) return family;
        std::array<Kind, 5> pool{family.engine[0], family.engine[1], family.engine[2]};
        int n = 3;
        for (auto k : {Sub, Wave, FM, Noise, Attack})
            if (k != pool[0] && k != pool[1] && k != pool[2]) pool[n++] = k;
        // Match engine output before applying the user's volume and pan.
        constexpr float gain[]{1.55f, 1.65f, .98f, 1.45f, .74f};
        constexpr float role[]{1.f, .56f, .54f};
        for (int i = 0; i < 3; ++i)
            if (field(i))
            {
                family.engine[i] = pool[slot(i)];
                family.gain[i] = gain[family.engine[i]] * role[i];
            }
        return family;
    }
};

inline int octave(Seed seed, int layer)
{
    if (seed < bankSize || layer != 1)
        return 0;
    int roll = juce::Random(derive(seed, 5)).nextInt(10);
    return roll < 3 ? 12 : roll == 9 && family(seed).hint == 1 ? -12 : 0;
}

struct Effects
{
    bool operator==(const Effects &) const = default;
    float drive, room, damp, rev, time, feedback, delay, rate, depth, chorus, phaser;
};
inline Effects effects(Seed seed, Seed fxSeed, bool surprise)
{
    auto &f = family(seed);
    juce::Random r(stream(fxSeed, 6));
    auto pick = [&](float a, float b) { return a + (b - a) * r.nextFloat(); };
    // Distinct balances instead of the same stack on every patch. FX rerolls
    // use the same palette, with more room to push an effect to the front.
    const bool bass = f.hint == 0;
    const bool pad = f.hint == 2 || f.hint == 7 || f.hint == 3;
    const int style = r.nextInt(6);
    const bool dub = style == 0, haze = style == 1, swirl = style == 2;
    const bool close = style == 3, wash = style == 4, wide = style == 5;
    const float room = close ? pick(.33f, .54f) : pick(.48f, .78f);
    const float space = close ? pick(.21f, .31f) : wash || haze ? pick(.46f, .59f) : pick(.29f, .42f);
    const float echo = dub || wide ? pick(.51f, .68f) : close ? pick(.22f, .39f) : pick(.29f, .47f);
    const float mix = wide || haze ? pick(.48f, .65f) : close || dub ? pick(.19f, .34f) : pick(.33f, .49f);
    const float push = surprise ? 1.18f : 1.f;
    return {pick(.21f, .45f) + (bass || close ? .11f
                                : pad         ? -.09f
                                              : 0.f),
            std::min(.96f, room + (pad    ? .17f
                                   : bass ? -.07f
                                          : 0.f)),
            pick(.28f, .61f),
            std::min(.75f, space * push *
                               (pad    ? 1.17f
                                : bass ? .80f
                                       : 1.f)),
            close ? pick(.11f, .22f)
            : pad ? pick(.29f, .51f)
                  : pick(.16f, .32f),
            dub     ? pick(.59f, .71f)
            : close ? pick(.37f, .49f)
                    : pick(.41f, .59f),
            echo * push * (bass ? .88f : 1.f),
            pad ? pick(.035f, .124f) : pick(.065f, .241f),
            pick(.35f, .71f),
            mix * push,
            swirl          ? pick(.35f, .56f)
            : close || dub ? 0.f
                           : pick(.06f, .19f)};
}
enum TextureStyle
{
    Air,
    Bow,
    Glass,
    Pulse,
    Reed,
    StyleCount
};
inline TextureStyle textureStyle(Seed seed)
{
    return TextureStyle(juce::Random(seed).nextInt(StyleCount));
}
inline Seed layerSeedFor(Seed patch, Seed variation, int layer)
{
    return variation < 0 ? stream(patch, layer + 1) : stream(variation, 10 + layer);
}
struct Articulation
{
    float attack, release;
};
inline Articulation timing(const Family &f, Seed seed, int layer, Seed soundSeed)
{
    juce::Random r(stream(seed, 20 + layer));
    float a = f.attack * (.46f + 1.23f * r.nextFloat());
    float b = f.release * (.56f + .95f * r.nextFloat());
    if (f.engine[layer] == Attack)
    {
        a = .0035f + .004f * r.nextFloat();
        b *= .48f;
    }
    if (f.hint == 3 && layer == 0)
    {
        switch (textureStyle(soundSeed))
        {
        case Glass:
            a = .008f + .022f * r.nextFloat();
            b *= 1.32f;
            break;
        case Pulse:
            a *= .24f;
            break;
        case Reed:
            a *= .56f;
            break;
        default:
            break;
        }
    }
    if (f.hint == 2 && layer == 1)
        a *= .68f;
    if (f.hint == 2 && layer == 2)
        a *= 1.44f;
    if (seed >= bankSize && f.engine[layer] != Attack)
    {
        // A fast front edge against a swelling body, or a delayed halo.
        const bool spacious = f.hint == 2 || f.hint == 3 || f.hint == 7;
        int contour = juce::Random(derive(seed, 25)).nextInt(4);
        if (layer == 1 && contour == 0)
            a = .004f + .018f * r.nextFloat();
        if (layer == 1 && contour == 1)
            a += (spacious ? .55f : f.hint == 1 ? .085f : .012f);
        if (!layer && spacious && contour == 2)
            a *= .32f;
        if (contour == 3)
            b *= layer ? 1.32f : .73f;
    }
    const int style = articulation(seed);
    if (style >= 0 && f.engine[layer] != Attack)
    {
        if (f.hint == 2 || f.hint == 7)
        {
            a = (layer==0 ? .065f + style*.085f : .34f + .46f*layer) * (.72f + r.nextFloat()*.64f);
            b = (f.hint==2 ? 1.8f : 1.15f) * (.76f + .70f*r.nextFloat());
        }
        if (f.hint == 5 || f.hint == 4)
        {
            a = .0035f + style*.002f;
            b = (f.hint==5 ? .115f : .063f) * (1 + style*1.35f);
        }
        if (f.hint == 6) { a = .005f + .008f*r.nextFloat(); b = .36f + .24f*r.nextFloat(); }
    }
    return {std::max(.003f, a), juce::jlimit(.015f, 5.f, b)};
}
struct Colour
{
    bool operator==(const Colour &) const = default;
    float bright = 0, texture = 0, move = 0, unison = 0, chaos = 0;
};
} // namespace blanda
