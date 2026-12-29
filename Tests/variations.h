#pragma once
static constexpr int demoSeeds[]{241,2459,4029,5284,6377,7391,8379,9410,9962,11085};
static void variations(const std::string& path)
{
    for (int seed : demoSeeds)
    {
        Synth s;
        setup(s,seed);
        const auto& f = blanda::family(seed);
        const bool chord = f.hint == 2 || f.hint == 6 || f.hint == 7;
        auto b = render(s, f.hint == 0 ? 40 : chord ? 53 : 64, chord ? 1125 : 600, chord);
        std::cout << f.name << " " << seed << " RMS " << db(rms(b)) << " peak "
                  << db(b.getMagnitude(0,b.getNumSamples())) << "\n";
        save(b,path + std::to_string(seed));
    }
}

static void survey()
{
    Synth s;
    s.prepareToPlay(48000,256);
    juce::Random random(81041);
    for(const auto& f : blanda::bank)
    {
        float peak=0, minMono=0;
        std::vector<float> results;
        const bool chord=f.hint==2 || f.hint==3 || f.hint==7 || f.hint==6;
        for(int i=0;i<24;++i)
        {
            int seed=0;
            do {seed=10000000+random.nextInt(90000000);} while(&blanda::family(seed)!=&f);
            s.newSound(seed);
            auto b=render(s,f.hint==0?40:chord?53:64,chord?450:f.hint==4||f.hint==5?80:182,chord);
            juce::MidiBuffer release;
            release.addEvent(Midi::allNotesOff(1),0);
            Buffer end(2,256);
            tick(s,end,release);
            peak = std::max(peak,b.getMagnitude(0,b.getNumSamples()));
            float amp=rms(b);
            b.addFrom(0,0,b,1,0,b.getNumSamples());
            minMono=std::min(minMono,db(.5f*b.getRMSLevel(0,0,b.getNumSamples())/std::max(1e-8f,amp)));
            results.push_back(db(amp));
        }
        std::sort(results.begin(),results.end());
        std::cout << f.name << " RMS dBFS " << results.front() << " / " << results[12] << " / " << results.back()
                  << " maxPeak " << db(peak) << " mono " << minMono << std::endl;
        check(results.front()>-58,"quiet family");
    }
}

static void testRanges()
{
    Synth s;
    s.prepareToPlay(48000,256);
    const char* names[] = {"macro_unison","macro_texture","macro_bright","macro_move","chaos"};
    for (int i=0; i<5; ++i)
    {
        constexpr int seeds[] = {241,227,226,225,256};
        s.newSound(seeds[i]);
        check(s.getVTS().getRawParameterValue(names[i])->load()>.80f,"expanded recipe");
    }
    for(int seed : demoSeeds)
    {
        s.newSound(seed,true,true);
        for (auto id : names) set(s,id,1);
        set(s,"master_width",2);
        auto b=render(s,79,510,true);
        check(rms(b)>.0001f,"silent extreme");
        s.newSound(seed,true,true);
        set(s,"master_width",2);
        for (auto id : names) set(s,id,0);
        auto a=render(s,79,510,true);
        check(diff(a,b)>.001f,"flat macro range");
    }
    auto fm=[&](float width)
    {
        Synth t;
        setup(t,4029);
        set(t,"layer2_enabled",0);
        for (auto fx:{"drive_amount","reverb_mix","delay_mix","chorus_mix","phaser_mix"})
            set(t,fx,0);
        set(t,"macro_unison",width);
        auto b=render(t,64,180);
        b.addFrom(0,0,b,1,0,b.getNumSamples(),-1.f);
        return b.getRMSLevel(0,0,b.getNumSamples());
    };
    check(fm(0) < .000001f && fm(1) > .001f,"FM stereo spread");
    std::cout << "Macro range, high chord, FM stereo OK" << std::endl;
}
