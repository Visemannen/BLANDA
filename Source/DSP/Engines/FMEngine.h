#pragma once

#include "../EngineBase.h"
#include "../Modulation/AnalogDrift.h"
#include "../Modulation/ExpoADSR.h"
#include <array>
#include <cstdint>
#include <vector>

/**
 * Six operators in three parallel pairs, with independent envelopes
 * and feedback on the fundamental.
 * categoryHint values:
 *   0=Bass  1=Lead  2=Pad  4=Stab  5=Pluck  6=Keys  7=Strings
 */
class FMEngine : public EngineBase
{
public:
    static constexpr int NUM_OPS  = 6;

    FMEngine()
    {
        envelopes.resize (NUM_OPS);
        envParams.resize (NUM_OPS);
    }

    void prepare (double sampleRate, int samplesPerBlock) override
    {
        for (auto& env : envelopes) env.setSampleRate (sampleRate);
        currentSampleRate = sampleRate;
        drift.prepare (sampleRate, 43);
        spread.reset(sampleRate,.018);
    }

    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override
    {
        if (isSilent()) return;

        const float twoPi  = juce::MathConstants<float>::twoPi;
        const float invSR  = 1.0f / static_cast<float> (currentSampleRate);

        const float hz = baseFreq * pitchBendMult;
        const float safe = juce::jlimit(.06f,1.f, float(currentSampleRate)*.012f/hz);
        const float motion = std::sin(sweepPhase) * (.17f*colour.move + .10f*colour.chaos);
        sweepPhase += twoPi * (sync ? bpm/480.f : .13f+.55f*colour.move) * numSamples * invSR;
        if (sweepPhase >= twoPi) sweepPhase -= twoPi;
        const float depth = (.62f+.26f*colour.bright+.22f*colour.texture) * safe * (1.f+motion);
        // Share the modulator tree between a central carrier and a pair
        // of slightly detuned carriers. Zero Unison returns exactly to mono.
        spread.setTargetValue(colour.unison);
        const float driftMult = std::exp2f (drift.tickCents (numSamples) / 1200.0f);

        // Pitch bend and drift are block-rate. Only wheel vibrato needs
        // new phase steps and band limits on every sample.
        float steps[NUM_OPS], rolloff[NUM_OPS];
        auto tune=[&](float pitch){
            for(int i=0;i<NUM_OPS;++i)
            {
                const float freq=baseFreq*ratios[i]*pitch;
                steps[i]=twoPi*freq*invSR;
                rolloff[i]=juce::jlimit(0.f,1.f,(.47f-freq*invSR)*12);
            }
        };
        tune(pitchBendMult*driftMult);
        for (int s = 0; s < numSamples; ++s)
        {
            if (modWheel > 0.001f)
            {
                modLFOPhase += twoPi * 5.5f * invSR;
                if (modLFOPhase >= twoPi) modLFOPhase -= twoPi;
            }
            const float vibratoMult = (modWheel > 0.001f)
                ? std::exp2f (std::sin (modLFOPhase) * modWheel * 0.042f)
                : 1.0f;
            if (modWheel > 0.001f) tune(pitchBendMult * vibratoMult * driftMult);

            std::array<float, NUM_OPS> opOut {};
            const float width = spread.getNextValue();
            float left = 0, right = 0;

            // Evaluate highest-indexed op first so lower ops can read its output.
            for (int i = NUM_OPS - 1; i >= 0; --i)
            {
                const float envVal = envelopes[i].getNextSample();

                // Operators 3..5 have already been evaluated for this sample.
                const float modSum = i < 3 ? opOut[i+3] : 0.f;

                // Op0 self-feedback: additive phase term, *not* scaled by
                // modulationIndex. DX7-style normalisation caps influence at
                // ~π/2 even at full feedback.
                const float fbPhase = (i == 0 && op1Feedback > 0.0f)
                    ? safe * op1Feedback * juce::MathConstants<float>::halfPi * 0.5f * (fbPrev1 + fbPrev2)
                    : 0.0f;

                const float phase = phases[i] + fbPhase + modSum * modulationIndex[i] * velModScale * depth;
                const float sample = std::sin(phase);
                const float step = steps[i];
                phases[i] += step;
                while (phases[i] >= twoPi) phases[i] -= twoPi;
                const float level = envVal * outputLevels[i] * rolloff[i];
                opOut[i] = sample * level;
                if (i<3)
                {
                    offsets[i] += step * (.0007f + .0048f * width) * (1.f + .055f*i);
                    if (offsets[i] >= twoPi) offsets[i] -= twoPi;
                    const float mix = .43f * width;
                    const float core = opOut[i] * (1.f - .60f * mix);
                    left += core + mix * level * std::sin(phase - offsets[i]);
                    right += core + mix * level * std::sin(phase + offsets[i]);
                }

                if (i == 0)
                {
                    fbPrev2 = fbPrev1;
                    fbPrev1 = sample;
                }
            }

            const float gain = velNorm * carrierScale;
            buffer.addSample(0,startSample+s,left*gain);
            if (buffer.getNumChannels()>1) buffer.addSample(1,startSample+s,right*gain);
        }
    }

    void randomize (blanda::Seed seed, int categoryHint = 0) override
    {
        juce::Random r (seed);
        drift.prepare(currentSampleRate,blanda::engineStream(seed,voiceIndex+1));
        for(auto& env:envelopes) env.reset();
        modLFOPhase=0;
        sweepPhase=0;
        offsets.fill(0);
        spread.setCurrentAndTargetValue(0);

        // Original paired carriers. A long fundamental, a second partial
        // and a short velocity-sensitive tine each have a separate envelope.
        const int shape = recipeStyle<0 ? r.nextInt(3) : recipeStyle;
        const bool piano=categoryHint==6, strike=categoryHint==4 || categoryHint==5;
        const float body=piano ? 1.62f : strike ? .35f : .68f;
        const float hold=piano ? .18f : strike ? .012f : .82f;
        const float edge=piano ? .12f : strike ? .086f : .39f;
        struct Operator { float ratio,outputLevel,attackSec,decaySec,sustain,releaseSec; };
        const Operator ops[]{
            {1,.94f,.008f,body,hold,.47f},
            {shape==1 || (categoryHint==1 && shape==2) ? 2.f : 1.f,.31f+.12f*shape,.006f,body*.49f,piano||strike ? .08f : .56f,.31f},
            {shape==0 ? 3.f : 4.f,.13f+.062f*shape,.005f,edge,.035f,.09f},
            {shape==0 ? 1.f : categoryHint==1 && shape==2 ? 3.f : 2.f,.20f+.115f*shape,.006f,edge*2,piano||strike ? .04f : .43f,.18f},
            {shape==1 ? 7.f : 3.f,.47f,.005f,edge,.04f,.13f},
            {shape==2 ? 5.f : 2.f,.38f,.005f,edge*.7f,.01f,.095f}
        };

        // --- 2. Category-specific "FM depth" ceiling (radians at envelope peak) ---
        float modIdxScale;  // multiplier on per-op outputLevel to derive phase-mod depth
        switch (categoryHint)
        {
            case 0:  modIdxScale = 3.1f; break;  // Bass: punchy, moderate FM
            case 1:  modIdxScale = 3.8f; break;  // Lead: bright
            case 2:  modIdxScale = 1.8f; break;  // Pad: soft, preserved harmonics
            case 4:  modIdxScale = 3.5f; break;  // Stab: aggressive attack
            case 5:  modIdxScale = 3.5f; break;  // Pluck: bell-like
            case 6:  modIdxScale = 2.5f; break;  // Keys: e-piano warmth
            case 7:  modIdxScale = 2.0f; break;  // Strings: soft ensemble
            default: modIdxScale = 2.8f; break;
        }

        // --- 3. Apply anchor + gaussian perturbation ---
        // Box-Muller for gaussian noise ~ N(0,1)
        auto gauss = [&r]() {
            const float u1 = juce::jmax (1e-7f, r.nextFloat());
            const float u2 = r.nextFloat();
            return std::sqrt (-2.0f * std::log (u1)) * std::cos (juce::MathConstants<float>::twoPi * u2);
        };

        // Constrain feedback on the fundamental.
        // Keep perturbation small and clamp tight.
        op1Feedback = juce::jlimit (0.0f, 0.4f, (.035f + .046f*shape) + gauss() * 0.04f);

        carrierScale = 1.0f / std::pow(3.f,.81f);
        // Balance the sustained paired-carrier lead against the SUB core.
        if (categoryHint==1) carrierScale*=1.44f;
        // Allowed ratio grid — snap to musical ratios with 90% probability.
        static constexpr float ratioGrid[] = {
            0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 10.0f, 12.0f
        };

        for (int i = 0; i < NUM_OPS; ++i)
        {
            const auto& aop = ops[i];

            // Ratio: snap to nearest grid 90% of the time, else ±5% detune from anchor.
            float ratio = aop.ratio;
            if (r.nextFloat() < 0.9f)
            {
                float best = ratioGrid[0];
                float bestDist = std::abs (ratio - best);
                for (float g : ratioGrid)
                {
                    const float d = std::abs (ratio - g);
                    if (d < bestDist) { best = g; bestDist = d; }
                }
                ratio = best;
                if (r.nextFloat() < 0.3f)  // occasional slight detune for beating
                    ratio *= (1.0f + gauss() * 0.001f);
            }
            else
            {
                ratio *= juce::jlimit (0.85f, 1.15f, 1.0f + gauss() * (categoryHint==5?.027f:.0025f));
            }
            ratios[i] = i==0 ? 1.f : juce::jlimit (0.5f, 16.0f, ratio);

            // Output level — perturb ±10% around anchor.
            outputLevels[i] = juce::jlimit (0.05f, 1.0f,
                aop.outputLevel * (1.0f + gauss() * 0.10f));

            // Modulation index — derived from output level so the "louder" ops
            // push more FM depth. Hard cap well below DX7 ceiling so random
            // combinations of algorithm + feedback stay musical, not noisy.
            modulationIndex[i] = juce::jlimit (0.2f, 3.5f,
                outputLevels[i] * modIdxScale);

            // Envelope — perturb ±20% around anchor, then clamp to category window.
            // 5 ms attack floor avoids click/pop at note-on.
            juce::ADSR::Parameters p;
            p.attack  = juce::jlimit (0.005f, 6.0f, aop.attackSec  * std::exp (gauss() * 0.20f));
            p.decay   = juce::jlimit (0.02f,  6.0f, aop.decaySec   * std::exp (gauss() * 0.20f));
            p.sustain = juce::jlimit (0.0f,   1.0f, aop.sustain    + gauss() * 0.10f);
            p.release = juce::jlimit (0.02f,  5.0f, aop.releaseSec * std::exp (gauss() * 0.20f));

            // Per-category envelope discipline
            switch (categoryHint)
            {
                case 0: case 4: case 5:  // punchy: cap attack & release
                    p.attack  = juce::jmin (p.attack, 0.05f);
                    p.release = juce::jmin (p.release, 1.2f);
                    break;
                case 2: case 7:  // slow: floor attack & release
                    p.attack  = juce::jmax (p.attack, 0.1f);
                    p.release = juce::jmax (p.release, 0.8f);
                    break;
                default: break;
            }
            original[i]=p;
            envelopes[i].setParameters (p);
            envParams[i] = p;
        }

        for (auto& ph : phases) ph = 0.0f;
        fbPrev1 = fbPrev2 = 0.0f;

        // Analog drift — tiny, category-flavored.
        const float driftCents = (categoryHint == 7 || categoryHint == 2) ? 1.0f : 0.5f;
        drift.setParams (driftCents, 0.25f + r.nextFloat() * 0.45f);
    }

    void setAttackRelease (float atkSec, float relSec) override
    {
        for (int i = 0; i < (int) envelopes.size(); ++i)
        {
            envParams[i].attack  = juce::jlimit (.003f,4.f, atkSec*juce::jlimit(.35f,4.f,original[i].attack/original[0].attack));
            envParams[i].release = juce::jlimit (.003f,5.f, relSec*juce::jlimit(.35f,2.f,original[i].release/original[0].release));
            envelopes[i].setParameters (envParams[i]);
        }
    }

    float getAttack()  const override { return envParams.empty() ? 0.1f : envParams[0].attack; }
    float getRelease() const override { return envParams.empty() ? 0.5f : envParams[0].release; }

    void setParameter (int index, float value) override {}
    void setBPM (double tempo, bool lock) override { bpm=float(tempo); sync=lock; }

    void noteOn (int midiNoteNumber, float velocity) override
    {
        velNorm     = juce::jlimit (0.0f, 1.0f, velocity / 127.0f);
        velModScale = 0.5f + velNorm * 0.5f;
        baseFreq    = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
        fbPrev1 = fbPrev2 = 0.0f;
        offsets.fill(0);
        for (auto& env : envelopes) env.noteOn();
    }

    void noteOff (float velocity) override
    {
        for (auto& env : envelopes) env.noteOff();
    }

    bool isSilent() const override { for(int i=0;i<3;++i)
        if(envelopes[i].isActive()) return false;
        return true; }

private:
    double currentSampleRate = 44100.0;
    float  baseFreq    = 440.0f;
    float  velNorm     = 1.0f;
    float  velModScale = 1.0f;

    std::vector<juce::ADSR>             envelopes;
    std::vector<juce::ADSR::Parameters> envParams;

    std::array<juce::ADSR::Parameters,NUM_OPS> original;
    float modLFOPhase  = 0.0f, sweepPhase = 0.f, bpm = 120.f;
    bool sync = false;
    juce::SmoothedValue<float> spread;
    std::array<float,NUM_OPS> offsets{};

    std::array<float, NUM_OPS> ratios          = { 1, 1, 1, 1, 1, 1 };
    std::array<float, NUM_OPS> modulationIndex = { 0, 0, 0, 0, 0, 0 };
    std::array<float, NUM_OPS> outputLevels    = { 0.75f, 0.2f, 0.1f, 0, 0, 0 };
    std::array<float, NUM_OPS> phases          = { 0, 0, 0, 0, 0, 0 };

    float op1Feedback = 0.0f;
    float fbPrev1 = 0.0f, fbPrev2 = 0.0f;
    float carrierScale = 1.0f;

    AnalogDrift drift;
};
