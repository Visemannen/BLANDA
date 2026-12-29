#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

// Ornstein-Uhlenbeck random walk that produces slow, bounded pitch wander
// in cents — mimics the pitch instability of analog oscillators.
// Without drift, stacked unison voices stay phase-locked and sound static.
//
// Call prepare(sr, voiceIdx) once, then tickCents(n) each audio block with
// the block size in samples. The result is an offset in cents to add to the
// voice's pitch calculation.
class AnalogDrift
{
public:
    void prepare (double sr, juce::int64 voiceSeed) noexcept
    {
        sampleRate = (sr > 0.0) ? sr : 44100.0;
        rng.setSeed ((juce::int64) 0xA15A5A5A ^ juce::int64(juce::uint64(voiceSeed) * 7919u));
        state = 0.0f;
        setParams (maxCentsAmp, rateHz);
    }

    // maxCents ≈ ±amplitude ceiling. rateHz ≈ OU cutoff (0.25–1 Hz sounds "analog").
    void setParams (float maxCents, float rateHzIn) noexcept
    {
        maxCentsAmp = juce::jmax (0.0f, maxCents);
        rateHz      = juce::jmax (0.01f, rateHzIn);
        const float tau = juce::MathConstants<float>::twoPi * rateHz / (float) sampleRate;
        alpha = juce::jlimit (1.0e-6f, 1.0f, 1.0f - std::exp (-tau));
        // Stationary variance of a one-pole driven by uniform noise.
        // Set RMS to one third of the limit, independent of sample rate.
        excitation = std::sqrt(alpha * (2.0f - alpha) / 3.0f);
    }

    // Advance n samples and return current drift in cents.
    float tickCents (int samplesToAdvance = 1) noexcept
    {
        for (int i = 0; i < samplesToAdvance; ++i)
        {
            const float noise = (rng.nextFloat() - 0.5f) * 2.0f;
            state += excitation * noise - alpha * state;
        }
        return juce::jlimit (-maxCentsAmp, maxCentsAmp, state * maxCentsAmp);
    }

private:
    double sampleRate   = 44100.0;
    float  excitation = 0.0f;
    float  state        = 0.0f;
    float  alpha        = 0.0f;
    float  maxCentsAmp  = 2.5f;
    float  rateHz       = 0.5f;
    juce::Random rng;
};
