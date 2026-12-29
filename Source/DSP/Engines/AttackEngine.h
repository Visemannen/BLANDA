#pragma once
#include "../EngineBase.h"

// Harmonic two-operator PM. Velocity excites the modulator, which decays
// faster than the carrier. The bass fundamental is left to the mono centre.
class AttackEngine final : public EngineBase
{
    juce::ADSR env;
    juce::ADSR::Parameters p;
    float sr = 48000, velocity = 1, hz = 220, phase = 0, excitation = 1, fall = 1, ratio = 1, index = 1;
    bool bass = false;

  public:
    void prepare(double rate, int) override
    {
        sr = float(rate);
        env.setSampleRate(rate);
    }
    void randomize(blanda::Seed seed, int hint) override
    {
        bass = hint == 0;
        juce::Random r(seed);
        ratio = 1.f + r.nextInt(bass ? 3 : 4);
        index = .42f + r.nextFloat() * (bass ? 1.12f : 1.55f);
        fall = std::exp(-1.f / (sr * (.045f + r.nextFloat() * .125f)));
        p = {.005f, (bass ? .12f : .22f) + r.nextFloat() * .26f, bass ? .025f : .09f, .12f};
        // The local PM voice must carry held notes as well as the initial hit.
        if (hint == 8)
        {
            p.sustain = .32f + .3f * r.nextFloat();
            p.decay = .12f + .38f * r.nextFloat();
        }
        env.reset();
        env.setParameters(p);
        phase = 0;
    }
    void setAttackRelease(float a, float b) override
    {
        p.attack = a;
        p.release = b;
        env.setParameters(p);
    }
    void setParameter(int, float) override {}
    void noteOn(int key, float v) override
    {
        hz = float(juce::MidiMessage::getMidiNoteInHertz(key));
        velocity = v / 127;
        if (!env.isActive())
            phase = 0;
        excitation = velocity;
        env.noteOn();
    }
    void noteOff(float) override { env.noteOff(); }
    bool isSilent() const override { return !env.isActive(); }
    void process(juce::AudioBuffer<float> &out, int start, int n) override
    {
        if (isSilent())
            return;
        constexpr float tau = juce::MathConstants<float>::twoPi;
        const float f = hz * pitchBendMult, carrier = bass ? 2.f : 1.f;
        const float edge = std::max(0.f, colour.texture - .72f) / .28f;
        const float depth = (index + 1.4f * colour.texture + .65f * colour.bright + colour.chaos) *
                            juce::jlimit(0.f, 1.f, (sr * .42f / f - carrier) / (ratio * 5));
        const float gain =
            velocity * (.64f + .40f * colour.texture) * juce::jlimit(0.f, 1.f, (sr * .46f / f - carrier) * 2);
        for (int i = 0; i < n; ++i)
        {
            float x = std::sin(phase * carrier + std::sin(phase * ratio) * excitation * depth) * gain *
                      env.getNextSample();
            out.addSample(0, start + i, x);
            out.addSample(1, start + i, x);
            phase += tau * f / sr;
            if (phase >= tau)
                phase -= tau;
            // High texture extends the harmonic transient without increasing its peak index.
            excitation *= fall + (1.f - fall) * (.52f * edge);
        }
    }
};
