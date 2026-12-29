#pragma once
#include "../EngineBase.h"
#include <cmath>

// Six oscillators plus six narrow bands of air. Exciting a damped complex
// resonator at each partial keeps the noisy component tuned to the keyboard.
class NoiseTextureEngine final : public EngineBase
{
    static constexpr float tau = juce::MathConstants<float>::twoPi;

    struct Profile
    {
        float ratios[6], levels[6], breath, bandwidth, speed;
    };
    static constexpr Profile shapes[blanda::StyleCount] {
        {{1,2,3,4,6,8},    {.88f,.30f,.14f,.22f,.13f,.10f}, .38f, 20, .17f},
        {{1,2,3,4,5,7},    {.64f,.52f,.35f,.31f,.23f,.16f}, .21f,  6, .32f},
        {{1,2,3,4,6,10},   {.73f,.12f,.22f,.57f,.36f,.25f}, .11f,  3, .24f},
        {{1,2,3,5,8,12},   {.71f,.55f,.39f,.42f,.31f,.21f}, .16f,  9, 1.24f},
        {{1,3,5,7,9,11},   {.78f,.51f,.31f,.22f,.16f,.12f}, .24f, 11, .38f}
    };
    struct Partial
    {
        float ratio, weight, pan, phase, speed, offset;
        float pole, injection, real, imag, gain;
    } part[6]{};
    juce::ADSR env;
    juce::ADSR::Parameters params;
    juce::Random rng{1};
    int style = blanda::Air;
    float sr = 48000, hz = 220, velocity = 1, speed = 0, shimmer = 0, time = 0, vib = 0;
    float support = 1, air = 0, smooth = 0, age = 0;
    bool sync = false;
    float tempo = 120;

  public:
    void prepare(double rate, int) override
    {
        sr = float(rate);
        smooth = 1.f - std::exp(-1.f / (.009f * sr));
        env.setSampleRate(rate);
        env.reset();
    }
    void randomize(blanda::Seed seed, int hint = 0) override
    {
        juce::Random r(seed);
        style = blanda::textureStyle(seed);
        r.nextInt(); // Advance past the style draw.
        const auto& shape = shapes[style];
        // Family and spectrum are shared by all notes, excitation and phases are independent.
        rng.setSeed(blanda::engineStream(seed, 31 + voiceIndex));
        speed = shape.speed * (.72f + .61f * r.nextFloat());
        shimmer = .65f + .66f * r.nextFloat();
        support = hint == 3 ? 1.f : hint == 1 ? .54f : .45f;
        const float stretch = style == blanda::Glass ? .011f + .022f * r.nextFloat() : 0.f;
        for (int i = 0; i < 6; ++i)
        {
            auto& p = part[i];
            p = {};
            p.ratio = shape.ratios[i] * (1.f + stretch * i * i * .04f);
            p.weight = shape.levels[i] * (i ? .68f + .58f * r.nextFloat() : 1.f);
            p.pan = i ? (i % 2 ? -1.f : 1.f) * (.22f + .44f * r.nextFloat()) : 0.f;
            p.speed = .64f + .82f * r.nextFloat();
            p.offset = tau * rng.nextFloat();
            const float band = shape.bandwidth * (.6f + i * .34f);
            p.pole = std::exp(-tau * band / sr);
            // White input has variance 1/3. Normalise for each decay and sample rate.
            p.injection = std::sqrt(3.f * (1.f - p.pole * p.pole));
        }
        params = {.14f, .42f + .8f * r.nextFloat(), style == blanda::Glass ? .57f : .84f, 1.f};
        env.reset();
        env.setParameters(params);
    }
    void setAttackRelease(float attack, float release) override
    {
        params.attack = std::max(.003f, attack);
        params.release = std::max(.01f, release);
        env.setParameters(params);
    }
    void setBPM(double bpm, bool lock) override { tempo = float(bpm); sync = lock; }
    float getAttack() const override { return params.attack; }
    float getRelease() const override { return params.release; }
    void setParameter(int, float) override {}
    void noteOn(int key, float vel) override
    {
        hz = float(juce::MidiMessage::getMidiNoteInHertz(key));
        velocity = juce::jlimit(0.f, 1.f, vel / 127.f);
        time = vib = air = age = 0;
        for (auto& p : part)
        {
            p.phase = p.offset;
            p.real = p.imag = p.gain = 0;
        }
        env.reset();
        env.noteOn();
    }
    void noteOff(float) override { env.noteOff(); }
    bool isSilent() const override { return !env.isActive(); }

    void process(juce::AudioBuffer<float>& out, int start, int n) override
    {
        if (isSilent() || n <= 0) return;
        const float dt = n / sr;
        const float motion = .38f + colour.move + .5f * colour.chaos;
        const float root = hz * pitchBendMult * std::exp2(std::sin(vib) *
                           (modWheel * 39.f + (style == blanda::Bow ? motion * 3.8f : 0.f)) / 1200.f);
        const float brightness = .32f + .85f * colour.bright + .29f * velocity;
        const float airTarget = shapes[style].breath * (.57f + .83f * colour.texture + .26f * colour.chaos);
        const float clock = sync ? tempo / (style == blanda::Pulse ? 60.f : 480.f)
                                 : speed * (.76f + .9f * colour.move);
        const float pulse = .5f + .5f * std::cos(tau * time);
        const float accent = std::exp(-age / .49f);
        float cosStep[6], sinStep[6], x[6], y[6], target[6];
        for (int i = 0; i < 6; ++i)
        {
            auto& p = part[i];
            const float wave = std::sin(tau * time * p.speed + p.offset);
            const float drift = (style == blanda::Glass ? 7.f : 3.5f) * motion * wave + p.pan * 12.f * colour.unison;
            const float freq = root * p.ratio * (i ? std::exp2(drift / 1200.f) : 1.f);
            // Fade partials well before Nyquist, including during pitch bends.
            const float mask = juce::jlimit(0.f, 1.f, (.45f - freq / sr) * 12.f);
            float level = p.weight * mask;
            if (i)
            {
                level *= brightness * (.65f + .60f * colour.texture);
                level *= 1.f + wave * (.16f + .26f * motion);
                if (style == blanda::Glass) level *= .22f + 1.79f * accent;
                if (style == blanda::Pulse) level *= .10f + 1.4f * (i % 2 ? pulse * pulse : 1.f - pulse);
                if (style == blanda::Reed) level *= .7f + .53f * std::sin(time * tau + i * .8f);
            }
            else if (style == blanda::Pulse) level *= .60f + .40f * pulse;
            target[i] = level;
            const float step = tau * std::min(.455f, freq / sr);
            cosStep[i] = std::cos(step);
            sinStep[i] = std::sin(step);
            x[i] = std::cos(p.phase);
            y[i] = std::sin(p.phase);
            p.phase = std::fmod(p.phase + n * step, tau);
        }
        const float volume = .302f * velocity * support;
        for (int s = 0; s < n; ++s)
        {
            const float excitation = rng.nextFloat() * 2.f - 1.f;
            air += smooth * (airTarget - air);
            float mid = 0, side = 0;
            for (int i = 0; i < 6; ++i)
            {
                auto& p = part[i];
                const float a = cosStep[i], b = sinStep[i];
                const float real = p.pole * (p.real * a - p.imag * b) + excitation * p.injection;
                p.imag = p.pole * (p.real * b + p.imag * a);
                p.real = real;
                p.gain += smooth * (target[i] - p.gain);
                const float value = p.gain * (y[i] + air * (i ? shimmer : .34f) * p.imag);
                mid += value;
                side += p.pan * value;
                const float next = a * x[i] - b * y[i];
                y[i] = b * x[i] + a * y[i];
                x[i] = next;
            }
            const float g = volume * env.getNextSample();
            out.addSample(0, start+s, (mid-side)*g);
            out.addSample(1, start+s, (mid+side)*g);
        }
        time += dt * clock;
        age += dt;
        vib = std::fmod(vib + tau * dt * 5.2f, tau);
    }
};

