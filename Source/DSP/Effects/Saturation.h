#pragma once
#include <juce_dsp/juce_dsp.h>
class SaturationEffect
{
    juce::dsp::Oversampling<float> os{2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true,
                                      true};
    using OS = juce::dsp::Oversampling<float>;
    OS wide{2};
    bool classic = false;
    juce::dsp::LookupTableTransform<float> shape, sine;
    double rate = 48000;
    juce::SmoothedValue<float> amount, fold;

  public:
    void prepare(double sr, int n)
    {
        os.initProcessing((size_t)n);
        // Use the odd symmetry for precision near zero. Evaluate outliers
        // directly, including deep folds with unusually large input.
        shape.initialise([](float x){ return std::tanh(x); }, 0.f, 8.f, 8193);
        sine.initialise([](float x){ return std::sin(x); }, 0.f, 8.f, 8193);
        rate = sr;
        // Two half-band stages. The second sees a signal already bandlimited
        // by the first, so it can have a substantially wider transition.
        wide.clearOversamplingStages();
        wide.addOversamplingStage(OS::filterHalfBandPolyphaseIIR, .05f, -80.f, .06f, -70.f);
        wide.addOversamplingStage(OS::filterHalfBandPolyphaseIIR, .30f, -55.f, .36f, -47.f);
        wide.setUsingIntegerLatency(true);
        wide.initProcessing((size_t)n);
        jassert(wide.getLatencyInSamples() == os.getLatencyInSamples());
        reset();
    }
    void reset(bool legacy = false)
    {
        classic = legacy;
        (classic ? os : wide).reset();
        fold.reset(rate * (classic ? 2 : 4), .006);
        amount.reset(rate * (classic ? 2 : 4), .012);
        fold.setCurrentAndTargetValue(0);
        amount.setCurrentAndTargetValue(0);
    }
    int latency() const { return juce::roundToInt((classic ? os : wide).getLatencyInSamples()); }
    void process(juce::AudioBuffer<float> &b, float drive, float folding)
    {
        fold.setTargetValue(folding);
        amount.setTargetValue(drive);
        juce::dsp::AudioBlock<float> block(b);
        auto &filter = classic ? os : wide;
        auto high = filter.processSamplesUp(block);
        if (!classic && drive == 0 && !amount.isSmoothing() && !fold.isSmoothing())
        {
            filter.processSamplesDown(block);
            return;
        }
        for (size_t i = 0; i < high.getNumSamples(); ++i)
        {
            const float mix = fold.getNextValue();
            float a = amount.getNextValue(), k = 1 + 4 * a;
            for (size_t c = 0; c < 2; ++c)
            {
                float &x = high.getChannelPointer(c)[i];
                const float v = k * x;
                const float soft = classic || std::abs(v) > 8 ? std::tanh(v)
                    : std::copysign(shape[std::abs(v)], v);
                x += a * (soft / (1 + .65f * a) - x);
                // Odd, bounded transfer at the internal rate, with short peaks of extra harmonics.
                if (mix > 0)
                {
                    const float u = 6 * x;
                    const float wave = classic || std::abs(u) > 8 ? std::sin(u)
                        : u < 0 ? -sine[-u] : sine[u];
                    x += mix * (.28f * wave - x);
                }
            }
        }
        filter.processSamplesDown(block);
    }
};
