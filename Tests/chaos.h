#pragma once

// Same note, velocity, warm-up and gate used in the approved sketch.
static Buffer chaosNote(int seed, float knob, bool classic, bool dry = false, bool alternateFX = false, bool previousFx = false)
{
    Synth s;
    s.newSound(seed);
    if (classic || previousFx)
    {
        auto old = s.snapshot();
        if (classic) old.removeProperty("chaosModel", nullptr);
        if (previousFx) old.removeProperty("fxModel", nullptr);
        s.restore(old);
    }
    check(int(s.snapshot()["fxModel"]) == (previousFx ? 0 : 1), "FX state migration");
    set(s, "chaos", knob);
    check(int(s.snapshot()["chaosModel"]) == (classic ? 0 : 1), "automation changed CHAOS model");
    if (dry)
    {
        for (auto id : {"macro_move","layer2_enabled","layer3_enabled","drive_amount",
                        "phaser_mix","delay_mix","reverb_mix","chorus_mix"}) set(s, id, 0);
        if (alternateFX)
            for (auto id : {"delay_feedback","delay_time","reverb_size","chorus_depth"}) set(s, id, 1);
    }
    s.prepareToPlay(48000, 256);
    int note = blanda::familyIndex(seed) == 0 ? 40 : 60;
    Buffer b(2, 256), out(2, 540 * 256);
    juce::MidiBuffer midi;
    for (int i = -24; i < 540; ++i)
    {
        if (i == 0) on(midi, note);
        if (i == 380) midi.addEvent(Midi::noteOff(1, note), 0);
        tick(s, b, midi);
        if (i >= 0)
            for (int ch : {0, 1}) out.copyFrom(ch, i * 256, b, ch, 0, 256);
    }
    return out;
}

static void chaosTest()
{
    Synth s;
    check(int(s.snapshot()["fxModel"]) == 1, "new instance FX");
    s.loadSeedOnly(1377, false);
    check(int(s.snapshot()["fxModel"]) == 0, "legacy FX");
    s.rollEffects(12345);
    check(int(s.snapshot()["fxModel"]) == 1, "FX opt-in");
    s.undo();
    check(int(s.snapshot()["fxModel"]) == 0, "FX undo");
    check(int(s.snapshot()["chaosModel"]) == 0, "legacy seed");
    s.editChaos(.92f);
    check(int(s.snapshot()["chaosModel"]) == 1, "manual CHAOS edit");
    juce::MemoryBlock state;
    s.getStateInformation(state);
    s.undo();
    check(int(s.snapshot()["chaosModel"]) == 0, "undo CHAOS model");
    s.setStateInformation(state.getData(), int(state.getSize()));
    check(int(s.snapshot()["chaosModel"]) == 1, "CHAOS model recall");
    for (float v : {0.f, .25f, .5f})
        check(diff(chaosNote(1377, v, true), chaosNote(1377, v, false)) == 0, "lower half changed");
    for (int seed : {1377, 68236569, 12466032, 77353007, 73279783})
    {
        auto dry = chaosNote(seed, 1, false, true);
        auto old = chaosNote(seed, 1, true, true);
        check(diff(dry, chaosNote(seed, 1, false, true, true)) < .000001f, "closed send leaked");
        // Compare spectral balance after cancelling level. First differences
        // weight high frequencies more strongly than the fundamental.
        auto brightness = [](const Buffer &b)
        {
            double hf = 0, total = 0;
            auto x = b.getReadPointer(0);
            for (int i = 1; i < 380*256; ++i)
            {
                hf += (x[i]-x[i-1])*(x[i]-x[i-1]);
                total += x[i]*x[i];
            }
            return std::sqrt(hf / total);
        };
        const double change = brightness(dry) / brightness(old);
        std::cout << "CHAOS " << seed << " solo L1, WOBBLE=0 FX=0, relative HF " << change << std::endl;
        check(std::isfinite(change) && std::abs(change - 1) > .001, "no dry timbre change");
    }
    for (double rate : {44100., 48000., 96000.})
    {
        Synth a;
        a.newSound(12466032, true, true);
        for (auto id : {"drive_amount","delay_mix","delay_feedback","phaser_mix","chorus_mix",
                        "reverb_mix","bpm_sync","macro_move","chorus_depth"}) set(a, id, 1);
        a.prepareToPlay(rate, 1024);
        Buffer b(2, 1024);
        juce::MidiBuffer midi;
        for (int k = 40; k < 64; k += 3) on(midi, k, k, 127);
        for (int n = 0; n < 180; ++n)
        {
            set(a, "chaos", n < 100 ? 1.f : float(n % 2));
            tick(a, b, midi);
        }
    }
}

static void chaosClips(const std::string &dir)
{
    for (int seed : {1377, 68236569, 12466032, 77353007, 73279783})
    {
        auto path = dir + "/" + std::to_string(seed);
        save(chaosNote(seed, 1, false, false, false, true), path + "-prior");
        save(chaosNote(seed, .75f, false, false, false, true), path + "-prior75");
        save(chaosNote(seed, .38f, false, false, false, true), path + "-base");
        save(chaosNote(seed, .38f, false), path + "-current");
        save(chaosNote(seed, 1, true), path + "-old");
        save(chaosNote(seed, .75f, false), path + "-75");
        save(chaosNote(seed, 1, false), path + "-new");
        save(chaosNote(seed, 1, true, true), path + "-dryold");
        save(chaosNote(seed, 1, false, true), path + "-drynew");
    }
}
