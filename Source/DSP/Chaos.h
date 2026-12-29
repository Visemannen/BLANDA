#pragma once
#include "Recipe.h"

namespace blanda
{
// No random stream or host clock. A patch starts its own motion at sample zero.
struct ChaosMotion
{
    Colour colour{};
    float edge = 0, swing = 1, fold = 0, sweep = 0, space = 0;

    static float depth(float knob)
    {
        const float u = std::max(0.f, 2 * knob - 1);
        return u * u * (3 - 2 * u);
    }
    ChaosMotion(Colour base, float depth, double t) : colour(base), edge(depth)
    {
        if (edge <= 0) return;
        // Only layer two bends. The other clocks articulate partials, drive
        // and space independently, even during the flat part of a pitch bend.
        const float pulse = float(std::sin(6.283185307 * (2.25*t + .16*std::sin(7.7*t)) + .36*std::sin(23*t)));
        swing = std::exp2(edge * (.035f * pulse + .008f * float(std::sin(34*t))));
        const float grain = float(std::sin(19.3*t + 1.8*std::sin(5.1*t)));
        const float flash = float(std::sin(31.7*t + 2.2*std::sin(8.9*t)));
        colour.texture += edge * (1 - base.texture) * (.54f + .36f*grain);
        colour.bright += edge * ((1 - base.bright) * (.42f + .24f*pulse + .16f*flash)
                                 - base.bright * .16f * (1 - flash));
        const float accent = .5f + .5f * flash;
        fold = edge * edge * (.08f + .54f * accent * accent);
        sweep = .55f * pulse + .45f * grain;
        space = float(std::sin(4.7*t + .9*std::sin(7.1*t)));
    }
    Effects effects(Effects f) const
    {
        if (edge <= 0) return f;
        f.drive = std::min(1.f, f.drive + edge * f.drive * (1 - f.drive) * 1.48f);
        f.rev *= 1 - edge * (.66f + .21f * space);
        f.delay *= 1 - edge * (.51f - .25f * space);
        f.feedback *= 1 - .33f * edge;
        f.chorus = std::min(1.f, f.chorus + edge * f.chorus * (1 - f.chorus) * 1.6f);
        f.phaser += std::min(1.f, f.phaser * 12) * edge * (.68f - f.phaser);
        return f;
    }
};
}
