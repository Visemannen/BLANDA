#pragma once

static void layerRollTests()
{
    using namespace blanda;
    // Every reachable route must have exactly two different free engines.
    for (int bits = 0; bits < 512; ++bits)
    {
        LayerRoutes route{bits};
        if (!route.valid()) continue;
        for (int i = 0; i < 3; ++i)
        {
            int choices = 0;
            for (int n = 0; n < 32; ++n)
            {
                auto next = route.next(i, n);
                check(next.valid() && next.slot(i) != route.slot(i), "engine did not switch");
                choices |= 1 << next.slot(i);
                for (int j = 0; j < 3; ++j)
                    if (i != j) check(next.field(j) == route.field(j), "other route changed");
            }
            check(choices && (choices & (choices - 1)), "missing engine choice");
        }
    }

    auto synth = std::make_unique<Synth>();
    auto& p = *synth;
    p.prepareToPlay(48000, 256);
    p.display.setActive(true);
    Buffer b(2, 256);
    juce::MidiBuffer midi;
    p.newSound(142130391, true, true);
    for (int key : {48, 55, 60}) on(midi, key);
    tick(p, b, midi);
    p.display.discard();
    for (int n = 0; n < 60; ++n)
    {
        int i = (n / 5) % 3;
        const auto before = p.snapshot();
        const auto old = p.layerRoutes().apply(arrangement(p.exactSeed()));
        // Repeated random numbers must still change engine.
        p.rollLayer(i, 100000000 + n / 2);
        const auto next = p.layerRoutes().apply(arrangement(p.exactSeed()));
        check(old.engine[i] != next.engine[i], "repeated layer");
        const auto after = p.snapshot();
        auto id = "layer" + juce::String(i + 1) + "_";
        for (auto child : before)
        {
            auto name = child["id"].toString();
            if (name.startsWith(id) && name != id+"vol" && name != id+"pan" && name != id+"enabled")
                continue;
            check(float(child["value"]) == float(after.getChildWithProperty("id",name)["value"]),
                  "local roll leaked");
        }
        double energy = 0;
        for (int block = 0; block < 16; ++block)
        {
            tick(p, b, midi);
            p.display.consume([&](auto w, int count) {
                for (int j = 0; j < count; ++j)
                {
                    auto x = w[j].channel[i + 1];
                    energy += x.l*x.l + x.r*x.r;
                }
            });
        }
        check(energy > 0 && std::isfinite(energy), "held layer went silent");
    }
    const auto saved = p.snapshot();
    p.baseSeed(1377, true);
    check(p.layerRoutes().bits == 0 && !p.snapshot().hasProperty("layerRoutes"), "base reset");
    p.undo();
    check(p.snapshot().isEquivalentTo(saved), "route undo");
    p.redo();
    check(p.layerRoutes().bits == 0, "route redo");
    auto legacy = saved.createCopy();
    legacy.removeProperty("layerRoutes", nullptr);
    p.restore(legacy);
    check(!p.layerRoutes().bits && p.exactSeed(0) >= 0, "legacy variation");
    for (int mask = 1; mask <= 7; ++mask)
    {
        p.setOptions({});
        p.newSound(142130391, true, true);
        p.rollLayer(1, 142130398);
        juce::var options(new juce::DynamicObject());
        for (int i = 0; i < 3; ++i)
            options.getDynamicObject()->setProperty("holdL" + juce::String(i+1), bool(mask & (1 << i)));
        p.setOptions(juce::JSON::toString(options, true));
        const auto initial = p.snapshot();
        const auto routes = p.layerRoutes();
        for (int i = 0; i < 3; ++i)
            if (mask & (1 << i)) p.rollLayer(i, 999999999);
        check(initial.isEquivalentTo(p.snapshot()), "locked local roll");
        p.newSound(1377, false, false);
        const auto rolled = p.snapshot();
        check(p.exactSeed() == 142130391, "lock changed base");
        for (int i = 0; i < 3; ++i)
        {
            bool held = (mask & (1 << i)) != 0;
            check((routes.slot(i) == p.layerRoutes().slot(i)) == held, "incorrect lock routing");
            if (!held) continue;
            const auto prefix = "layer" + juce::String(i+1) + "_";
            for (auto child : initial)
                if (child["id"].toString().startsWith(prefix))
                    check(child.isEquivalentTo(rolled.getChildWithProperty("id", child["id"])), "locked control");
        }
        check(p.layerRoutes().valid(), "duplicate route");
        if (mask == 7) check(initial.isEquivalentTo(rolled), "all locked");
        else
        {
            p.undo();
            check(p.snapshot().isEquivalentTo(initial), "lock group undo");
            p.redo();
            check(p.snapshot().isEquivalentTo(rolled), "lock group redo");
        }
        p.setOptions({});
        p.newSound(1377);
        check(p.exactSeed() == 1377 && !p.layerRoutes().bits, "unlock restores full roll");
    }
    std::cout << "All seven layer lock combinations, local guard, grouped undo and redo OK\n";
    std::cout << "Layer routes, held chord, mixer isolation, undo, redo and legacy recall OK\n";
}
