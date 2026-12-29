#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// Drop-in replacement for juce::ADSR that power-curves the raw linear ramp.
// curveExp < 1 = faster-to-peak (percussive punch), curveExp > 1 = ease-in
// (softer onset). Release inherits the same curve. With curveExp == 1 the
// behaviour is bit-identical to juce::ADSR.
class ExpoADSR
{
public:
    using Parameters = juce::ADSR::Parameters;

    void setSampleRate (double sr) noexcept            { adsr.setSampleRate (sr); }
    void setParameters (const Parameters& p) noexcept  { adsr.setParameters (p); }
    const Parameters& getParameters() const noexcept   { return adsr.getParameters(); }

    void noteOn()  noexcept { adsr.noteOn(); }
    void noteOff() noexcept { adsr.noteOff(); }
    bool isActive() const noexcept { return adsr.isActive(); }
    void reset() noexcept { adsr.reset(); }

    // 0.3 – 3.0, 1.0 = linear. Sweet spot for punch: 0.5–0.8.
    void setCurve (float exp) noexcept
    {
        curveExp = juce::jlimit (0.3f, 3.0f, exp);
        isLinear = std::abs (curveExp - 1.0f) < 0.001f;
    }

    float getNextSample() noexcept
    {
        const float v = adsr.getNextSample();
        return isLinear ? v : std::pow (v, curveExp);
    }

    void applyEnvelopeToBuffer (juce::AudioBuffer<float>& buffer, int startSample, int numSamples) noexcept
    {
        if (isLinear) { adsr.applyEnvelopeToBuffer (buffer, startSample, numSamples); return; }

        const int numCh = buffer.getNumChannels();
        for (int s = 0; s < numSamples; ++s)
        {
            const float env = std::pow (adsr.getNextSample(), curveExp);
            for (int ch = 0; ch < numCh; ++ch)
                buffer.getWritePointer (ch)[startSample + s] *= env;
        }
    }

private:
    juce::ADSR adsr;
    float curveExp = 1.0f;
    bool  isLinear = true;
};
