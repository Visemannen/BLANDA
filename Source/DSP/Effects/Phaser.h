#pragma once

#include <juce_dsp/juce_dsp.h>
#include "../SyncDivisions.h"

/**
 * Phaser effect wrapper using juce::dsp::Phaser.
 * mix 0.0 = dry pass-through (early-exit), 1.0 = 100% phaser wet.
 */
class PhaserEffect
{
public:
    void prepare (double sampleRate, int samplesPerBlock)
    {
        juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
        phaser.prepare (spec);
        ramp = int(std::ceil(sampleRate * .1));
    }

    void process (juce::AudioBuffer<float>& buffer)
    {

        if (!classic && currentMix == 0 && remaining <= 0) return;
        if (remaining > 0) remaining -= buffer.getNumSamples();
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        phaser.process (ctx);
    }

    void setVoice(bool legacy, float centreHz)
    {
        classic = legacy;
        centre = legacy ? 1300.f : centreHz;
    }
    void reset()
    {
        phaser.reset();
        remaining = 0;
    }

    // Host tempo + sync toggle — re-applied via setParameters next call.
    void setBPM (double newBpm, bool sync)
    {
        bpm     = newBpm;
        bpmSync = sync;
    }

    // rate: LFO Hz (0.05-10 when sync off; when sync on, re-interpreted as 0-1
    // knob position into the shared musical-division table).
    // depth: 0-1, feedback: -1-1, mix: 0-1
    void setParameters (float rate, float depth, float feedback, float mix)
    {


        float effRate = rate;
        if (bpmSync && bpm > 0.0)
        {
            const int idx = syncIndexFromKnob (rate);
            const double beatSeconds = 60.0 / bpm;
            const double cycleSec    = beatSeconds * kSyncDivisionBeats[idx];
            effRate = juce::jlimit(.01f, 90.f, float(1.0 / juce::jmax (0.01, cycleSec)));
        }

        if (!classic && currentMix > 0 && mix == 0) remaining = ramp;
        if (!classic && currentMix == 0 && mix > 0 && remaining <= 0) phaser.reset();
        currentMix = mix;
        phaser.setRate            (effRate);
        phaser.setDepth           (depth);
        phaser.setFeedback        (feedback);
        phaser.setCentreFrequency (centre);
        phaser.setMix             (mix);
    }

private:
    juce::dsp::Phaser<float> phaser;
    bool classic = false;
    int ramp = 0, remaining = 0;
    float centre = 1300.f, currentMix = 0.0f;
    double bpm        = 120.0;
    bool   bpmSync    = true;
};
