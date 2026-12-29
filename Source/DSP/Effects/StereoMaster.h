#pragma once
#include <juce_dsp/juce_dsp.h>

// Energy-referenced M/S control. The original middle signal never enters
// the side EQ. At unity width and below the crossover is transparent.
class StereoMaster
{
    float pole = 0, powerPole = 0, low = 0, midPower = 0, sidePower = 0;
    juce::dsp::Compressor<float> glue, fast;
    float makeup = 1, knee = 0, span = 0;
  public:
    void prepare(double sr, int block)
    {
        const juce::dsp::ProcessSpec spec{sr, (juce::uint32)block, 1};
        pole = 1 - std::exp(-juce::MathConstants<float>::twoPi * 122 / float(sr));
        powerPole = 1 - std::exp(-1.f / (.03f * float(sr)));
        glue.setThreshold(-12); glue.setRatio(4); glue.setAttack(30); glue.setRelease(120);
        fast.setThreshold(-10); fast.setRatio(4); fast.setAttack(2); fast.setRelease(200);
        glue.prepare(spec);
        fast.prepare(spec);
        // Keep the gain of the previous JUCE limiter below threshold.
        makeup = std::pow(10.f, 7.5f / 40.f) * juce::Decibels::decibelsToGain(2.5f);
        knee = juce::Decibels::decibelsToGain(-3.f);
        span = juce::Decibels::decibelsToGain(-1.f) - knee;
        reset();
    }
    void reset()
    {
        low = midPower = sidePower = 0;
        glue.reset();
        fast.reset();
    }
    float widen(float mid, float side, float width)
    {
        low += pole * (side - low);
        const float candidate = side * width - low * std::max(0.f, width - 1);
        midPower += powerPole * (mid * mid - midPower);
        sidePower += powerPole * (candidate * candidate - sidePower);
        // At S^2/M^2 = 3 a mono sum loses 6.02 dB. Compress the excess
        // above 1.5 smoothly, tending to 2.5 as the ratio rises.
        const float excess = sidePower - 1.5f * midPower;
        if (excess <= 0 || sidePower < 1.e-15f) return candidate;
        const float target = midPower * (1.5f + excess / (midPower + excess));
        return candidate * std::sqrt(std::max(.0625f, target / sidePower));
    }
    float linkedGain(float peak)
    {
        // Use the louder channel for both detectors so the image cannot
        // move with left/right gain reduction. Soft ceiling, no lookahead.
        const float after = fast.processSample(0, glue.processSample(0, peak)) * makeup;
        if (peak < 1.e-15f) return makeup;
        const float excess = after - knee;
        const float limited = excess > 0 ? knee + span * excess / (span + excess) : after;
        return limited / peak;
    }
};
