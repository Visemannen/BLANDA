#pragma once

#include <juce_dsp/juce_dsp.h>

// PolyBLEP band-limited oscillator. Replaces the naive juce::dsp::Oscillator
// initialised with raw saw/square/triangle lambdas — those alias badly above
// MIDI ~72. PolyBLEP adds a polynomial residual at each phase-wrap to cancel
// the aliased components, giving a clean spectrum up to Nyquist.
//
// API mirrors juce::dsp::Oscillator<float> just enough to drop into existing
// code: prepare(ProcessSpec), setFrequency(Hz), process(ProcessContext).
class PolyBlepOscillator
{
public:
    enum class Waveform { Saw, Square, Triangle, Sine };

    void prepare (const juce::dsp::ProcessSpec& spec) noexcept
    {
        sampleRate = spec.sampleRate;
        updateIncrement();
    }

    void setFrequency (float hz, bool /*force*/ = false) noexcept
    {
        frequency = juce::jlimit (0.0f, float(sampleRate*.47), hz);
        updateIncrement();
    }

    void setWaveform (Waveform w) noexcept { waveform = w; }

    void reset(float start=0) noexcept { phase = start; triState = -0.25f; }

    // Returns the next sample. Cheap enough to call per-sample per-voice.
    float tick() noexcept
    {
        const float dt = increment;
        float out = 0.0f;

        switch (waveform)
        {
            case Waveform::Sine:
                out = std::sin (phase * juce::MathConstants<float>::twoPi);
                break;

            case Waveform::Saw:
                out = 2.0f * phase - 1.0f;
                out -= polyBlep (phase, dt);
                break;

            case Waveform::Square:
            {
                out = phase < 0.5f ? 1.0f : -1.0f;
                out += polyBlep (phase, dt);
                float p2 = phase + 0.5f;
                if (p2 >= 1.0f) p2 -= 1.0f;
                out -= polyBlep (p2, dt);
                break;
            }

            case Waveform::Triangle:
            {
                // Band-limited triangle via leaky-integrated PolyBLEP square.
                // The leak factor 0.999 kills DC without touching the audio band.
                float sq = phase < 0.5f ? 1.0f : -1.0f;
                sq += polyBlep (phase, dt);
                float p2 = phase + 0.5f;
                if (p2 >= 1.0f) p2 -= 1.0f;
                sq -= polyBlep (p2, dt);
                triState = 0.999f * triState + dt * sq;
                out = 4.0f * triState;
                break;
            }
        }

        phase += dt;
        if (phase >= 1.0f) phase -= 1.0f;
        return out;
    }

    // JUCE-style process — writes same mono signal to all channels of the block.
    template <typename ProcessContext>
    void process (const ProcessContext& ctx) noexcept
    {
        auto& outBlock = ctx.getOutputBlock();
        const auto numSamples = outBlock.getNumSamples();
        const auto numCh      = outBlock.getNumChannels();

        for (size_t s = 0; s < numSamples; ++s)
        {
            const float v = tick();
            for (size_t ch = 0; ch < numCh; ++ch)
                outBlock.getChannelPointer (ch)[s] = v;
        }
    }

private:
    static float polyBlep (float t, float dt) noexcept
    {
        if (t < dt)             { t = t / dt;           return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt)      { t = (t - 1.0f) / dt;  return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    void updateIncrement() noexcept
    {
        increment = (sampleRate > 0.0) ? static_cast<float> (frequency / sampleRate) : 0.0f;
    }

    double sampleRate = 44100.0;
    float  frequency  = 440.0f;
    float  increment  = 0.0f;
    float  phase      = 0.0f;
    float  triState   = 0.0f;
    Waveform waveform = Waveform::Saw;
};
