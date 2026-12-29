#pragma once
// Shared render harness for the old and new 1.1 processors.
static constexpr int textures[] {10273,10290,10274,10292,10277};
static void textureClips(const std::string& path)
{
    for (int seed : {10273,10290,10274,10292,10277,8583,9800,11000})
    {
        const auto& f = blanda::family(seed);
        const int index = f.hint == 3 ? 0 : f.hint == 1 ? 1 : 2;
        check(f.engine[index] == blanda::Noise, "wrong family");
        for (int key : {48,60,0})
        {
            Synth s;
            setup(s,seed);
            if (index == 2) set(s,"layer3_enabled",1);
            if (key)
            {
                for (auto fx : {"drive_amount","reverb_mix","delay_mix","chorus_mix","phaser_mix"})
                    set(s,fx,0);
                set(s,"layer1_enabled",index==0);
                set(s,"layer2_enabled",index==1);
                set(s,"layer3_enabled",index==2);
            }
            auto b = render(s, key ? key : 53, key ? 300 : 1125, !key);
            std::cout << f.name << " " << seed << " " << key << " RMS " << db(rms(b))
                      << " peak " << db(b.getMagnitude(0,b.getNumSamples())) << "\n";
            save(b,path + std::to_string(seed) + "-" + std::to_string(key));
        }
    }
}

static void textureTests()
{
    const char* labels[] = {"AIR","BOW","GLS","PLS","REED"};
    for (int i=0; i<5; ++i)
    {
        int seed = textures[i];
        auto solo = [&](int key)
        {
            Synth s;
            setup(s, seed);
            set(s,"layer2_enabled",0);
            for (auto fx : {"drive_amount","reverb_mix","delay_mix","chorus_mix","phaser_mix"})
                set(s,fx,0);
            auto result = render(s,key,180);
            check(std::string(s.getDirector().getLayerEngineTag(0)) == labels[i],"texture type");
            return result;
        };
        auto low = solo(48), high = solo(60);
        check(diff(low,high) > .005f && diff(low,solo(48)) < .000001f, "texture key tracking / repeat");
        for (auto sr : {44100,48000,96000})
        {
            NoiseTextureEngine e;
            e.prepare(sr,64);
            e.randomize(blanda::layerSeedFor(seed,-1,0),3);
            e.setAttackRelease(.01f,.025f);
            e.setBPM(153.,true);
            e.setColour({1,1,1,1,1});
            e.setPitchBend(1.12246f);
            e.setModWheel(1);
            Buffer b(2,64);
            for (int key : {0,60,108,127})
            {
                e.noteOn(key,127);
                for (int k=0;k<200;++k)
                {
                    if (k==100) e.noteOff(0);
                    b.clear();
                    e.process(b,0,64);
                    for (int c=0;c<2;++c)
                        for (int j=0;j<64;++j)
                            check(std::isfinite(b.getSample(c,j)), "nonfinite texture");
                }
                check(e.isSilent(),"texture release");
            }
        }
    }
    Synth s,t;
    setup(s,10277);
    s.rollLayer(0,231365);
    juce::MemoryBlock state;
    s.getStateInformation(state);
    t.setStateInformation(state.getData(),int(state.getSize()));
    t.prepareToPlay(48000,256);
    check(diff(render(s,53,600,true),render(t,53,600,true)) < .00001f, "texture preset recall");
    std::cout << "Texture: five variants, keyboard, release, repeat and preset OK" << std::endl;
}
