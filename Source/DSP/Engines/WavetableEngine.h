#pragma once

#include "../EngineBase.h"
#include "../Modulation/AnalogDrift.h"
#include "../Modulation/ExpoADSR.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <mutex>

/**
 * Wavetable synthesis engine with 14 mathematically generated waveforms,
 * mipmapped for alias-free playback across the full MIDI range, 4-point
 * Hermite interpolation, real-time morph between any two tables, LFO-driven
 * morph animation, supersaw-weighted unison, and vibrato.
 *
 * Tables are built once at first instance construction, then shared across
 * all instances. Mipmap levels are FFT-free: per level we just truncate the
 * additive-synthesis harmonic set (level k uses H_BASE >> k harmonics).
 * Cheaper than FFT+iFFT and gives identical aliasing properties.
 */
class WavetableEngine : public EngineBase
{
public:
    static constexpr int TABLE_SIZE = 2048;
    static constexpr int NUM_TABLES = 14;
    static constexpr int MAX_VOICES = 7;
    static constexpr int NUM_MIPS   = 11;   // level 0 = full band, level 10 = near-DC
    static constexpr int H_BASE     = 256;  // harmonics at mip level 0 — plenty of sparkle for bass notes

    WavetableEngine()
    {
        std::call_once (tablesInitFlag, []() { generateAllTablesStatic(); });
    }

    // =========================================================================
    void prepare (double sampleRate, int samplesPerBlock) override
    {
        currentSampleRate = sampleRate;
        juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
        filter.prepare (spec);
        adsr.setSampleRate (sampleRate);
        drift.prepare (sampleRate, 29);

        tempBuf.setSize (2, samplesPerBlock, false, false, true);
        body.setSize(2, samplesPerBlock);
    }

    // =========================================================================
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override
    {
        if (!adsr.isActive()) return;

        const float twoPi    = juce::MathConstants<float>::twoPi;
        const int   numCh    = buffer.getNumChannels();

        tempBuf.clear (0, numSamples);

        const float movement=pad ? .46f*(1.f-std::exp(-age/1.1f))+.25f*std::sin(morphLfoPhase*twoPi) : 0;
        float cutoff=(baseCutoffHz+900.f*velNorm)*std::exp2(movement+colour.bright*1.6f)
            *std::pow(baseFreqHz/330.f,.32f);
        filter.setCutoffFrequency(juce::jlimit(40.f,float(currentSampleRate*.44),cutoff));
        age+=float(numSamples/currentSampleRate);
        const float driftMult    = std::exp2f (drift.tickCents (numSamples) / 1200.0f);
        const float bendBaseFreq = baseFreqHz * pitchBendMult * driftMult;
        const float phaseInc     = TABLE_SIZE / (float) currentSampleRate;
        const float invSR        = 1.0f / (float) currentSampleRate;
        const float activeVibDepth = vibratoDepth * modWheel;

        const float safeFreq = bendBaseFreq * 1.10f;
        const int mipLevel = selectMipLevel (safeFreq);
        // Fade to the shorter harmonic series before the current table crosses Nyquist.
        const float limit = .5f * float(currentSampleRate) / std::max(1, H_BASE >> mipLevel);
        const float transition = mipLevel < 8 ? juce::jlimit(0.f, 1.f, (safeFreq / limit - .88f) / .12f) : 0.f;
        const float octave = std::max(0.f, colour.unison - .78f) * 1.18f
                           * juce::jlimit(0.f,1.f,(.22f - safeFreq * invSR)*15.f);
        const auto& lutA = tables[tableA][mipLevel];
        const auto& lutB = tables[tableB][mipLevel];

        float* outL = tempBuf.getWritePointer (0);
        float* outR = (numCh > 1) ? tempBuf.getWritePointer (1) : nullptr;

        for (int s = 0; s < numSamples; ++s)
        {
            // --- Morph LFO -------------------------------------------------
            if (morphLfoActive)
            {
                morphLfoPhase += morphLfoRate * invSR * (1.f+colour.move*2.f+colour.chaos);
                if (morphLfoPhase >= 1.0f) morphLfoPhase -= 1.0f;
                morphPos = juce::jlimit(0.f,1.f,centre + (.17f+.18f*colour.move+.12f*colour.chaos)
                    *std::sin(morphLfoPhase*twoPi) + .13f*colour.texture);
            }

            // --- Vibrato ---------------------------------------------------
            vibratoPhase += vibratoRate * invSR;
            if (vibratoPhase >= 1.0f) vibratoPhase -= 1.0f;
            const float vibratoFactor = (activeVibDepth > 0.0f)
                ? std::exp2f (std::sin (vibratoPhase * twoPi) * activeVibDepth / 1200.0f)
                : 1.0f;

            const float perVoiceFreqFactor = bendBaseFreq * vibratoFactor;
            const float oneMinusMorph      = 1.0f - morphPos;

            // --- Unison voice mix ------------------------------------------
            float leftSample = 0.0f, rightSample = 0.0f;

            for (int v = 0; v < activeVoices; ++v)
            {
                Voice& voice = voices[v];

                // Morph between two wavetables at the same phase position
                const float sA = hermite4 (lutA, voice.phase);
                const float sB = hermite4 (lutB, voice.phase);
                float vs = sA * oneMinusMorph + sB * morphPos;
                if (transition > 0)
                {
                    float next = hermite4(tables[tableA][mipLevel+1],voice.phase) * oneMinusMorph
                               + hermite4(tables[tableB][mipLevel+1],voice.phase) * morphPos;
                    vs += transition * (next - vs);
                }
                if (octave > 0)
                {
                    const float halo = hermite4(tables[tableB][mipLevel+1],2.f*voice.phase);
                    vs += octave * (halo - .36f * vs);
                }

                const float freq = perVoiceFreqFactor * detuneMult[v];
                voice.phase += freq * phaseInc;
                while (voice.phase >= TABLE_SIZE) voice.phase -= TABLE_SIZE;

                leftSample  += vs * leftGain[v];
                rightSample += vs * rightGain[v];
            }

            if (useBandpass) { body.setSample(0,s,leftSample); body.setSample(1,s,rightSample); }
            outL[s] = leftSample;
            if (outR) outR[s] = rightSample;
        }

        // --- Filter --------------------------------------------------------
        {
            juce::dsp::AudioBlock<float> block (tempBuf.getArrayOfWritePointers(), (size_t) tempBuf.getNumChannels(), 0, (size_t) numSamples);
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            filter.process (ctx);
        }

        if (useBandpass)
            for (int c=0; c<numCh; ++c)
                for (int i=0; i<numSamples; ++i)
                    tempBuf.setSample(c,i,.76f*tempBuf.getSample(c,i)+.62f*body.getSample(c,i));
        adsr.applyEnvelopeToBuffer (tempBuf, 0, numSamples);

        for (int ch = 0; ch < numCh; ++ch)
            buffer.addFrom (ch, startSample, tempBuf, ch, 0, numSamples, velNorm);
    }

    // =========================================================================
    void randomize (blanda::Seed seed, int categoryHint = 0) override
    {
        juce::Random r (seed);
        adsr.reset();filter.reset();
        drift.prepare(currentSampleRate,blanda::engineStream(seed,voiceIndex+1));
        pad=categoryHint==2;
        juce::Random phaseRng(blanda::engineStream(seed,voiceIndex+10));

        // Category → table pool. Strict gates: Bass never picks Bell, Pad
        // never picks sub-heavy, etc. Table indices map into generateAllTablesStatic.
        //   0 Saw   1 SoftSaw   2 Square   3 SoftSquare   4 Triangle
        //   5 AhVowel 6 EeVowel 7 HardSync 8 Pulse25 9 Pulse12.5
        //  10 Hollow 11 Bell  12 Bright  13 SubHeavy
        static constexpr int kBassTables   [] = { 0, 1, 3, 10, 13 };
        static constexpr int kLeadTables   [] = { 0, 2, 7, 12 };
        static constexpr int kPadTables    [] = { 1, 3, 4, 5, 6, 10 };
        static constexpr int kStabTables   [] = { 2, 7, 8, 9, 11, 12 };
        static constexpr int kPluckTables  [] = { 0, 1, 4, 8, 9, 11 };
        static constexpr int kKeysTables   [] = { 4, 5, 6, 10, 11, 13 };
        static constexpr int kStringsTables[] = { 1, 4, 5, 10 };

        const int* pool = kLeadTables; int poolN = (int) std::size (kLeadTables);
        switch (categoryHint)
        {
            case 0: pool = kBassTables;    poolN = (int) std::size (kBassTables);    break;
            case 1: pool = kLeadTables;    poolN = (int) std::size (kLeadTables);    break;
            case 2: pool = kPadTables;     poolN = (int) std::size (kPadTables);     break;
            case 4: pool = kStabTables;    poolN = (int) std::size (kStabTables);    break;
            case 5: pool = kPluckTables;   poolN = (int) std::size (kPluckTables);   break;
            case 6: pool = kKeysTables;    poolN = (int) std::size (kKeysTables);    break;
            case 7: pool = kStringsTables; poolN = (int) std::size (kStringsTables); break;
        }
        tableA = pool[r.nextInt (poolN)];
        do { tableB = pool[r.nextInt (poolN)]; } while (tableB == tableA && poolN > 1);

        if (recipeStyle>=0)
        {
            if(categoryHint==1) { tableA=recipeStyle==2 ? 8 : 0; tableB=recipeStyle==1 ? 12 : 1; }
            if(categoryHint==5) { tableA=recipeStyle==0 ? 8 : 4; tableB=recipeStyle==0 ? 1 : 11; }
            if(categoryHint==2 || categoryHint==7) { tableA=recipeStyle==2 ? 5 : 1; tableB=recipeStyle==2 ? 6 : 10; }
        }
        // Morph LFO: slower for pads/strings, faster for stabs/leads.
        const float morphRateMax = (categoryHint == 2 || categoryHint == 7) ? 0.15f
                                : (categoryHint == 4 || categoryHint == 1) ? 0.50f
                                                                           : 0.30f;
        morphLfoActive = true;
        morphLfoRate   = 0.02f + r.nextFloat() * morphRateMax;
        morphLfoPhase  = phaseRng.nextFloat();
        centre         = 0.2f + r.nextFloat() * 0.6f;  // keep some of both tables audible

        // Vibrato tamer than before, category-flavored.
        vibratoDepth = (categoryHint == 0 || categoryHint == 4) ? 15.0f
                     : (30.0f + r.nextFloat() * 40.0f);
        vibratoRate  = 4.0f + r.nextFloat() * 2.5f;
        vibratoPhase = 0.0f;

        // Voice count + detune per category (research §8 table, cents capped at 50).
        int   vMin, vMax;    float detMin, detMax;
        switch (categoryHint)
        {
            case 0: vMin = 1; vMax = 3; detMin = 0.0f;  detMax = 10.0f; break;  // Bass
            case 1: vMin = 3; vMax = 7; detMin = 10.0f; detMax = 30.0f; break;  // Lead
            case 2: vMin = 5; vMax = 5; detMin = 6.0f; detMax = 15.0f; break;  // Pad
            case 4: vMin = 2; vMax = 5; detMin = 10.0f; detMax = 25.0f; break;  // Stab
            case 5: vMin = 1; vMax = 3; detMin = 0.0f;  detMax = 15.0f; break;  // Pluck
            case 6: vMin = 1; vMax = 2; detMin = 0.0f;  detMax = 10.0f; break;  // Keys
            case 7: vMin = 4; vMax = 7; detMin = 10.0f; detMax = 30.0f; break;  // Strings
            default: vMin = 3; vMax = 5; detMin = 10.0f; detMax = 25.0f; break;
        }
        activeVoices = juce::jlimit (1, MAX_VOICES, vMin + r.nextInt (vMax - vMin + 1));
        // Keep the central oscillator in tune. Even spreads could hollow out a lead in mono.
        if (categoryHint == 1 || categoryHint == 7 || categoryHint == 5)
            activeVoices |= 1;
        const float detuneSpread = detMin + r.nextFloat() * (detMax - detMin);

        float gainSum = 0.0f;
        for (int v = 0; v < activeVoices; ++v)
        {
            const float norm = (activeVoices > 1)
                ? (v - (activeVoices - 1) * 0.5f) / ((activeVoices - 1) * 0.5f)
                : 0.0f;
            voices[v].phase  = phaseRng.nextFloat() * TABLE_SIZE;
            voices[v].detune = norm * detuneSpread;
            voices[v].pan    = norm;
            const float centerWeight = std::cos (norm * juce::MathConstants<float>::halfPi);
            voiceGains[v] = (pad || categoryHint==1 || categoryHint==7) && std::abs(norm)<.01f ? 1.65f : 0.5f + 0.5f * centerWeight;
            gainSum += voiceGains[v];
        }
        if (gainSum > 0.0f)
            for (int v = 0; v < activeVoices; ++v)
                voiceGains[v] /= gainSum;

        recomputeVoiceCoefficients();

        // Category cutoff window (research §8) — never cross into wrong territory.
        float cutMin, cutMax;
        switch (categoryHint)
        {
            case 0: cutMin =  80.0f; cutMax =  600.0f; break;  // Bass
            case 1: cutMin = 1500.0f; cutMax = 4000.0f; break; // Lead
            case 2: cutMin = 1100.0f; cutMax = 3900.0f; break;// Pad
            case 4: cutMin = 1000.0f; cutMax = 4500.0f; break; // Stab
            case 5: cutMin =  500.0f; cutMax = 3500.0f; break; // Pluck
            case 6: cutMin =  800.0f; cutMax = 5000.0f; break; // Keys
            case 7: cutMin =  600.0f; cutMax = 4500.0f; break; // Strings
            default: cutMin = 500.0f; cutMax = 3500.0f; break;
        }
        baseCutoffHz = cutMin + r.nextFloat() * (cutMax - cutMin);
        filter.setCutoffFrequency (baseCutoffHz);

        // Resonance cap 0.7; tighter for pads/strings.
        const float resoMax = (categoryHint == 2 || categoryHint == 7) ? 0.35f : 0.7f;
        filter.setResonance (.52f + r.nextFloat() * resoMax * .55f);

        // Blend some dry body under band-pass patches, especially in the low register.
        useBandpass = recipeStyle<0 && (categoryHint == 1 || categoryHint == 4) && (r.nextFloat() < 0.3f);
        filter.setType (useBandpass ? juce::dsp::StateVariableTPTFilterType::bandpass
                                    : juce::dsp::StateVariableTPTFilterType::lowpass);

        // ADSR per category.
        juce::ADSR::Parameters p;
        switch (categoryHint)
        {
            case 0: // Bass
                p.attack  = 0.001f + r.nextFloat() * 0.01f;
                p.decay   = 0.10f  + r.nextFloat() * 0.4f;
                p.sustain = 0.5f   + r.nextFloat() * 0.3f;
                p.release = 0.1f   + r.nextFloat() * 0.3f;
                break;
            case 1: // Lead
                p.attack  = 0.001f + r.nextFloat() * 0.03f;
                p.decay   = 0.2f   + r.nextFloat() * 0.8f;
                p.sustain = 0.6f   + r.nextFloat() * 0.4f;
                p.release = 0.05f  + r.nextFloat() * 0.3f;
                break;
            case 2: // Pad
                p.attack  = 0.3f   + r.nextFloat() * 1.7f;
                p.decay   = 0.5f   + r.nextFloat() * 4.0f;
                p.sustain = 0.7f   + r.nextFloat() * 0.3f;
                p.release = 1.0f   + r.nextFloat() * 3.0f;
                break;
            case 4: // Stab
                p.attack  = 0.001f + r.nextFloat() * 0.005f;
                p.decay   = 0.15f  + r.nextFloat() * 0.35f;
                p.sustain = 0.0f   + r.nextFloat() * 0.25f;
                p.release = 0.1f   + r.nextFloat() * 0.3f;
                break;
            case 5: // Pluck
                p.attack  = 0.001f + r.nextFloat() * 0.02f;
                p.decay   = 0.2f   + r.nextFloat() * 0.6f;
                p.sustain = 0.0f   + r.nextFloat() * 0.15f;
                p.release = 0.1f   + r.nextFloat() * 0.4f;
                break;
            case 6: // Keys
                p.attack  = 0.005f + r.nextFloat() * 0.035f;
                p.decay   = 0.5f   + r.nextFloat() * 3.5f;
                p.sustain = 0.0f   + r.nextFloat() * 0.4f;
                p.release = 0.2f   + r.nextFloat() * 0.6f;
                break;
            case 7: // Strings
                p.attack  = 0.05f  + r.nextFloat() * 0.35f;
                p.decay   = 0.2f   + r.nextFloat() * 1.3f;
                p.sustain = 0.7f   + r.nextFloat() * 0.3f;
                p.release = 0.4f   + r.nextFloat() * 1.1f;
                break;
            default:
                p.attack  = 0.01f  + r.nextFloat() * 0.1f;
                p.decay   = 0.1f   + r.nextFloat() * 0.8f;
                p.sustain = 0.5f   + r.nextFloat() * 0.5f;
                p.release = 0.1f   + r.nextFloat() * 0.5f;
                break;
        }
        if(recipeStyle>=0 && categoryHint==5)
        {
            p.decay=.235f + .265f*recipeStyle + .09f*r.nextFloat();
            p.sustain=.02f + .038f*recipeStyle;
        }
        adsr.setParameters (p);
        adsrParams = p;

        // Analog drift — tame for accents, 1 cent max.
        drift.setParams ((categoryHint == 2 || categoryHint == 7) ? 1.0f : 0.5f,
                         0.25f + r.nextFloat() * 0.45f);
        const float curve = (categoryHint == 2 || categoryHint == 7) ? (1.1f + r.nextFloat() * 0.3f)
                          : (categoryHint == 4 || categoryHint == 5) ? (0.55f + r.nextFloat() * 0.2f)
                                                                     : (0.8f + r.nextFloat() * 0.3f);
        adsr.setCurve (curve);
    }

    void setAttackRelease (float atkSec, float relSec) override
    {
        adsrParams.attack  = juce::jmax (0.003f, atkSec);
        adsrParams.release = juce::jmax (0.003f, relSec);
        adsr.setParameters (adsrParams);
    }

    float getAttack()  const override { return adsrParams.attack; }
    float getRelease() const override { return adsrParams.release; }

    void setParameter (int index, float value) override {}
    void setBPM (double bpm, bool sync) override {}

    void setDetuneScale (float scale) override
    {
        userDetuneScale = juce::jlimit (0.0f, 4.0f, scale);
        recomputeVoiceCoefficients();
    }

    void setUnisonSpread (float spreadCents) override
    {
        unisonSpreadCents = juce::jlimit (0.0f, 60.0f, spreadCents);
        recomputeVoiceCoefficients();
    }

    void noteOn (int midiNoteNumber, float velocity) override
    {
        age=0;
        velNorm    = juce::jlimit (0.0f, 1.0f, velocity / 127.0f);
        baseFreqHz = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
        filter.setCutoffFrequency (juce::jlimit (20.0f, 20000.0f, baseCutoffHz + 1200.0f * velNorm));
        adsr.noteOn();
    }

    void noteOff (float velocity) override
    {
        adsr.noteOff();
    }

    bool isSilent() const override { return !adsr.isActive(); }

private:
    void recomputeVoiceCoefficients()
    {
        const float halfPi   = juce::MathConstants<float>::halfPi;
        const float midpoint = (activeVoices - 1) * 0.5f;
        const float halfSpread = unisonSpreadCents * 0.5f;
        for (int v = 0; v < activeVoices; ++v)
        {
            const float norm         = (activeVoices > 1) ? (v - midpoint) / midpoint : 0.0f;
            const float unisonOffset = norm * halfSpread;
            detuneMult[v]   = std::exp2f ((voices[v].detune * userDetuneScale + unisonOffset) / 1200.0f);
            const float ang = (voices[v].pan + 1.0f) * 0.25f * halfPi * 2.0f;
            leftGain[v]     = std::cos (ang) * voiceGains[v];
            rightGain[v]    = std::sin (ang) * voiceGains[v];
        }
    }

    int selectMipLevel (float freq) const noexcept
    {
        if (freq <= 0.0f) return 0;
        // k ≥ log2(2·f·H_BASE / sr)
        const float ratio = 2.0f * freq * (float) H_BASE / (float) currentSampleRate;
        if (ratio <= 1.0f) return 0;
        const int k = (int) std::ceil (std::log2 (ratio));
        return juce::jlimit (0, NUM_MIPS - 1, k);
    }

    // =========================================================================
    //  Wavetable generation — additive, mipmapped
    // =========================================================================
    template <typename AmpFunc>
    static void fillTable (int idx, AmpFunc ampFunc)
    {
        for (int level = 0; level < NUM_MIPS; ++level)
        {
            const int maxH = juce::jmax (1, H_BASE >> level);
            auto& tbl = tables[idx][level];
            tbl.fill (0.0f);

            for (int n = 1; n <= maxH; ++n)
            {
                const float amp = ampFunc (n);
                if (std::abs (amp) < 1e-7f) continue;

                for (int i = 0; i < TABLE_SIZE; ++i)
                {
                    const float ph = juce::MathConstants<float>::twoPi * n * i / TABLE_SIZE;
                    tbl[i] += amp * std::sin (ph);
                }
            }

            float peak = 0.0f;
            for (float s : tbl) peak = std::max (peak, std::abs (s));
            if (peak > 1e-7f)
                for (float& s : tbl) s /= peak;
        }
    }

    static void generateAllTablesStatic()
    {
        // 0 — Pure sawtooth
        fillTable (0, [](int n) { return 1.0f / n; });

        // 1 — Soft saw
        fillTable (1, [](int n) { return std::pow (0.82f, n - 1) / n; });

        // 2 — Classic square
        fillTable (2, [](int n) { return (n % 2 == 1) ? 1.0f / n : 0.0f; });

        // 3 — Soft square
        fillTable (3, [](int n) {
            return (n % 2 == 1) ? std::pow (0.78f, n - 1) / n : 0.0f;
        });

        // 4 — Triangle
        fillTable (4, [](int n) -> float {
            if (n % 2 == 0) return 0.0f;
            const float sign = ((n / 2) % 2 == 0) ? 1.0f : -1.0f;
            return sign / (float) (n * n);
        });

        // 5 — Vowel "Ah"
        fillTable (5, [](int n) -> float {
            const float amps[] = { 1.0f, 0.75f, 0.55f, 0.20f, 0.10f };
            if (n <= 5) return amps[n - 1];
            return std::pow (0.55f, n - 5) * 0.08f;
        });

        // 6 — Vowel "Ee"
        fillTable (6, [](int n) -> float {
            if (n <= 3) return 0.25f / n;
            if (n <= 7) return 0.9f  / n;
            return std::pow (0.50f, n - 7) * 0.12f;
        });

        // 7 — Hard-sync approximation
        fillTable (7, [](int n) -> float {
            if (n == 1) return 0.6f;
            return std::pow (0.76f, n - 2) / n;
        });

        // 8 — Pulse 25%
        fillTable (8, [](int n) -> float {
            constexpr float D  = 0.25f;
            constexpr float PI = 3.14159265f;
            return (2.0f / (PI * n)) * std::sin (n * PI * D);
        });

        // 9 — Pulse 12.5%
        fillTable (9, [](int n) -> float {
            constexpr float D  = 0.125f;
            constexpr float PI = 3.14159265f;
            return (2.0f / (PI * n)) * std::sin (n * PI * D);
        });

        // 10 — Hollow / Clarinet
        fillTable (10, [](int n) -> float {
            if (n % 2 == 0) return 0.04f / n;
            return std::pow (0.72f, (n - 1) / 2) / n;
        });

        // 11 — Metallic / Bell
        fillTable (11, [](int n) -> float {
            constexpr float bell[] = { 0.9f, 0.55f, 0.08f, 0.50f, 0.30f,
                                       0.04f, 0.22f, 0.15f, 0.04f, 0.12f };
            if (n <= 10) return bell[n - 1];
            return std::pow (0.50f, n - 10) * 0.04f;
        });

        // 12 — Bright
        fillTable (12, [](int n) -> float {
            if (n == 1) return 0.18f;
            if (n <= 2) return 0.35f / n;
            if (n <= 8) return 0.85f / n;
            return std::pow (0.68f, n - 8) * 0.10f;
        });

        // 13 — Sub-heavy
        fillTable (13, [](int n) -> float {
            if (n == 1) return 0.9f;
            if (n == 2) return 0.75f;
            return std::pow (0.52f, n - 2) / n;
        });
    }

    // =========================================================================
    // 4-point Hermite interpolation. Kills the mid/high-frequency distortion
    // that linear interp smears into the output — especially audible on tables
    // whose peaks don't fall on sample boundaries (e.g. Bell, pulse waves).
    static float hermite4 (const std::array<float, TABLE_SIZE>& tbl, float phase) noexcept
    {
        const int   mask = TABLE_SIZE - 1;
        const int   i1   = (int) phase & mask;
        const int   i0   = (i1 - 1) & mask;
        const int   i2   = (i1 + 1) & mask;
        const int   i3   = (i1 + 2) & mask;
        const float t    = phase - (int) phase;

        const float y0 = tbl[i0], y1 = tbl[i1], y2 = tbl[i2], y3 = tbl[i3];
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    // =========================================================================
    double currentSampleRate = 44100.0;
    float  velNorm       = 1.0f;
    float  baseCutoffHz  = 2000.0f;

    // [table][mipLevel][sample]. Shared across all instances.
    inline static std::array<std::array<std::array<float, TABLE_SIZE>, NUM_MIPS>, NUM_TABLES> tables {};
    inline static std::once_flag tablesInitFlag;

    // Morph
    int   tableA = 0,     tableB = 1;
    float centre=.5f,age=0;
    bool pad=false, useBandpass=false;
    juce::AudioBuffer<float> body;
    float morphPos = 0.5f;
    bool  morphLfoActive = true;
    float morphLfoPhase  = 0.0f;
    float morphLfoRate   = 0.1f;

    // Vibrato
    float vibratoPhase = 0.0f;
    float vibratoRate  = 5.5f;
    float vibratoDepth = 6.0f;

    // Unison
    struct Voice { float phase = 0.0f; float detune = 0.0f; float pan = 0.0f; };
    std::array<Voice, MAX_VOICES>  voices;
    std::array<float, MAX_VOICES>  voiceGains = { 1.f/7,1.f/7,1.f/7,1.f/7,1.f/7,1.f/7,1.f/7 };
    std::array<float, MAX_VOICES>  detuneMult  = { 1,1,1,1,1,1,1 };
    std::array<float, MAX_VOICES>  leftGain    = { 0,0,0,0,0,0,0 };
    std::array<float, MAX_VOICES>  rightGain   = { 0,0,0,0,0,0,0 };
    int   activeVoices     = 5;
    float userDetuneScale  = 1.0f;
    float unisonSpreadCents = 0.0f;

    float baseFreqHz = 440.0f;

    juce::dsp::StateVariableTPTFilter<float> filter;
    ExpoADSR adsr;
    juce::ADSR::Parameters adsrParams;
    AnalogDrift drift;

    juce::AudioBuffer<float> tempBuf;
};
