#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>
#include <array>

/**
 * 8-channel Feedback Delay Network (FDN) reverb.
 *
 * Replaces JUCE's Freeverb clone with a proper FDN for richer, less metallic tails.
 *
 * Architecture:
 *  - 8 parallel delay lines of different lengths (scaled to sample rate)
 *  - 8×8 normalised Hadamard mixing matrix (optimal energy distribution)
 *  - Per-delay-line 1-pole IIR lowpass for HF damping
 *  - Per-delay-line RT60-derived feedback gain
 *  - Per-delay-line slow LFO modulation (±1.5 smp) to prevent comb resonances
 *  - Pre-delay buffer (0–50 ms, grows with roomSize)
 *  - Stereo output with orthogonal taps
 *
 * Interface identical to the old ReverbEffect wrapper — Director.h needs no changes.
 */
class ReverbEffect
{
public:
    // -------------------------------------------------------------------------
    void prepare (double sampleRate, int /*samplesPerBlock*/)
    {
        sr = sampleRate;
        wetRamp.reset(sr,.015);
        cut = 1.f - std::exp(-6.28318530718f * 155.f / float(sr));
        allocateDelayLines();
        transition = std::max(1, int(.018 * sr));
        for (auto &stage : diffusers) stage.prepare(sr);
        for (size_t i = 0; i < sine.size(); ++i)
            sine[i] = std::sin(float(i) * juce::MathConstants<float>::twoPi / (sine.size()-1));
        reset();
    }

    void reset(bool legacy = false)
    {
        classic = legacy;
        for (auto &stage : diffusers) stage.reset();
        sleeping = true;
        idle = fade = 0;
        for (int i = 0; i < kN; ++i)
        {
            std::fill (delayLine[i].begin(), delayLine[i].end(), 0.0f);
            writePos[i]  = 0;
            dampState[i] = 0.0f;
            lfoPhase[i] = float(i)/kN;
        }
        std::fill(predelayL.begin(),predelayL.end(),0.f);
        std::fill(predelayR.begin(),predelayR.end(),0.f);
        predelayPos = 0;
        bassL = bassR = 0;
        initial=true;
        lastRoom = -1.0f;  // force recalculation on next setParameters call
        lastDamp = -1.0f;
    }

    // roomSize 0-1 maps to small room through vast hall
    // damping  0-1: 0 = 20 kHz (bright), 1 = 2 kHz (dark)
    // wet      0-1: mix level
    void setParameters (float roomSize, float damping, float wet)
    {
        // Only recalculate the expensive pow/exp paths when room or damp actually changed.
        // Moving these knobs mid-playback previously caused audible FDN modulation (wobble)
        // because fbGain and dampCoef jumped every block.
        if (roomSize != lastRoom || damping != lastDamp)
        {
            lastRoom = roomSize;
            lastDamp = damping;

            // Decay time: 0.5 s (roomSize=0) to 8.0 s (roomSize=1)
            const float decayTime = 0.5f + roomSize * 7.5f;

            // Feedback gain per line from RT60 formula: 10^(-3 * delayLen / decayTime)
            for (int i = 0; i < kN; ++i)
            {
                const float delayLenSec = static_cast<float> (delayLenSamples[i]) / static_cast<float> (sr);
                fbGain[i] = std::pow (10.0f, -3.0f * delayLenSec / decayTime);
            }

            // HF damping coefficient from 1-pole IIR: a = exp(-2π * fc / sr)
            const float fc = 20000.0f * std::pow (0.1f, damping);  // 20 kHz→2 kHz
            const float a  = std::exp (-6.28318530718f * fc / static_cast<float> (sr));
            for (int i = 0; i < kN; ++i)
                dampCoef[i] = a;

            // Pre-delay: up to 50 ms based on roomSize
            requested = juce::jlimit(0, int(predelayL.size()) - 1, int(roomSize * .05 * sr));
            if (initial || classic || sleeping) predelaySamples = requested;
        }

        if(initial)wetRamp.setCurrentAndTargetValue(wet);
        else wetRamp.setTargetValue(wet);
        initial=false;
    }

    // -------------------------------------------------------------------------
    void process (juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumChannels() < 2) return;

        const int numSamples = buffer.getNumSamples();
        if (!classic)
        {
            if (wetRamp.getTargetValue() > 0 || wetRamp.isSmoothing())
            {
                sleeping = false;
                idle = 0;
            }
            else if (sleeping) return;
            else if ((idle += numSamples) > int(sr * 16.1))
            {
                // Two maximum decay periods after the send closed. Clear
                // state once so a later wake cannot replay the previous room.
                reset();
                wetRamp.setCurrentAndTargetValue(0);
                return;
            }
        }
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);

        for (int n = 0; n < numSamples; ++n)
        {
            const float wetLevel=wetRamp.getNextValue();
            const float dryLevel=1.f-wetLevel*.5f;
            // --- Pre-delay ---------------------------------------------------
            const int pdSize = static_cast<int> (predelayL.size());
            if (!classic && !fade && requested != predelaySamples)
            {
                previous = predelaySamples;
                predelaySamples = requested;
                fade = transition;
            }
            float inL = wetLevel > 0 ? L[n] : 0, inR = wetLevel > 0 ? R[n] : 0;
            if (!classic)
                for (auto &stage : diffusers) stage.tick(inL, inR);
            predelayL[predelayPos] = inL;
            predelayR[predelayPos] = inR;
            auto at = [&](int delay)
            {
                int p = predelayPos - delay;
                return p < 0 ? p + pdSize : p;
            };
            const int pdRead = at(predelaySamples);
            inL = predelayL[pdRead];
            inR = predelayR[pdRead];
            if (fade)
            {
                const int old = at(previous);
                const float weight = float(fade--) / transition;
                inL += weight * (predelayL[old] - inL);
                inR += weight * (predelayR[old] - inR);
            }
            predelayPos = (predelayPos + 1) % pdSize;

            // Keep the bottom octave from accumulating over a long decay.
            bassL += cut * (inL - bassL);
            bassR += cut * (inR - bassR);


            // --- Read delay lines (with LFO modulation) ----------------------
            float x[kN];
            for (int i = 0; i < kN; ++i)
            {
                // Advance LFO
                lfoPhase[i] += lfoRate[i] / static_cast<float> (sr);
                if (lfoPhase[i] > 1.0f) lfoPhase[i] -= 1.0f;
                float lfoMod;
                if (classic) lfoMod = 1.5f * std::sin(6.28318530718f * lfoPhase[i]);
                else
                {
                    float t = lfoPhase[i] * 1024;
                    int j = std::min(int(t), 1023);
                    lfoMod = 1.5f * (sine[j] + (t-j) * (sine[j+1]-sine[j]));
                }

                const int len  = delayLenSamples[i];
                const float frac = 1.5f + lfoMod;  // fractional read offset
                const int  iOff  = static_cast<int> (frac);
                const float frac2 = frac - static_cast<float> (iOff);
                int r0 = writePos[i] + 3 - iOff;
                if (r0 >= len) r0 -= len;
                const int r1 = r0 ? r0 - 1 : len - 1;

                // Linear interpolation
                x[i] = delayLine[i][r0] * (1.0f - frac2) + delayLine[i][r1] * frac2;

                // 1-pole IIR lowpass damping
                dampState[i] = (1.0f - dampCoef[i]) * x[i] + dampCoef[i] * dampState[i];
                x[i] = dampState[i];
            }

            // --- Hadamard mixing matrix (8×8, normalised by 1/√8) -----------
            // Fast Walsh-Hadamard using butterfly stages (log2(8) = 3 passes)
            float h[kN];
            for (int i = 0; i < kN; ++i) h[i] = x[i];

            // Stage 1 (stride 1)
            for (int i = 0; i < kN; i += 2) { float a = h[i], b = h[i+1]; h[i] = a+b; h[i+1] = a-b; }
            // Stage 2 (stride 2)
            for (int i = 0; i < kN; i += 4) {
                float a = h[i], b = h[i+2]; h[i] = a+b; h[i+2] = a-b;
                float c = h[i+1], d = h[i+3]; h[i+1] = c+d; h[i+3] = c-d;
            }
            // Stage 3 (stride 4)
            for (int i = 0; i < 4; ++i) { float a = h[i], b = h[i+4]; h[i] = a+b; h[i+4] = a-b; }

            constexpr float kNorm = 0.35355339059f; // 1/sqrt(8)
            for (int i = 0; i < kN; ++i) h[i] *= kNorm;

            // --- Write back into delay lines (input injection + feedback) ----
            for (int i = 0; i < kN; ++i)
            {
                delayLine[i][writePos[i]] = (.59f * (i%2 ? inR-bassR : inL-bassL)) + fbGain[i] * h[i];
                if (++writePos[i] == delayLenSamples[i]) writePos[i] = 0;
            }

            // Orthogonal mid and side projections, with the diffuse centre
            // slightly louder so the room survives summing to mono.
            const float mid  = (x[0]-x[1]+x[2]+x[3]-x[4]+x[5]-x[6]-x[7])*.237f;
            const float side = (x[0]+x[1]-x[2]+x[3]+x[4]-x[5]-x[6]-x[7])*.166f;
            L[n] = L[n] * dryLevel + (mid + side) * wetLevel;
            R[n] = R[n] * dryLevel + (mid - side) * wetLevel;
        }
    }

private:
    // -------------------------------------------------------------------------
    static constexpr int kN = 8;

    // Four Schroeder input allpasses per side. Durations follow the measured
    // 48 kHz prototype. No allocations occur when switching presets.
    struct Diffuser
    {
        int lengths[2];
        float g;
        struct Tap
        {
            std::vector<float> z;
            size_t p = 0;
            void tick(float &x, float coefficient)
            {
                const float value = x - coefficient * z[p];
                x = coefficient * value + z[p];
                z[p] = value;
                if (++p == z.size()) p = 0;
            }
        } tap[2]{};
        void prepare(double sr)
        {
            for (int c : {0,1})
                tap[c].z.resize(std::max(1, int(std::round(lengths[c] * sr / 48000))));
        }
        void reset()
        {
            for (auto &t : tap)
            {
                std::fill(t.z.begin(),t.z.end(),0.f);
                t.p = 0;
            }
        }
        void tick(float &l, float &r)
        {
            tap[0].tick(l, g);
            tap[1].tick(r, g);
        }
    };
    Diffuser diffusers[4]{{{83,97},-.61f},{{149,163},.57f},{{251,269},-.61f},{{389,419},.57f}};
    std::array<float,1025> sine{};
    bool classic = false, sleeping = true;
    int transition = 1, fade = 0, previous = 0, requested = 0, idle = 0;
    // Delay lengths in ms, spread 31–78 ms
    static constexpr float kDelayMs[kN] = { 31.7f, 37.1f, 43.1f, 46.6f, 53.5f, 61.1f, 70.8f, 77.8f };

    // Slow per-line LFO rates (Hz) to break up comb resonances
    const float lfoRate[kN] = { 0.15f, 0.19f, 0.23f, 0.31f, 0.37f, 0.47f, 0.53f, 0.63f };

    void allocateDelayLines()
    {
        for (int i = 0; i < kN; ++i)
        {
            delayLenSamples[i] = juce::jmax (1, static_cast<int> (kDelayMs[i] * 0.001 * sr));
            delayLine[i].assign (delayLenSamples[i], 0.0f);
            writePos[i]  = 0;
            lfoPhase[i]  = static_cast<float> (i) / kN;  // stagger phases
            dampState[i] = 0.0f;
            lfoPhase[i] = float(i)/kN;
            fbGain[i]    = 0.5f;
            dampCoef[i]  = 0.0f;
        }

        // Pre-delay buffer: max 80 ms
        const int pdMaxSamples = juce::jmax (8, static_cast<int> (0.08 * sr));
        predelayL.assign (pdMaxSamples, 0.0f);
        predelayR.assign (pdMaxSamples, 0.0f);
        predelayPos = 0;
    }

    // -------------------------------------------------------------------------
    std::vector<float> delayLine[kN];
    int   delayLenSamples[kN]{};
    int   writePos[kN]{};
    float lfoPhase[kN]{};
    float dampCoef[kN]{};
    float dampState[kN]{};
    float fbGain[kN]{};

    std::vector<float> predelayL, predelayR;
    int   predelayPos    = 0;
    int   predelaySamples = 0;

    float bassL=0, bassR=0, cut=0;
    bool initial=true;
    juce::SmoothedValue<float> wetRamp;
    double sr = 44100.0;

    float lastRoom = -1.0f;
    float lastDamp = -1.0f;
};
