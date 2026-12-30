#include "PluginProcessor.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
using Synth = BlandaAudioProcessor;
using Buffer = juce::AudioBuffer<float>;
using Midi = juce::MidiMessage;
static void check(bool pass, const char *why)
{
    if (!pass)
        throw std::runtime_error(why);
}
static void set(Synth &synth, const char *name, float raw)
{
    auto *p = synth.getVTS().getParameter(name);
    check(p != nullptr, name);
    p->setValueNotifyingHost(p->convertTo0to1(raw));
}
static void on(juce::MidiBuffer &m, int key, int at = 0, int v = 103)
{
    m.addEvent(Midi::noteOn(1, key, (juce::uint8)v), at);
}
static void tick(Synth &synth, Buffer &buf, juce::MidiBuffer &m)
{
    buf.clear();
    synth.processBlock(buf, m);
    m.clear();
    for (int c = 0; c < buf.getNumChannels(); ++c)
        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            float v = buf.getSample(c, i);
            check(std::isfinite(v) && std::abs(v) <= 1, "nonfinite or overload");
        }
}
static void setup(Synth &s, int seed)
{
    s.prepareToPlay(48000, 256);
#ifdef LEGACY
    set(s, "seed", float(seed));
    set(s, "master_width", 2);
    set(s, "macro_move", .2f);
    set(s, "macro_bright", .425f);
    set(s, "macro_texture", .425f);
    set(s, "macro_unison", .425f);
    set(s, "bpm_sync", 1);
    set(s, "bpm_sync", 0);
    s.queueFxRandomize(6271);
    Buffer b(2, 256);
    juce::MidiBuffer m;
    tick(s, b, m);
    auto &fx = s.fxReport;
    set(s, "drive_amount", fx.drive);
    set(s, "reverb_size", fx.reverbSize);
    set(s, "reverb_damp", fx.reverbDamp);
    set(s, "reverb_mix", fx.reverbMix);
    set(s, "delay_time", fx.delayTime);
    set(s, "delay_feedback", fx.delayFB);
    set(s, "delay_mix", fx.delayMix);
    set(s, "chorus_rate", fx.chorusRate);
    set(s, "chorus_depth", fx.chorusDepth);
    set(s, "chorus_mix", fx.chorusMix);
    set(s, "phaser_mix", fx.phaserMix);
    s.suppressFxOverride.store(false);
#else
    s.newSound(seed);
#endif
}
static Buffer render(Synth &s, int key, int blocks, bool chord = false)
{
    Buffer out(2, blocks * 256), b(2, 256);
    juce::MidiBuffer m;
    for (int k = -32; k < blocks; k++)
    {
        if (k == 0)
        {
            on(m, key);
            if (chord)
            {
                on(m, key + 7);
                on(m, key + 14);
            }
        }
        if (k == (chord ? 450 : 182))
        {
            m.addEvent(Midi::noteOff(1, key), 0);
            if (chord)
            {
                m.addEvent(Midi::noteOff(1, key + 7), 0);
                m.addEvent(Midi::noteOff(1, key + 14), 0);
            }
        }
        tick(s, b, m);
        if (k >= 0)
            for (int c : {0, 1})
                out.copyFrom(c, k * 256, b, c, 0, 256);
    }
    return out;
}
static float db(float x) { return 20 * std::log10(std::max(1.e-9f, x)); }
static float rms(const Buffer &b)
{
    float l = b.getRMSLevel(0, 0, b.getNumSamples()), r = b.getRMSLevel(1, 0, b.getNumSamples());
    return std::sqrt((l * l + r * r) * .5f);
}
static float diff(const Buffer &a, const Buffer &b)
{
    float high = 0;
    for (int c : {0, 1})
        for (int i = 0; i < a.getNumSamples(); ++i)
            high = std::max(high, std::abs(a.getSample(c, i) - b.getSample(c, i)));
    return high;
}
static void save(const Buffer &a, std::string path)
{
    std::ofstream file(path + ".raw", std::ios::binary);
    for (int i = 0; i < a.getNumSamples(); ++i)
        for (int c : {0, 1})
        {
            float x = a.getSample(c, i);
            file.write((const char *)&x, sizeof(float));
        }
    check(file.good(), "render file");
}
static void demos(std::string prefix)
{
    for (int seed : {1377, 3005, 8583})
    {
        Synth s;
        setup(s, seed);
        for (auto *id : {"reverb_mix", "delay_mix", "chorus_mix", "macro_move", "master_width"})
            std::cout << id << " " << s.getVTS().getRawParameterValue(id)->load() << " ";
        std::cout << std::endl;
        auto b = render(s,
                        seed == 1377   ? 40
                        : seed == 3005 ? 64
                                       : 53,
                        seed == 8583 ? 1950 : 1050, seed == 8583);
        std::cout << seed << " rms " << db(rms(b)) << " peak " << db(b.getMagnitude(0, b.getNumSamples()))
                  << "\n";
        save(b, prefix + std::to_string(seed));
    }
}
#ifndef LEGACY
#include "display.h"
#include "generator.h"
#include "skins.h"
#include "sharing.h"
#include "takes.h"
#include "layer_roll.h"
#include "chaos.h"
#include "effect_checks.h"
#include "texture.h"
#include "variations.h"
static void levels()
{
    Synth s;
    s.prepareToPlay(48000, 256);
    juce::Random r(28911);
    for (int hint : {0, 1, 2, 3})
    {
        std::vector<float> result;
        float peak = 0;
        while (result.size() < 20)
        {
            int seed = r.nextInt(10000000);
            auto &f = blanda::family(seed);
            if (f.hint != hint || (hint == 1 && f.engine[0] != blanda::Sub))
                continue;
            s.newSound(seed);
            auto b = render(s, hint == 0 ? 40 : hint == 1 ? 64 : 53, hint >= 2 ? 575 : 200, hint >= 2);
            peak = std::max(peak, b.getMagnitude(0, b.getNumSamples()));
            result.push_back(db(rms(b)));
        }
        std::sort(result.begin(), result.end());
        std::cout << "Family " << hint << " 20 seeds, dBFS RMS min/median/max " << result.front() << " "
                  << result[10] << " " << result.back() << " peak " << db(peak) << std::endl;
        check(result.front() > -55, "quiet patch");
    }
}
static void stateTest()
{
    Synth a, b;
    setup(a, 8583);
    a.rollLayer(1, 8456253);
    a.rollEffects(39752);
    set(a, "layer2_rel", .623f);
    auto recipe = a.getVTS().copyState();
    a.newSound(1377);
    a.undo();
    juce::MemoryBlock state;
    a.getStateInformation(state);
    b.setStateInformation(state.getData(), int(state.getSize()));
    b.prepareToPlay(48000, 256);
    for (auto child : recipe)
    {
        auto id = child["id"].toString();
        check(std::abs(b.getVTS().getRawParameterValue(id)->load() - float(child["value"])) < .00001f,
              "state value");
    }
    auto x = render(a, 53, 600, true), y = render(b, 53, 600, true);
    std::cout << "Recall max delta " << diff(x, y) << std::endl;
    check(diff(x, y) < .00001f, "recall mismatch");
    for (int seed : {0, 1377, 8246956, 9999999})
    {
        a.newSound(seed);
        check(int(a.getVTS().getRawParameterValue("seed")->load()) == seed, "seed roundtrip");
    }
}
static void controlsTest()
{
    for (int seed : {1377, 3005, 8583})
    {
        auto play = [&](const char *parameter, float value)
        {
            Synth s;
            setup(s, seed);
            for (auto fx : {"drive_amount", "reverb_mix", "delay_mix", "chorus_mix", "phaser_mix"})
                set(s, fx, 0);
            set(s, parameter, value);
            return render(s, seed == 1377 ? 40 : 64, 215);
        };
        Synth linked;
        setup(linked, seed);
        auto val = [&](auto id){return linked.getVTS().getRawParameterValue(id)->load();};
        check(val("macro_move") > 0 && val("chorus_mix") > 0 && val("delay_mix") > 0 &&
              val("reverb_mix") > 0, "missing linked effects");
        auto dry = play("reverb_size", 0);
        for (auto id :
             {"reverb_size", "reverb_damp", "delay_time", "delay_feedback", "chorus_rate", "chorus_depth"})
        {
            check(diff(dry, play(id, 1)) < .000001f, id);
        }
        for (auto id : {"macro_bright", "macro_texture", "macro_move", "macro_unison", "chaos",
                        "drive_amount", "reverb_mix", "delay_mix", "chorus_mix", "phaser_mix"})
        {
            auto delta = diff(dry, play(id, 1));
            check(delta > .0001f, id);
        }
        auto mono = play("master_width", 0);
        for (int i = 0; i < mono.getNumSamples(); ++i)
            check(mono.getSample(0, i) == mono.getSample(1, i), "width");
        std::cout << "Controls " << seed << " OK\n";
    }
}
static void links()
{
    Synth s;
    setup(s, 3005);
    auto value = [&](auto id) { return s.getVTS().getRawParameterValue(id)->load(); };
    set(s, "fx_link", 0);
    set(s, "delay_mix", .168f);
    set(s, "bpm_sync", 1);
    set(s, "macro_bright", .68f);
    set(s, "macro_move", .419f);
    s.newSound(8583, true, false, false);
    check(value("delay_mix") == .168f && value("bpm_sync") == 1, "FX lock");
    check(value("macro_bright") == .68f && value("macro_move") == .419f, "macro lock");
    set(s, "fx_link", 1);
    s.newSound(1377, true, false, true, false);
    check(value("macro_move") == .419f && value("delay_mix") > 0, "Wobble lock, bass delay");
    for (auto id : {"drive_amount", "reverb_mix", "delay_mix", "chorus_mix", "phaser_mix"})
        set(s, id, 0);
    set(s, "layer1_enabled", 0);
    set(s, "layer2_rel", .7f);
    set(s, "layer1_rel", .05f);
    auto notes = render(s, 40, 222);
    check(notes.getMagnitude(50000, 5000) > .0001f, "secondary tail cut");
    set(s, "layer2_enabled", 0);
    auto muted = render(s, 40, 222);
    check(muted.getMagnitude(0, muted.getNumSamples()) < .000001f, "mute");
    ReverbEffect room;
    room.prepare(48000, 256);
    room.setParameters(.60f, .40f, 1);
    Buffer impulse(2, 144000);
    impulse.clear();
    for (int c : {0, 1})
        impulse.setSample(c, 0, 1);
    room.process(impulse);
    check(impulse.getMagnitude(1, 2800) == 0 && impulse.getMagnitude(48000, 24000) > .00001f, "reverb tail");
    std::cout << "Links, release, mute, reverb OK" << std::endl;
}
static void stability()
{
    Synth s;
    juce::MidiBuffer m;
    for (int sr : {44100, 48000, 96000})
    {
        s.prepareToPlay(sr, 512);
        Buffer b(2, 512);
        s.newSound(1377);
        on(m, 40, 385);
        tick(s, b, m);
        check(b.getMagnitude(0, 385) == 0 && b.getMagnitude(385, 127) > 0, "MIDI position");
        for (int i = 0; i < 100; ++i)
        {
            s.newSound(112 * i, true, true);
            s.rollLayer(i % 3, 700 + i);
            for (int n : {1, 17, 64, 127, 256, 512})
            {
                b.setSize(2, n);
                on(m, 30 + i % 67);
                tick(s, b, m);
            }
            m.addEvent(Midi::allNotesOff(1), 0);
            tick(s, b, m);
        }
        Buffer mono(1, 256);
        on(m, 60);
        tick(s, mono, m);
        Delay delay;
        delay.prepare(sr, 512);
        for (int j = 0; j < 14; ++j)
        {
            delay.reset();
            delay.setParameters(float(j) / 13, .5f, 1, 30, true, .94f, .7f);
            int right = int(std::round(2 * sr * kSyncDivisionBeats[j]));
            right += right / 2;
            Buffer x(2, right + 2);
            x.clear();
            x.setSample(1, 0, 1);
            delay.process(x);
            check(x.getMagnitude(1, 1, right - 1) == 0 && x.getSample(1, right) > 0, "delay sync");
        }
        std::cout << sr << " Hz timing, engine changes, delay, mono OK" << std::endl;
    }
}
#endif
int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    try
    {
#ifndef LEGACY
        if (argc == 3 && std::string(argv[1]) == "read-bank")
        {
            readOnlyBank(juce::File(juce::String::fromUTF8(argv[2])));
            return 0;
        }
        if (argc == 2 && std::string(argv[1]) == "takes") {takeTests();return 0;}
        if (argc == 3 && std::string(argv[1]) == "chaos")
        {
            chaosClips(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "display")
        {
            displayTests(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "held")
        {
            heldDemo(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "reference")
        {
            legacyAudio(argv[2]);
            return 0;
        }
        if (argc == 2 && std::string(argv[1]) == "survey")
        {
            survey();
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "variations")
        {
            variations(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "texture")
        {
            textureClips(argv[2]);
            return 0;
        }
#endif
        if (argc > 1)
            demos(argv[1]);
#ifndef LEGACY
        layerRollTests();
        sharingTests();
        takeTests();
        skinTests();
        displayTests();
        effectsTest();
        chaosTest();
        seedsTest();
        generatorTest();
        heldTest();
        stressGenerator();
        testRanges();
        textureTests();
        stateTest();
        links();
        stability();
        levels();
        controlsTest();
#endif
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAIL " << e.what() << std::endl;
        return 1;
    }
}
