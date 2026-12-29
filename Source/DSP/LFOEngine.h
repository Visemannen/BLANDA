#pragma once

#include <juce_dsp/juce_dsp.h>

class LFOEngine
{
public:
    LFOEngine()
    {
        osc.initialise ([] (float x) { return std::sin (x); });
    }

    void prepare (double sampleRate, int samplesPerBlock)
    {
        juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 1 };
        osc.prepare (spec);
        currentSampleRate = sampleRate;
        updateFrequency();
    }

    void setBPM (double newBpm, bool sync)
    {
        bpm = newBpm;
        bpmSync = sync;
        updateFrequency();
    }

    void setParameters (float rateHz, float syncedDenominator = 4.0f)
    {
        baseRateHz = rateHz;
        syncDenom = syncedDenominator; // e.g. 4 for 1/4th note
        updateFrequency();
    }

    float getNextSample()
    {
        return osc.processSample (0.0f); // Generate next sine sample
    }

private:
    void updateFrequency()
    {
        if (bpmSync && bpm > 0.0)
        {
            // BPM -> Hz. 
            // 120 bpm = 2 beats per second.
            // If denom = 4 (1/4 note), frequency = 2 Hz
            // If denom = 8 (1/8 note), frequency = 4 Hz
            float beatsPerSecond = static_cast<float>(bpm / 60.0);
            float freq = beatsPerSecond * (syncDenom / 4.0f);
            osc.setFrequency (freq);
        }
        else
        {
            osc.setFrequency (baseRateHz);
        }
    }

    juce::dsp::Oscillator<float> osc;
    double currentSampleRate = 44100.0;
    double bpm = 120.0;
    bool bpmSync = true;
    
    float baseRateHz = 1.0f;
    float syncDenom = 4.0f; 
};
