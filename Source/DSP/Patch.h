#pragma once
#include "Director.h"

namespace blanda
{
struct Options
{
    bool second = true, third = false, macros = true, wobble = true, chaos = true, width = true;
    bool operator==(const Options &) const = default;
};
// Bit numbers follow the editor's knob order. Keep the existing Wobble,
// Chaos, Width and Drive settings separate so old presets still round-trip.
constexpr int extraMacroLocks = (1 << 1) | (1 << 2) | (1 << 4);
constexpr int extraEffectLocks = (1 << 18) - (1 << 8);
constexpr int extraDialLocks = extraMacroLocks | extraEffectLocks;
struct Context
{
    Options options;
    bool fxLink = true, sync = false;
    Colour colour{};
    Effects fx{};
    float width = 1;
    bool holdDrive = false;
    int dialLocks = 0;
    bool held(int index) const { return (dialLocks & (1 << index)) != 0; }

    // Use the same retained values for candidate audition and the final roll.
    void retainEffects(Effects& result) const
    {
        if (holdDrive) result.drive = fx.drive;
        if (!(dialLocks & extraEffectLocks)) return;
        constexpr float Effects::*fields[]{&Effects::room, &Effects::damp, &Effects::rev, &Effects::time,
            &Effects::feedback, &Effects::delay, &Effects::rate, &Effects::depth, &Effects::chorus, &Effects::phaser};
        for (int i = 0; i < 10; ++i)
            if (held(i + 8)) result.*fields[i] = fx.*fields[i];
    }
    bool operator==(const Context &) const = default;
};
struct Patch
{
    Director::Controls ctl{};
    float width = 1;
};
inline Patch patchFor(Seed seed, const Context &context)
{
    Patch result;
    auto &c = result.ctl;
    c.seed = seed;
    c.bpm = 120;
    c.sync = context.sync;
    c.fx = context.fx;
    c.colour = context.colour;
    result.width = context.width;
    const auto &opt = context.options;
    auto f = arrangement(seed);
    for (int i = 0; i < 3; ++i)
    {
        auto ar = timing(f, seed, i, layerSeedFor(seed, -1, i));
        auto &l = c.layers[i];
        l = {-1, 1, 1, 0, .5f, std::sqrt(ar.attack / 4), std::sqrt(ar.release / 5)};
        if (seed >= bankSize)
        {
            juce::Random mix(derive(seed, 40 + i));
            if (i)
            {
                l.vol = .63f + .37f * mix.nextFloat();
                l.pan += (.5f - mix.nextFloat()) * (f.hint == 0 ? .08f : .38f);
                l.hp = .05f + .22f * mix.nextFloat();
            }
            l.lp = (i ? .79f : .89f) + (i ? .21f : .11f) * mix.nextFloat();
        }
    }
    juce::Random r(blanda::stream(seed, 7));
    const int hint = blanda::family(seed).hint;
    const bool bass = hint == 0;
    // Keep the familiar recipes for most rolls. The rest explore one edge
    // of the palette with a quieter counterweight, independently of locks.
    juce::Random variation(blanda::stream(seed, 81));
    const int focus = variation.nextInt(100) < 45 ? variation.nextInt(5) : -1;
    const float top = .81f + .19f * variation.nextFloat();
    const float low = .02f + .22f * variation.nextFloat();
    if (context.fxLink)
    {
        c.fx = effects(seed, seed, false);
        if (seed >= highBank)
        {
            if (hint==4 || hint==5 || hint==6)
            {
                const float space=.38f+.25f*articulation(seed);
                c.fx.delay*=space; c.fx.rev*=space; c.fx.feedback*=.78f;
            }
            if (bass) { c.fx.chorus*=.52f; c.fx.delay*=.65f; }
        }
        if (seed >= bankSize && context.sync)
        {
            constexpr int beats[]{5, 7, 8, 8, 10, 11};
            c.fx.time = beats[juce::Random(derive(seed, 60)).nextInt(6)] / 13.f;
        }
        context.retainEffects(c.fx);
        const float amount = .16f + .46f * r.nextFloat();
        if (opt.chaos)
            c.colour.chaos = focus == 4 ? top : focus == 0 ? low : amount;
        if (opt.width)
            result.width = (bass ? 1.10f : hint == 2 ? .94f : 1.20f) + .36f * r.nextFloat();
    }
    if (opt.macros)
    {
        juce::Random m(stream(seed, 8));
        float bright = .10f + m.nextFloat() * .54f;
        float texture = .10f + m.nextFloat() * .62f;
        float unison = .10f + m.nextFloat() * .68f;
        float motion = .21f + m.nextFloat() * .57f;
        if (!context.held(1)) c.colour.bright = focus == 2 ? top : focus == 1 ? low : bright;
        if (!context.held(2)) c.colour.texture = focus == 1 ? top : focus == 2 ? low : texture;
        if (!context.held(4)) c.colour.unison = focus == 0 ? top : focus == 3 ? low : unison;
        if (opt.wobble)
            c.colour.move = focus == 3 ? top : focus == 4 ? low : motion;
    }
    return result;
}
} // namespace blanda
