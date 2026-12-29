#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "../SyncDivisions.h"

// Two heads a quarter cycle apart give even a centred source stereo motion.
// Limit pitch excursion at fast sync divisions by reducing modulation time.
class ChorusEffect
{
    juce::AudioBuffer<float> line;
    juce::SmoothedValue<float> depth, frequency, mix, feedback;
    float sr = 48000, phase = 0, centre = 0;
    int pos = 0;
    double bpm = 120;
    bool sync = false, classic = false;
    float second = 0;

  public:
    void prepare(double rate, int)
    {
        sr = float(rate);
        line.setSize(2, int(.04 * rate) + 4);
        for (auto *x : {&depth, &frequency, &mix, &feedback})
            x->reset(sr, .018);
        reset();
    }
    void setClassic(bool old) { classic = old; }
    void reset()
    {
        line.clear();
        phase = second = 0;
        pos = 0;
        for (auto *x : {&depth, &frequency, &mix, &feedback})
            x->setCurrentAndTargetValue(x->getTargetValue());
    }
    void setBPM(double value, bool locked)
    {
        bpm = value;
        sync = locked;
    }
    void setParameters(float rate, float amount, float ms, float fb, float wet)
    {
        frequency.setTargetValue(sync ? float(juce::jlimit(30.,400.,bpm) / (60 * kSyncDivisionBeats[syncIndexFromKnob(rate)]))
                                      : .05f + 3.95f * rate);
        centre = ms * .001f * sr;
        depth.setTargetValue(amount);
        mix.setTargetValue(wet);
        feedback.setTargetValue(fb);
    }
    void process(juce::AudioBuffer<float> &b)
    {
        const int length = line.getNumSamples();
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float hz = frequency.getNextValue();
            float swing = depth.getNextValue() * sr * .005f / std::max(.82f, hz);
            // Limit the worst-case phase slope of two nearly opposing taps
            // to that of the previous solo head. Mix ratio 4:1.
            constexpr float ratio = .618033989f;
            if (!classic) swing *= 3.f / (4.f + ratio);
            const float wet = mix.getNextValue(), fb = feedback.getNextValue();
            for (int c = 0; c < 2; ++c)
            {
                auto *data = line.getWritePointer(c);
                auto tap = [&](float d)
                {
                    int idx = pos - int(d);
                    if (idx < 0) idx += length;
                    return data[idx] + (d - int(d)) * (data[idx == 0 ? length - 1 : idx - 1] - data[idx]);
                };
                constexpr float tau = juce::MathConstants<float>::twoPi;
                float x = tap(centre + swing * std::sin(tau * (phase + c * .25f)));
                if (!classic)
                {
                    // A quieter, slower pair of taps. Keep the primary pair
                    // on its selected division with a slower second pair.
                    float y = tap(centre * 1.5f + swing * std::sin(tau * (second - c * .25f + .5f)));
                    // Normalise the uncorrelated energy for the return only.
                    x = (4 * x + y) / std::sqrt(17.f);
                }
                const float dry = b.getSample(c, i);
                data[pos] = wet > 0 ? dry - fb * x : 0;
                b.setSample(c, i, (dry + wet * (x - dry)) * (1.f + 1.16f * wet * (1.f - wet)));
            }
            if (++pos == length)
                pos = 0;
            phase += hz / sr;
            if (!classic)
            {
                second += hz * (sync ? .5f : ratio) / sr;
                if (second >= 1) second -= 1;
            }
            if (phase >= 1)
                phase -= 1;
        }
    }
};

