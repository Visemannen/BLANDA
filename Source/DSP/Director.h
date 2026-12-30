#pragma once
#include "Engines/SubtractiveEngine.h"
#include "Engines/WavetableEngine.h"
#include "Engines/FMEngine.h"
#include "Engines/NoiseTextureEngine.h"
#include "Engines/AttackEngine.h"
#include "Effects/Delay.h"
#include "Effects/Reverb.h"
#include "Effects/Chorus.h"
#include "Effects/Phaser.h"
#include "Effects/Saturation.h"
#include "Chaos.h"
#include "../Presets/Takes.h"
#include "DisplayFeed.h"
#include <atomic>

// The processor is the single writer. All engines and scratch buffers are
// prepared before playback. No patch pointers cross thread boundaries.
class Director
{
    using Buffer = juce::AudioBuffer<float>;
    struct Engines
    {
        SubtractiveEngine sub;
        WavetableEngine wave;
        FMEngine fm;
        NoiseTextureEngine noise;
        AttackEngine attack;
        EngineBase *select(blanda::Kind kind)
        {
            switch (kind)
            {
            case blanda::Sub:
                return &sub;
            case blanda::Wave:
                return &wave;
            case blanda::FM:
                return &fm;
            case blanda::Attack:
                return &attack;
            default:
                return &noise;
            }
        }
    };
    struct Voice
    {
        // Independent instances allow e.g. three different SUB layers.
        Engines engines[3];
        EngineBase *layers[3]{};
        int key = -1;
        float velocity = 100;
        bool releasing = false, held = false;
        uint64_t age = 0;
    };
    static constexpr int maxVoices = 8;
    std::unique_ptr<Voice[]> voices{new Voice[maxVoices]};
    const blanda::Family *family = nullptr;
    unsigned loaded = 0;
    blanda::Family voicing{};
    int hints[3]{};
    struct Key { uint64_t order = 0; float velocity = 0; bool down = false; };
    std::array<Key, 128> keys{};
    uint64_t order = 0;
    float lastOut[2]{}, residual[2]{}, fade = 0;
    bool bridge = false;
    blanda::Seed currentSeed = -1, layerSeed[3]{-1, -1, -1};
    uint64_t clock = 0;
    float bend = 1, wheel = 0;

    // One writer, one coherent read for the editor. No MIDI queue or audio smoothing.
    static_assert(std::atomic<int>::is_always_lock_free);
    int wheels = 8192; // low 14 bits = pitch, next 7 bits = CC1
    std::atomic<int> wheelDisplay{8192};
    void publishWheels(int value) noexcept
    {
        if (wheels == value) return;
        wheels = value;
        wheelDisplay.store(value, std::memory_order_relaxed);
    }
    // UI writes only the latest positions. Audio owns bend, wheel and the MIDI handoff.
    static constexpr int idle = -1, releasePitch = -2;
    std::atomic<int> pendingPitch{idle}, pendingMod{idle};
    bool pitchFromEditor = false;
    void applyPitch(int value, bool fromEditor)
    {
        pitchFromEditor = fromEditor;
        bend = std::exp2((value - 8192) / 49152.f);
        publishWheels((wheels & ~16383) | value);
    }
    void applyMod(int value)
    {
        wheel = value / 127.f;
        publishWheels((wheels & 16383) | (value << 14));
    }
    bool pedal = false;
    struct Strip
    {
        Buffer sum;
        juce::dsp::StateVariableTPTFilter<float> lp, hp;
        juce::SmoothedValue<float> left, right, lowpass, highpass;
        float attack = -1, release = -1, spread = -1;
    } strip[3];
    Buffer scratch, bus, low;
    float bassPole = 0, bottom[2]{};
    SaturationEffect sat;
    ChorusEffect chorus;
    PhaserEffect phaser;
    Delay delay;
    ReverbEffect reverb;
    double rate = 48000;
    float drive = 0, tailL = 0, tailR = 0, decay = 0;
    bool deClick = false;
    std::array<std::atomic<int>, 3> tags{};

  public:
    static constexpr int quantum = 64;
    struct Layer
    {
        blanda::Seed seed;
        float vol, lp, hp, pan, attack, release;
    };
    struct Controls
    {
        unsigned generation;
        blanda::Seed seed;
        Layer layers[3];
        blanda::Colour colour;
        blanda::Effects fx;
        bool sync;
        double bpm;
        bool classicChaos = false, classicFx = false;
        blanda::LayerRoutes routes{};
        blanda::Origin origins[4]{};
    };
  private:
    Controls base{};
    juce::SmoothedValue<float> chaosDepth;
    uint64_t samples = 0;
    float swing = 1, fold = 0;
    bool firstSlice = true, moving = false;

  public:
    // A worker candidate has no preceding note. Never leak a prior
    // candidate's four-millisecond bridge into its attack or peak.
    void isolateAudition() noexcept
    {
        bridge = false;
        fade = 0;
        deltaL = deltaR = tailL = tailR = 0;
    }
    int wheelPosition() const noexcept { return wheelDisplay.load(std::memory_order_relaxed); }
    void playPitch(int value) { pendingPitch.store(juce::jlimit(0, 16383, value), std::memory_order_relaxed); }
    void releaseEditorPitch() { pendingPitch.store(releasePitch, std::memory_order_relaxed); }
    void playMod(int value) { pendingMod.store(juce::jlimit(0, 127, value), std::memory_order_relaxed); }

    void applyEditorWheels()
    {
        if (pendingPitch.load(std::memory_order_relaxed) != idle)
        {
            const int value = pendingPitch.exchange(idle, std::memory_order_relaxed);
            if (value >= 0) applyPitch(value, true);
            else if (value == releasePitch && pitchFromEditor) applyPitch(8192, false);
        }
        if (pendingMod.load(std::memory_order_relaxed) != idle)
        {
            const int value = pendingMod.exchange(idle, std::memory_order_relaxed);
            if (value >= 0) applyMod(value);
        }
    }
    int latency() const { return sat.latency(); }
    const char *getLayerEngineTag(int i) const
    {
        constexpr const char *names[]{"SUB", "WT", "FM", "NZ", "PM", "AIR", "BOW", "GLS", "PLS", "REED"};
        return names[tags[i].load()];
    }
    void prepare(double sr, int)
    {
        rate = sr;
        chaosDepth.reset(sr, .014);
        keys = {};
        bridge = false;
        fade = 0;
        deltaL = deltaR = lastOut[0] = lastOut[1] = 0;
        currentSeed = -1;
        family = nullptr;
        pedal = false;
        bend = 1;
        wheel = 0;
        pitchFromEditor = false;
        pendingPitch.store(idle, std::memory_order_relaxed);
        pendingMod.store(idle, std::memory_order_relaxed);
        publishWheels(8192);
        tailL = tailR = 0;
        deClick = false;
        decay = std::exp(-1.f / float(.001 * sr));
        for (int i = 0; i < maxVoices; ++i)
        {
            Voice &v = voices[i];
            for (auto& engine : v.engines)
            for (auto k : {blanda::Sub, blanda::FM, blanda::Wave, blanda::Noise, blanda::Attack})
            {
                auto *e = engine.select(k);
                e->setVoiceIndex(i);
                e->prepare(sr, quantum);
            }
        }
        juce::dsp::ProcessSpec spec{sr, quantum, 2};
        for (auto &s : strip)
        {
            s.sum.setSize(2, quantum);
            s.lp.prepare(spec);
            s.hp.prepare(spec);
            s.hp.setType(juce::dsp::StateVariableTPTFilterType::highpass);
            s.lowpass.reset(sr, .006);
            s.highpass.reset(sr, .006);
            s.left.reset(sr, .006);
            s.right.reset(sr, .006);
        }
        scratch.setSize(2, quantum);
        bus.setSize(2, quantum);
        low.setSize(2, quantum);
        bassPole = 1.f - std::exp(-juce::MathConstants<float>::twoPi * 122.f / float(sr));
        sat.prepare(sr, quantum);
        chorus.prepare(sr, quantum);
        phaser.prepare(sr, quantum);
        delay.prepare(sr, quantum);
        reverb.prepare(sr, quantum);
    }

    void update(const Controls &ctl)
    {
        const bool fxChanged = base.classicFx != ctl.classicFx;
        const bool changed = currentSeed != ctl.seed || loaded != ctl.generation;
        if (changed && family) bridge = true;
        loaded = ctl.generation;
        currentSeed = ctl.seed;
        const auto previousRoutes = base.routes;
        bool originChanged[3]{};
        bool revoice=changed || previousRoutes.bits != ctl.routes.bits;
        for(int k=0;k<3;++k)
        {
            originChanged[k]=base.origins[k].seed!=ctl.origins[k].seed ||
                             base.origins[k].routes.bits!=ctl.origins[k].routes.bits;
            revoice |= originChanged[k];
        }
        if (revoice)
        {
            voicing = ctl.routes.apply(blanda::arrangement(currentSeed));
            for(int k=0;k<3;++k)
            {
                const auto& o=ctl.origins[k];
                hints[k]=voicing.hint;
                if(o.seed<0)continue;
                const auto donor=o.routes.apply(blanda::arrangement(o.seed));
                voicing.engine[k]=donor.engine[k];
                voicing.gain[k]=donor.gain[k];
                hints[k]=donor.hint;
            }
        }
        family = &voicing;
        base = ctl;
        const float depth = ctl.classicChaos ? 0.f : blanda::ChaosMotion::depth(ctl.colour.chaos);
        if (changed)
        {
            samples = 0;
            chaosDepth.setCurrentAndTargetValue(depth);
        }
        else chaosDepth.setTargetValue(depth);
        firstSlice = true;
        if (changed)
        {
            deClick = true;
            for (int i = 0; i < maxVoices; ++i)
                voices[i].key = -1;
            bottom[0] = bottom[1] = 0;
        }
        if (changed || fxChanged)
        {
            if (fxChanged && !changed) bridge = true;
            sat.reset(ctl.classicFx);
            auto fxSeed=ctl.origins[3].seed>=0 ? ctl.origins[3].seed : currentSeed;
            const auto fxHint=ctl.origins[3].seed>=0 ? blanda::arrangement(fxSeed).hint : family->hint;
            delay.reset(ctl.classicFx, blanda::stream(fxSeed, 97));
            reverb.reset(ctl.classicFx);
            chorus.setClassic(ctl.classicFx);
            phaser.setVoice(ctl.classicFx, fxHint==0 ? 650.f : fxHint==2 ? 1300.f : 1300.f * std::sqrt(2.f));
        }
        const auto c = animate();
        for (int k = 0; k < 3; ++k)
        {
            const auto &l = ctl.layers[k];
            auto &s = strip[k];
            const auto& o=ctl.origins[k];
            const auto recipe=o.seed>=0 ? o.seed : currentSeed;
            auto seed = blanda::layerSeedFor(recipe, l.seed, k);
            const bool rolled = (o.seed>=0 ? o.routes : ctl.routes).field(k) != 0;
            bool refresh = changed || originChanged[k] || layerSeed[k] != seed || ctl.routes.field(k) != previousRoutes.field(k);
            layerSeed[k] = seed;
            if (refresh)
            {
                deClick = true;
                tags[k].store(family->engine[k] == blanda::Noise ? 5 + blanda::textureStyle(seed)
                                                               : int(family->engine[k]));
                s.lp.reset();
                s.hp.reset();
            }
            float a = std::max(.003f, 4 * l.attack * l.attack);
            float rel = std::max(.003f, 5 * l.release * l.release);
            float spread = c.unison * (hints[k]==0 ? 4.f : hints[k]==2 ? 18.f : 24.f);
            for (int i = 0; i < family->voices; ++i)
            {
                auto &v = voices[i];
                auto *e = v.layers[k] = v.engines[k].select(family->engine[k]);
                if (refresh)
                {
                    e->setStyle(rolled ? int(blanda::derive(seed, 108) % 3) : blanda::articulation(recipe));
                    // Use the full texture voice and a pitched PM body for local rolls.
                    int hint = hints[k];
                    if (rolled && family->engine[k] == blanda::Noise) hint = 3;
                    if (rolled && family->engine[k] == blanda::Attack) hint = 8;
                    e->randomize(seed, hint);
                }
                if (refresh || s.attack != a || s.release != rel)
                    e->setAttackRelease(a, rel);
                if (refresh || s.spread != spread)
                    e->setUnisonSpread(spread);
                e->setColour(c);
                e->setBPM(ctl.bpm, ctl.sync);
                if (refresh && v.key >= 0 && !v.releasing)
                    e->noteOn(pitch(v.key, k), v.velocity);
            }
            s.attack = a;
            s.release = rel;
            s.spread = spread;
            if (refresh || ctl.classicFx || fxChanged)
            {
                s.lowpass.setCurrentAndTargetValue(l.lp);
                s.highpass.setCurrentAndTargetValue(l.hp);
                s.lp.setCutoffFrequency(std::min(float(rate * .46), 20 * std::pow(1000.f, l.lp)));
                s.hp.setCutoffFrequency(std::min(float(rate * .44), 20 * std::pow(250.f, l.hp)));
            }
            else
            {
                s.lowpass.setTargetValue(l.lp);
                s.highpass.setTargetValue(l.hp);
            }
            float g = l.vol * family->gain[k];
            if (k == 1)
                g *= 1.f + .42f * c.texture + .29f * c.chaos;
            if (k == 2)
                g *= 1.f + .35f * c.move;
            const float left = g * std::min(1.f, 2 * (1 - l.pan)), right = g * std::min(1.f, 2 * l.pan);
            if (changed)
            {
                s.left.setCurrentAndTargetValue(left);
                s.right.setCurrentAndTargetValue(right);
            }
            else
            {
                s.left.setTargetValue(left);
                s.right.setTargetValue(right);
            }
        }
        if (changed || fxChanged)
        {
            chorus.reset();
            phaser.reset();
        }
        if (changed)
        {
            // Recreate only the most recent playable notes, oldest first.
            // Keep the entire key ledger when passing through a mono patch.
            std::array<int, maxVoices> active{};
            int count = 0;
            for (int n = 0; n < 128; ++n)
            {
                if (!keys[n].order) continue;
                int j = count;
                while (j > 0 && keys[active[j-1]].order < keys[n].order)
                {
                    if (j < family->voices) active[j] = active[j-1];
                    --j;
                }
                if (j < family->voices) active[j] = n;
                count = std::min(count + 1, family->voices);
            }
            while (count) startVoice(active[--count]);
        }
    }

    int pitch(int key, int layer) const
    {
        const auto seed=base.origins[layer].seed;
        int note = key + blanda::octave(seed>=0 ? seed : currentSeed, layer);
        return note < 0 || note > 127 ? key : note;
    }
    void noteOn(int key, float velocity)
    {
        keys[key] = {++order, velocity, true};
        startVoice(key);
    }
    void startVoice(int key)
    {
        float velocity = keys[key].velocity;
        Voice *target = nullptr;
        for (int i = 0; i < family->voices; ++i)
        {
            auto &v = voices[i];
            if (v.key == key)
            {
                target = &v;
                break;
            }
            if (!target || v.key < 0 ||
                (target->key >= 0 && (v.releasing != target->releasing ? v.releasing : v.age < target->age)))
                target = &v;
        }
        if (target->key >= 0)
            deClick = true;
        target->key = key;
        target->age = ++clock;
        target->velocity = velocity;
        target->held = !keys[key].down;
        target->releasing = false;
        for (int k = 0; k < 3; ++k)
            target->layers[k]->noteOn(pitch(key,k), velocity);
    }
    void noteOff(int key, bool force = false)
    {
        if (key < 0) keys = {};
        else
        {
            keys[key].down = false;
            if (force || !pedal) keys[key].order = 0;
        }
        for (int i = 0; i < family->voices; ++i)
        {
            auto &v = voices[i];
            if (v.key < 0 || v.releasing || (key >= 0 && v.key != key))
                continue;
            if (pedal && !force)
            {
                v.held = true;
                continue;
            }
            v.held = false;
            v.releasing = true;
            for (auto *e : v.layers)
                e->noteOff(0);
        }
    }
    void midi(const juce::MidiMessage &msg)
    {
        if (msg.isNoteOn())
            noteOn(msg.getNoteNumber(), msg.getVelocity());
        else if (msg.isNoteOff())
            noteOff(msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff() || msg.isMidiStop())
        {
            pedal = false;
            noteOff(-1, true);
            if (msg.isAllSoundOff())
            {
                for (int i = 0; i < maxVoices; ++i) voices[i].key = -1;
                currentSeed = -1;
                tailL = tailR = 0;
            }
        }
        else if (msg.isPitchWheel())
            applyPitch(msg.getPitchWheelValue(), false);
        else if (msg.isController() && msg.getControllerNumber() == 1)
            applyMod(msg.getControllerValue());
        else if (msg.isController() && msg.getControllerNumber() == 64)
        {
            pedal = msg.getControllerValue() >= 64;
            if (!pedal)
                for (int n = 0; n < 128; ++n)
                    if (keys[n].order && !keys[n].down)
                        noteOff(n, true);
        }
    }
    // Render each event interval exactly once, including its effect samples.
    void render(Buffer &out, int start, int n, blanda::DisplayFeed::Writer capture = {})
    {
        jassert(n <= quantum && n > 0);
        if (!firstSlice && (moving || chaosDepth.isSmoothing()))
        {
            const auto c = animate();
            for (int i = 0; i < family->voices; ++i)
                for (auto *layer : voices[i].layers) layer->setColour(c);
        }
        firstSlice = false;
        samples += uint64_t(n);
        chaosDepth.skip(n);
        for (auto &s : strip)
            s.sum.clear(0, n);
        for (int i = 0; i < family->voices; ++i)
        {
            auto &v = voices[i];
            if (v.key < 0)
                continue;
            bool silent = true;
            for (int k = 0; k < 3; ++k)
            {
                auto *e = v.layers[k];
                if (e->isSilent())
                    continue;
                e->setPitchBend(k == 1 ? bend * swing : bend);
                e->setModWheel(wheel);
                scratch.clear(0, n);
                e->process(scratch, 0, n);
                silent &= e->isSilent();
                for (int c = 0; c < 2; ++c)
                    strip[k].sum.addFrom(c, 0, scratch, c, 0, n);
            }
            if (silent && v.releasing)
                v.key = -1;
        }
        bus.setSize(2, n, false, false, true);
        bus.clear();
        for (auto &s : strip)
        {
            juce::dsp::AudioBlock<float> block(s.sum.getArrayOfWritePointers(), 2, 0, (size_t)n);
            juce::dsp::ProcessContextReplacing<float> ctx(block);
            if (s.lowpass.isSmoothing())
                s.lp.setCutoffFrequency(std::min(float(rate * .46), 20 * std::pow(1000.f, s.lowpass.skip(n))));
            if (s.highpass.isSmoothing())
                s.hp.setCutoffFrequency(std::min(float(rate * .44), 20 * std::pow(250.f, s.highpass.skip(n))));
            s.hp.process(ctx);
            s.lp.process(ctx);
            // Select the instrumented loop once per strip. The editor-free
            // render and the audition worker have no per-sample tap branch.
            auto mix = [&]<bool tap>()
            {
                for (int i = 0; i < n; ++i)
                {
                    const float left = s.left.getNextValue() * s.sum.getSample(0, i);
                    const float right = s.right.getNextValue() * s.sum.getSample(1, i);
                    bus.addSample(0, i, left);
                    bus.addSample(1, i, right);
                    if constexpr (tap)
                        capture[start + i].channel[1 + (&s - strip)] = {left, right};
                }
            };
            if (capture.frames) mix.operator()<true>();
            else mix.operator()<false>();
        }
        for (int i = 0; i < n; ++i)
        {
            if (deClick)
            {
                deltaL = tailL - bus.getSample(0, i);
                deltaR = tailR - bus.getSample(1, i);
                deClick = false;
            }
            bus.addSample(0, i, deltaL);
            bus.addSample(1, i, deltaR);
            deltaL *= decay;
            deltaR *= decay;
            tailL = bus.getSample(0, i);
            tailR = bus.getSample(1, i);
        }
        sat.process(bus, drive, fold);
        // Complementary split after drive. The fundamental keeps its timing
        // and the upper partials can move freely through the stereo effects.
        const bool bass = family->hint == 0;
        if (bass)
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                {
                    bottom[c] += bassPole * (bus.getSample(c, i) - bottom[c]);
                    low.setSample(c, i, bottom[c]);
                    bus.addSample(c, i, -bottom[c]);
                }
        chorus.process(bus);
        phaser.process(bus);
        delay.process(bus);
        reverb.process(bus);
        if (bass)
            for (int c = 0; c < 2; ++c)
                bus.addFrom(c, 0, low, c, 0, n);
        // FX are reset on a patch change. Match the first post-FX sample
        // to the old output, then taper the offset over four milliseconds.
        if (bridge)
        {
            for (int c = 0; c < 2; ++c) residual[c] = lastOut[c] - bus.getSample(c, 0);
            fade = 1;
            bridge = false;
        }
        for (int i = 0; i < n && fade > 0; ++i)
        {
            for (int c = 0; c < 2; ++c)
                bus.addSample(c, i, residual[c] * fade * fade);
            fade -= float(250. / rate);
        }
        for (int c = 0; c < 2; ++c) lastOut[c] = bus.getSample(c, n-1);
        if (out.getNumChannels() == 1)
        {
            for (int i = 0; i < n; ++i)
                out.setSample(0, start + i, .5f * (bus.getSample(0, i) + bus.getSample(1, i)));
        }
        else
            for (int c = 0; c < 2; ++c)
                out.copyFrom(c, start, bus, c, 0, n);
    }

  private:
    blanda::Colour animate()
    {
        const auto &ctl = base;
        const blanda::ChaosMotion chaos(ctl.colour, chaosDepth.getCurrentValue(), double(samples) / rate);
        const auto c = chaos.colour;
        // Mix knobs are absolute. Macros shape active effects without
        // ever opening a closed send. Synced rates keep their division.
        const auto f = chaos.effects(ctl.fx);
        const float edge = chaos.edge;
        const bool pad = family->hint == 2;
        moving = edge > 0;
        swing = chaos.swing;
        // Cap the modern shaper at 0.54 to limit upper-band distortion.
        fold = chaos.fold * std::min(1.f, f.drive * 4);
        if (!ctl.classicFx) fold *= .54f / .62f;
        float motion = c.move + .32f * c.chaos;
        drive = f.drive * (1 + (1 - f.drive) * (.48f * c.texture + .40f * c.chaos));
        float rateKnob = ctl.sync ? f.rate : f.rate * (1 + .92f * c.move * (1 - f.rate));
        if (!ctl.sync) rateKnob += edge * (.62f - rateKnob);
        chorus.setBPM(ctl.bpm, ctl.sync);
        // Divide the excursion budget when several sources of drift overlap.
        float depth = std::min(.94f, f.depth * (.42f + .68f * motion + edge * .89f));
        if (!ctl.classicFx)
            depth /= std::sqrt(1 + c.unison * c.unison + f.delay * f.delay);
        chorus.setParameters(rateKnob, depth, pad ? 14.f : 8.f,
                             .08f + .12f * c.chaos, f.chorus);
        phaser.setBPM(ctl.bpm, false);
        phaser.setParameters(.16f + .57f * motion + edge * (4.4f + 1.5f * chaos.sweep),
                             .32f + .37f * c.move + .28f * edge, .15f * c.texture + .32f * edge, f.phaser);
        delay.setParameters(f.time, f.feedback * (1.f + .52f * c.chaos * (1 - f.feedback)), f.delay, ctl.bpm,
                            ctl.sync, c.move + 1.65f * edge, drive);
        reverb.setParameters(f.room, f.damp, f.rev);
        return c;
    }
    float deltaL = 0, deltaR = 0;
};
