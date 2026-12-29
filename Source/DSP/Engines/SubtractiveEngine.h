#pragma once
#include "../EngineBase.h"
#include "../PolyBlepOscillator.h"
#include "../Modulation/AnalogDrift.h"
#include "../Modulation/ExpoADSR.h"

// A phase-stable centre, moving satellite oscillators and a dedicated
// brightness contour. Director calls process in slices of at most 64 samples.
class SubtractiveEngine final : public EngineBase
{
    using WF = PolyBlepOscillator::Waveform;
    static constexpr float tau = juce::MathConstants<float>::twoPi;
    std::array<PolyBlepOscillator, 5> osc;
    std::array<AnalogDrift, 5> drift;
    std::array<PolyBlepOscillator,2> upper;
    juce::SmoothedValue<float> upperMix;
    juce::dsp::LadderFilter<float> filter;
    ExpoADSR env;
    juce::ADSR::Parameters shape;
    double sr = 48000;
    float hz = 220, velocity = 1, subPhase = 0, age = 0, phase = 0, rate = .3f, sub = 0;
    float cutoff = 1, sweep = 1, decay = 1, width = 0, spread = 0, level = 1;
    int count = 3;
    bool bass = false, pad = false, fresh = true, sync = false;
    float tempo = 120;

  public:
    void prepare(double sampleRate, int size) override
    {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec{sr, (juce::uint32)size, 2};
        for (auto &o : osc)
            o.prepare(spec);
        upperMix.reset(sr, .014);
        for (auto& o : upper)
            o.prepare(spec);
        filter.prepare(spec);
        env.setSampleRate(sr);
    }
    void randomize(blanda::Seed seed, int h) override
    {
        bass = h == 0;
        pad = h == 2 || h == 7;
        juce::Random r(seed);
        auto pick = [&](float a, float b) { return a + (b - a) * r.nextFloat(); };
        const bool saw = recipeStyle>=0 && h==1 ? recipeStyle!=2 : r.nextFloat() < (h == 4 ? .5f : bass ? .65f : .70f);
        const WF main = saw ? WF::Saw : (pad || h == 6 ? WF::Triangle : WF::Square);
        count = bass ? 3 : (pad || h == 1 ? 5 : 3);
        width = bass ? 0 : pad ? .84f : .62f;
        spread = pad ? pick(5, 13) : pick(2, 9);
        sub = bass ? pick(.21f, .42f) : (h == 1 ? pick(.015f, .104f) : 0);
        cutoff = bass ? pick(125, 480) : pad ? pick(670, 2450) : pick(770, 3100);
        sweep = bass ? pick(1.35f, 3.8f) : pad ? pick(.35f, 1.25f) : pick(.65f, 2.4f);
        decay = bass ? pick(.065f, .32f) : pad ? pick(.55f, 1.6f) : pick(.13f, .61f);
        rate = pad ? pick(.045f, .17f) : pick(.19f, .81f);
        phase = pick(0, tau) + voiceIndex * 1.35f;
        if (recipeStyle>=0)
        {
            if (h==1) { spread=recipeStyle==1 ? pick(8,12) : pick(1,4); cutoff=pick(1300,2800); }
            if (h==1 || h==0 || h==4) { decay=.08f+.14f*recipeStyle; sweep=pick(.82f,1.42f)+.51f*recipeStyle; }
            if (h==5) { cutoff=pick(740,1450); sweep=2.1f; decay=.09f; }
        }
        level = main == WF::Square ? .67f : 1.f;
        const bool mixed = r.nextBool();
        for (int i = 0; i < count; ++i)
        {
            osc[i].setWaveform(i > 2 && mixed ? WF::Saw : main);
            osc[i].reset(i == 0 || main == WF::Triangle ? 0 : pick(0, 1));
            drift[i].prepare(sr, blanda::engineStream(seed, voiceIndex * 8 + i));
            drift[i].setParams(i == 0 ? .24f : pad ? 3.5f : 1.75f, pick(.16f, .48f));
        }
        upperMix.setCurrentAndTargetValue(0);
        for (int j=0; j<2; ++j)
        {
            upper[j].setWaveform(bass ? WF::Sine : mixed ? WF::Square : WF::Saw);
            upper[j].reset(j ? .31f : .07f);
        }
        using Mode = juce::dsp::LadderFilter<float>::Mode;
        filter.setMode(pad || h == 6 ? Mode::LPF12 : Mode::LPF24);
        filter.setResonance(pick(.08f, pad ? .22f : bass ? .32f : .39f));
        filter.setDrive(bass ? 1.48f : 1.19f);
        filter.reset();
        shape = {.008f, pick(.17f, .67f), pick(.60f, .84f), .28f};
        if (pad)
            shape = {.72f, 1.4f, .83f, 1.9f};
        if (h == 4 || h == 5)
            shape = {.004f, pick(.12f, .36f), 0, .19f};
        if (h == 6)
            shape = {.008f, pick(.32f, .92f), .26f, .57f};
        if (recipeStyle>=0 && (h==4 || h==5))
            shape.decay=(.195f+.133f*recipeStyle)*pick(.89f,1.11f);
        env.reset();
        env.setParameters(shape);
        env.setCurve(pad ? 1.25f : .84f);
        subPhase = 0;
    }
    void setAttackRelease(float a, float b) override
    {
        shape.attack = a;
        shape.release = b;
        env.setParameters(shape);
    }
    void noteOn(int key, float v) override
    {
        hz = float(juce::MidiMessage::getMidiNoteInHertz(key));
        velocity = v / 127.f;
        age = 0;
        // Multiple MIDI notes can steal the same mono voice at one sample.
        // Keep the pending filter reset until the first block actually runs.
        fresh = fresh || !env.isActive();
        if (bass && fresh)
        {
            osc[0].reset();
            subPhase = 0;
        }
        env.noteOn();
    }
    void noteOff(float) override { env.noteOff(); }
    bool isSilent() const override { return !env.isActive(); }
    void setParameter(int, float) override {}
    void setBPM(double bpm, bool lock) override
    {
        tempo = float(bpm);
        sync = lock;
    }
    void process(juce::AudioBuffer<float> &out, int start, int n) override
    {
        if (isSilent())
            return;
        const float dt = float(n / sr);
        const float motion = colour.move + .45f * colour.chaos;
        const float wave = std::sin(phase);
        phase += tau * dt * (sync ? tempo / (pad ? 1920.f : 480.f) : rate * (1 + motion));
        if (phase > tau)
            phase -= tau;
        const float contour = pad ? 1 - std::exp(-age / decay) : std::exp(-age / decay);
        const float track = std::pow(hz / (bass ? 82.4f : 330.f), bass ? .68f : .50f);
        const float cut = cutoff * track *
                          std::exp2((velocity - .65f) * 1.6f + sweep * contour * (.45f + .75f * velocity) +
                                    colour.bright * 1.85f + wave * ((pad ? .28f : .045f) + motion * .62f) +
                                    colour.texture * .42f * contour);
        filter.setCutoffFrequencyHz(juce::jlimit(38.f, float(sr * .44), cut));
        if (fresh)
        {
            filter.reset();
            fresh = false;
        }
        const float pitch = hz * pitchBendMult *
                            std::exp2((std::sin(age * tau * 5.45f) * modWheel * 45 +
                                       (bass ? 36.f * std::exp(-age / .018f) : 0)) /
                                      1200.f);
        constexpr float offsets[]{0, -.52f, .47f, -1, 1};
        constexpr float weights[]{.50f, .18f, .18f, .15f, .15f};
        // Bass extra voices are blended above a stable mono core.
        for (int i = 0; i < count; ++i)
        {
            const float cents =
                offsets[i] * (bass ? 1.5f + colour.unison * 9.f : spread + colour.unison * (pad ? 12 : 15)) +
                drift[i].tickCents(n) * (1 + motion);
            osc[i].setFrequency(pitch * std::exp2(cents / 1200.f));
        }
        // The last part of Unison introduces a detuned octave pair rather
        // than loosening the fundamental any further.
        const float amount = std::max(0.f,colour.unison-.78f) / .22f;
        const float guard = juce::jlimit(0.f,1.f,(.22f - pitch/float(sr))*15.f);
        upperMix.setTargetValue(amount * guard * (bass ? .064f : .125f));
        const float delta = (bass ? .0012f : .0046f) * (1.f + .34f*wave);
        upper[0].setFrequency(2*pitch*(1-delta));
        upper[1].setFrequency(2*pitch*(1+delta));
        float *l = out.getWritePointer(0, start);
        float *r = out.getWritePointer(1, start);
        for (int j = 0; j < n; ++j)
        {
            float mid = 0, side = 0;
            for (int i = 0; i < count; ++i)
            {
                float x =
                    osc[i].tick() * (bass ? (i == 0 ? .76f : .12f * colour.unison) : weights[i]) * level;
                mid += x;
                side += x * offsets[i] * width;
            }
            const float oct = upperMix.getNextValue();
            if (oct > 0)
            {
                const float a=upper[0].tick(), b=upper[1].tick();
                mid += oct*(a+b);
                side += width*oct*(b-a);
            }
            // Keep very low notes in the audible register.
            const float ratio = bass && hz < 53.f ? 1.f : .5f;
            mid += (!bass || hz >= 53 || level < .9f ? 1.f : -1.f) * sub * std::sin(subPhase * tau);
            subPhase += float(hz * pitchBendMult * ratio / sr);
            if (subPhase >= 1)
                subPhase -= 1;
            l[j] = mid - side;
            r[j] = mid + side;
        }
        juce::dsp::AudioBlock<float> block(out.getArrayOfWritePointers(), 2, (size_t)start, (size_t)n);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        filter.process(ctx);
        env.applyEnvelopeToBuffer(out, start, n);
        out.applyGain(start, n, std::pow(velocity, .76f));
        age += dt;
    }
};
