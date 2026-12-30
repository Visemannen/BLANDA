#pragma once
#include "DSP/Selector.h"
#include "Presets/PresetManager.h"
#include <thread>

static void legacyAudio(const std::string &dir)
{
    for (int id : {0, 1377, 3005, 8583, 10273, 9999999})
    {
        std::string base = dir + "/" + std::to_string(id);
        std::ifstream file(base + ".bin", std::ios::binary);
        std::vector<char> data((std::istreambuf_iterator<char>(file)), {});
        check(!data.empty(), "reference state not found");
        Synth s, direct;
        direct.loadSeedOnly(id, false);
        direct.prepareToPlay(48000, 256);
        s.newSound(99999999);
        s.rollLayer(2, 99999999);
        s.setStateInformation(data.data(), int(data.size()));
        check(s.exactSeed() == id && s.exactSeed(2) == -1, "legacy bank leaked");
        s.prepareToPlay(48000, 256);
        Buffer b(2, 256);
        juce::MidiBuffer m;
        on(m, 48, 13, 104);
        std::ifstream raw(base + ".raw", std::ios::binary);
        float ref[256], delta = 0;
        for (int i = 0; i < 300; ++i)
        {
            auto copy = m;
            tick(s, b, m);
            if (id != 9999999)
            {
                Buffer bySeed(2, 256);
                tick(direct, bySeed, copy);
                check(diff(b, bySeed) == 0, "legacy unedited number");
            }
            for (int c : {0, 1})
            {
                raw.read((char *)ref, sizeof(ref));
                for (int k = 0; k < 256; ++k)
                    delta = std::max(delta, std::abs(ref[k] - b.getSample(c, k)));
            }
        }
        check(raw.good(), "reference samples");
        std::cout << "Legacy " << id << " max delta " << delta << std::endl;
        check(delta == 0, "legacy samples");
    }
}
static void seedsTest()
{
    using namespace blanda;
    juce::Random rng(4957);
    Synth s, t;
    for (auto txt : {"", "-1", "1.5", "1234567890", "1000000000", "0xFF", "xyz"})
        check(parseSeed(txt) == -1, "invalid seed");
    auto *main = s.getVTS().getParameter("seed"), *layer = s.getVTS().getParameter("layer1_seed");
    for (int low = 0; low < bankSize; ++low)
    {
        check(main->convertFrom0to1(main->convertTo0to1(float(low))) == low, "seed scale");
        check(layer->convertFrom0to1(layer->convertTo0to1(float(low))) == low, "layer scale");
    }
    std::cout << "Both normalized scales exhaustive OK\n";
    int ids[]{0, 1, 9999999, 10000000, 16777215, 16777216, 16777217, 99999998, 99999999,100000000,100000001,999999998,999999999};
    s.setOptions("{\"chaosLock\":false,\"l3Lock\":true}");
    for (int i = 0; i < 509; ++i)
    {
        Seed id = i < std::size(ids) ? ids[i] : rng.nextInt(1000000000);
        check(parseSeed(juce::String(id)) == id, "seed bridge");
        s.newSound(id);
        s.rollLayer(0, id);
        s.rollLayer(1, 0);
        juce::MemoryBlock state;
        s.getStateInformation(state);
        t.setStateInformation(state.getData(), int(state.getSize()));
        for (auto *p : {&s, &t})
        {
            if (p->exactSeed() != id || p->exactSeed(0) != id)
                std::cout << "Expected " << id << " got " << p->exactSeed() << " / " << p->exactSeed(0)
                          << std::endl;
            check(p->exactSeed() == id && p->exactSeed(0) == id && p->exactSeed(1) == 0 &&
                      p->exactSeed(2) == -1 && t.options() == s.options(),
                  "exact bank roundtrip");
        }
        auto *param = t.getVTS().getParameter("seed");
        param->setValueNotifyingHost(float(double(id % bankSize) / 9999999));
        check(t.exactSeed() == id, "legacy normalized scale");
        param->setValueNotifyingHost(0);
        check(t.exactSeed() == id / bankSize * bankSize, "low field automation");
        t.getVTS().getParameter("seed_bank")->setValueNotifyingHost(1);
        check(t.exactSeed() == id/highBank*highBank+90000000, "bank automation");
    }
    s.newSound(16777217);
    s.rollLayer(1, 99999999);
    s.rollLayer(2, 0);
    juce::TemporaryFile temp;
    PresetManager pm(temp.getFile());
    pm.savePreset("Probe", s.exactSeed(), false, "", "L1,L2", "", false, s.options(),
                  s.snapshot().createXml());
    auto vts = pm.loadPresetVTS("Probe", "");
    check(vts != nullptr, "preset VTS");
    auto list = pm.getPresetsAndCategories();
    check(list["presets"][0]["seed"].toString() == "16777217", "preset XML");
    t.restore(juce::ValueTree::fromXml(*vts));
    check(t.exactSeed() == 16777217 && t.exactSeed(1) == 99999999 && t.exactSeed(2) == 0, "preset reload");
    t.prepareToPlay(48000, 256);
    s.prepareToPlay(48000, 256);
    check(diff(render(s, 60, 420, true), render(t, 60, 420, true)) == 0, "preset audio");
    auto old = s.snapshot();
    old.removeProperty("recipeVersion", nullptr);
    t.restore(old);
    check(t.exactSeed() == 6777217 && t.exactSeed(1) == 9999999, "untagged state");
    set(t, "fx_link", 0);
    t.loadSeedOnly(1377, true);
    check(t.exactSeed() == 1377 && t.getVTS().getRawParameterValue("bpm_sync")->load() == 1, "seed-only");
    t.undo();
    check(t.exactSeed() == 6777217 && t.getVTS().getRawParameterValue("fx_link")->load() == 0, "undo preset");
    temp.getFile().getChildFile("Probe.xml").deleteFile();
    std::cout << "509 state round trips, preset XML/audio, untagged and seed-only OK\n";
}
static void dialLockTests()
{
    using namespace blanda;
    constexpr const char* names[]{"gain", "macro_bright", "macro_texture", "macro_move", "macro_unison",
        "chaos", "master_width", "drive_amount", "reverb_size", "reverb_damp", "reverb_mix", "delay_time",
        "delay_feedback", "delay_mix", "chorus_rate", "chorus_depth", "chorus_mix", "phaser_mix"};
    auto owner = std::make_unique<Synth>();
    auto& synth = *owner;
    auto read = [&](int i){return synth.getVTS().getRawParameterValue(names[i])->load();};
    auto values = [&]{
        std::array<float, 18> v{};
        for (int i = 0; i < 18; ++i) v[i] = read(i);
        return v;
    };
    set(synth,"gain",.314f);
    set(synth,"fx_link",1);
    for (int sync = 0; sync < 2; ++sync)
    for (int knob = 1; knob <= 18; ++knob)
    {
        set(synth,"bpm_sync",float(sync));
        const int bits = knob == 18 ? 0x3fffe : 1 << knob;
        auto held = [&](int i){return (bits & (1 << i)) != 0;};
        auto locks = [&](bool enabled){
            synth.setOptions(enabled ? "{\"dialLocks\":" + juce::String(bits & extraDialLocks) + "}" : juce::String());
            synth.setDriveHold(enabled && held(7));
        };
        for (bool full : {false,true})
        {
            locks(false);
            synth.newSound(121248503,true,true);
            auto before = synth.snapshot();
            auto initial = values();
            auto roll = [&](bool protect){
                if (full) synth.newSound(876543210,true,true,true,!(protect&&held(3)),!(protect&&held(5)),!(protect&&held(6)));
                else
                {
                    synth.rollMacros(876543210,!(protect&&held(3)));
                    synth.rollEffects(876543210,!(protect&&held(5)),!(protect&&held(6)));
                }
            };
            roll(false);
            auto expected = values();
            synth.restore(before);
            locks(true);
            auto retained = request(synth.context({true,true,true,!held(3),!held(5),!held(6)}), -1);
            const auto preview = patchFor(876543210, retained.ctx);
            roll(true);
            for (int i = 0; i < 18; ++i)
                check(read(i) == (held(i) || i==0 ? initial[i] : expected[i]), "lock or neighbour changed");
            if (full)
            {
                auto actual = synth.context({});
                check(actual.fx == preview.ctl.fx && actual.colour.bright == preview.ctl.colour.bright &&
                    actual.colour.texture == preview.ctl.colour.texture && actual.colour.unison == preview.ctl.colour.unison,
                    "lock preview differs");
            }
        }
        synth.baseSeed(876543210,false);
        const auto loaded = values();
        locks(false);
        synth.baseSeed(876543210,false);
        check(values() == loaded,"explicit seed blocked");
    }
    synth.setOptions("{\"dialLocks\":" + juce::String(extraDialLocks) + "}");
    synth.setDriveHold(true);
    synth.rollMacros(12345678, false);
    synth.rollEffects(12345678, false, false);
    synth.undo();
    check(!synth.driveHeld(), "fully locked group added an empty undo step");
    std::cout << "Individual and combined knob locks, linked and local rolls, Sync, preview and seed recall OK\n";
}

static void generatorTest()
{
    dialLockTests();
    using namespace blanda;
    Synth a, b;
    auto get = [&](auto id) { return a.getVTS().getRawParameterValue(id)->load(); };
    set(a, "gain", .314f);
    set(a, "bpm_sync", 1);
    set(a, "chaos", .02f);
    set(b, "chaos", .94f);
    auto r = request(a.context({}), 0);
    set(b, "bpm_sync", 1);
    check(r == request(b.context({true, false, true, true, false}), 0), "CHAOS influenced generator");
    a.newSound(99999999, true, false, true, false, false, false);
    check(get("gain") == .314f && get("bpm_sync") == 1 && get("chaos") == .02f, "new patch locks");
    auto before = a.snapshot();
    a.rollLayer(1, 16777217);
    a.rollEffects(99999999, true, true);
    a.rollMacros(12345678, true);
    a.undo();
    a.undo();
    a.undo();
    check(a.snapshot().isEquivalentTo(before), "three undo steps");
    a.rollLayer(2, 50000000);
    check(get("layer3_enabled") == 0, "muted layer awakened");
    juce::Random rng(1717);
    for (int f = 0; f < 11; ++f)
    {
        check(familyIndex(reserves[f]) == f, "wrong reserve");
        for (auto id : spare[f])
            check(familyIndex(id) == f, "wrong alternate");
        for (int i = 0; i < 20; ++i)
            for (auto &x : draw(rng, f))
            {
                auto k = arrangement(x.id).engine;
                check(familyIndex(x.id) == f && k[0] != k[1] && k[1] != k[2] && k[2] != k[0], "voicing");
            }
    }
    Audition probe;
    for (int f = 0; f < 11; ++f)
    {
        auto req = request({}, f);
        Candidate c{reserves[f]};
        probe.measure(c,req);
        check(c.usable, "reserve failed audition");
        for (auto id : spare[f])
        {
            Candidate backup{id};
            probe.measure(backup,req);
            check(backup.usable, "spare failed audition");
        }
        Candidate repeat{reserves[f]};
        probe.measure(repeat,req);
        check(repeat.usable && std::abs(repeat.stereo-c.stereo)<.00001f, "audition history leaked");
    }
    std::cout << "55 FX reserves and audition isolation OK" << std::endl;
    for (auto id : {42055375, 21291184, 58972372})
    {
        Candidate candidate{id};
        probe.measure(candidate, request({}, familyIndex(id)));
        check(!candidate.usable, "quiet reference strike passed");
    }
    for (int f=0;f<11;++f)
    {
        for (auto &profile : strikePool(f))
        {
            const auto id = profile.id;
            Candidate candidate{id};
            probe.measure(candidate,request({},f));
            check(candidate.usable && familyIndex(id)==f, "cold candidate failed");
            for (int i=0;i<10;++i)
                check(std::abs(candidate.band[i] - profile.values[i]/255.f)<.005f, "stale strike profile");
            for (int i=0;i<4;++i)
                check(std::abs(candidate.contour[i] - profile.values[10+i]/127.f)<.009f, "stale contour");
            check(std::abs(candidate.stereo - profile.values[14]/255.f)<.005f, "stale stereo");

        }
        std::cout << bank[f].name << " verified rapid choices " << strikePool(f).size() << std::endl;
    }
    Selector selector;
    double start = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 200; ++i)
    {
        r.family = i % 11;
        check(familyIndex(selector.next(r)) == r.family, "stale family");
    }
    std::cout << "200 rapid choices ms " << juce::Time::getMillisecondCounterHiRes() - start << std::endl;
    r.family = 0;
    selector.prepare(r);
    bool measured = false;
    start = juce::Time::getMillisecondCounterHiRes();
    while (!measured && juce::Time::getMillisecondCounterHiRes() - start < 5000)
    {
        juce::Thread::sleep(10);
        check(familyIndex(selector.next(r, &measured)) == 0, "stale selection");
    }
    check(measured, "worker starvation");
    std::cout << "Measured group ready ms " << juce::Time::getMillisecondCounterHiRes() - start << std::endl;
}
static void heldTest()
{
    Synth s;
    s.prepareToPlay(48000, 256);
    set(s, "fx_link", 0);
    for (auto fx : {"reverb_mix", "delay_mix", "phaser_mix", "chorus_mix"})
        set(s, fx, 0);
    Buffer b(2, 256);
    juce::MidiBuffer m;
    s.newSound(8583);
    on(m, 48);
    on(m, 55);
    on(m, 60);
    m.addEvent(Midi::controllerEvent(1, 64, 127), 2);
    m.addEvent(Midi::pitchWheel(1, 9700), 3);
    m.addEvent(Midi::controllerEvent(1, 1, 55), 4);
    m.addEvent(Midi::noteOff(1, 55), 50);
    for (int f : {6, 0, 1, 2, 9, 0, 6})
    {
        for (int i = 0; i < 70; ++i)
            tick(s, b, m);
        s.newSound(blanda::reserves[f]);
        float peak = 0;
        for (int i = 0; i < 210; ++i)
        {
            tick(s, b, m);
            if (i > 40)
                peak = std::max(peak, b.getMagnitude(0, 256));
        }
        check(peak > .0001f, "held chord lost");
    }
    s.newSound(1377);
    m.addEvent(Midi::noteOff(1, 48), 1);
    m.addEvent(Midi::noteOff(1, 60), 32);
    m.addEvent(Midi::controllerEvent(1, 64, 0), 58);
    tick(s, b, m);
    s.newSound(8583);
    for (int i = 0; i < 180; ++i)
        tick(s, b, m);
    check(b.getMagnitude(0, 256) < .00001f, "pedal stuck");
    on(m, 52);
    tick(s, b, m);
    m.addEvent(Midi::allNotesOff(1), 5);
    tick(s, b, m);
    s.newSound(3005);
    for (int i = 0; i < 200; ++i)
        tick(s, b, m);
    check(b.getMagnitude(0, 256) < .00001f, "stuck after stop");
    auto position = [&] { return s.getDirector().wheelPosition(); };
    check(position() == (9700 | (55 << 14)), "wheel display survives patch changes");
    for (int i = 0; i < 128; ++i)
    {
        m.addEvent(Midi::controllerEvent(1, 1, i), 0);
        m.addEvent(Midi::pitchWheel(1, 129*i), 120);
        tick(s, b, m);
        check(position() == ((129*i) | (i << 14)), "pitch bend and CC1 sweep");
    }
    m.addEvent(Midi::pitchWheel(1, 8192), 5);
    m.addEvent(Midi::controllerEvent(1, 11, 0), 6);
    tick(s, b, m);
    check(position() == (8192 | (127 << 14)), "pitch centre and held modulation");
    s.prepareToPlay(48000, 256);
    check(position() == 8192, "wheel reset on prepare");
    auto& d = s.getDirector();
    d.playPitch(10000);
    d.playPitch(16383);
    d.playMod(88);
    check(position()==8192, "editor does not write into live audio state");
    tick(s,b,m);
    check(position()==(16383 | (88 << 14)), "latest mouse gesture per wheel");
    d.releaseEditorPitch();
    tick(s,b,m);
    check(position()==(8192 | (88 << 14)), "pitch springs back and mod stays");
    d.playPitch(0);
    d.playMod(127);
    m.addEvent(Midi::pitchWheel(2, 9700), 127);
    m.addEvent(Midi::controllerEvent(4, 1, 21), 252);
    tick(s,b,m);
    d.releaseEditorPitch();
    tick(s,b,m);
    check(position()==(9700 | (21 << 14)), "release does not cancel later host bend");
    d.playPitch(0);
    d.releaseEditorPitch();
    tick(s,b,m);
    check(position()==(9700 | (21 << 14)), "cancel before audio block");
    d.playPitch(16383);
    d.playMod(0);
    s.prepareToPlay(48000, 256);
    tick(s,b,m);
    check(position()==8192, "reset pending gestures on prepare");
    std::cout << "Pitch and modulation display and editor handoff OK" << std::endl;
    std::cout << "Held chord, sustain, poly/mono, release during switch, stop OK\n";
}

static void stressGenerator()
{
    using namespace blanda;
    Synth a, b;
    a.prepareToPlay(48000, 256);
    b.prepareToPlay(48000, 256);
    juce::Random rng(31);
    Selection pick;
    auto req = request({}, -1);
    float peak = 0, weakest = 0;
    double start = juce::Time::getMillisecondCounterHiRes();
    int hits[11]{};
    for (int i = 0; i < 120; ++i)
    {
        auto id = pick.choose(draw(rng, -1), req);
        ++hits[familyIndex(id)];
        a.newSound(id, true, (i % 3) == 0);
        auto wave = render(a, i % 2 ? 36 : 76, 175, true);
        juce::MidiBuffer off;
        off.addEvent(Midi::allNotesOff(1), 0);
        Buffer release(2, 256);
        tick(a, release, off);
        weakest = std::min(weakest, db(rms(wave)));
        peak = std::max(peak, wave.getMagnitude(0, wave.getNumSamples()));
    }
    std::cout << "All Types chord stress, RMS min " << weakest << ", peak " << peak
              << ", offline real-time ratio "
              << (juce::Time::getMillisecondCounterHiRes() - start) / (120. * 207 * 256 / 48) << std::endl;
    check(weakest > -65 && peak < 1, "All Types stress");
    for (int count : hits)
        check(count > 0, "All Types coverage");
    a.newSound(16777217);
    b.newSound(99999999);
    // Let compressor and limiter return to rest after the stress run.
    Buffer silence(2, 256);
    juce::MidiBuffer none;
    for (int i = 0; i < 600; ++i)
    {
        tick(a, silence, none);
        tick(b, silence, none);
    }
    for (auto id : {16777217, 99999999, 10000000})
    {
        a.newSound(id);
        b.newSound(id);
        auto x = render(a, 52, 520, true), y = render(b, 52, 520, true);
        auto delta = diff(x, y);
        std::cout << "Independent history " << id << " max delta " << delta << std::endl;
        if (delta > .00001f)
        {
            std::cout << "RMS " << rms(x) << " / " << rms(y) << "\n";
            for (int i = 0; i < 520 * 256; i += 4800)
            {
                float gap = 0;
                for (int k = i; k < std::min(520 * 256, i + 4800); ++k)
                    gap = std::max(gap, std::abs(x.getSample(0, k) - y.getSample(0, k)));
                std::cout << gap << " ";
            }
            std::cout << std::endl;
        }
        check(delta < .00001f, "history leaked into patch");
    }
}

static void heldDemo(const std::string &path)
{
    Synth s;
    s.prepareToPlay(48000, 256);
    Buffer b(2, 256), out(2, 3000 * 256);
    juce::MidiBuffer m;
    for (int i = 0; i < 3000; ++i)
    {
        if (i == 0)
        {
            s.newSound(12466032);
            for (int key : {48, 55, 62, 63})
                on(m, key, 0, 86);
        }
        if (i == 750)
            s.newSound(52853544);
        if (i == 1500)
            s.newSound(90246897);
        if (i == 2250)
            m.addEvent(Midi::allNotesOff(1), 0);
        tick(s, b, m);
        for (int c : {0, 1})
            out.copyFrom(c, i * 256, b, c, 0, 256);
    }
    save(out, path);
}
