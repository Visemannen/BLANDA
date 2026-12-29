#pragma once
static void effectsTest()
{
    for (int sr : {44100,48000,96000})
    {
        SaturationEffect drive;
        drive.prepare(sr,64);
        check(drive.latency() == 4, "new FX latency");
        drive.reset(true);
        check(drive.latency() == 4, "legacy FX latency");
        StereoMaster master;
        master.prepare(sr,64);
        for (int i=0; i<50000; ++i)
        {
            float peak = i / 2000.f;
            const auto v = peak * master.linkedGain(peak);
            check(v >= 0 && v <= .891252f, "linked peak ceiling");
        }
        Delay left, right, alt;
        for (auto *d : {&left,&right,&alt})
        {
            d->prepare(sr,64);
            d->reset(false, d == &alt ? 10001 : 10000);
            d->setParameters(.1f,.6f,1,120,false,2.65f,.7f);
        }
        Buffer a(2,64), b(2,64), c(2,64);
        float different = 0;
        for (int n=0; n<sr; n+=64)
        {
            a.clear();
            if (!n) a.setSample(0,0,1);
            b.makeCopyOf(a,true);
            c.makeCopyOf(a,true);
            left.process(a); right.process(b); alt.process(c);
            check(diff(a,b)==0, "motor seed mismatch");
            different = std::max(different, diff(a,c));
        }
        check(different > .0001f, "identical motors");
        ReverbEffect room;
        PhaserEffect phaser;
        room.prepare(sr,64);
        phaser.prepare(sr,64);
        room.setParameters(.66f,.45f,.5f);
        phaser.setParameters(.6f,.5f,.2f,.5f);
        a.clear();
        a.setSample(0,0,1);
        phaser.process(a);
        room.process(a);
        room.setParameters(.66f,.45f,0);
        phaser.setParameters(.6f,.5f,.2f,0);
        for (int n=0;n<sr*17;n+=64)
        {
            a.clear();
            phaser.process(a);
            room.process(a);
        }
        room.setParameters(.66f,.45f,.5f);
        phaser.setParameters(.6f,.5f,.2f,.5f);
        for(int n=0;n<sr/5;n+=64)
        {
            a.clear();
            phaser.process(a);
            room.process(a);
            check(a.getMagnitude(0,64)==0, "stale effect after wake");
        }
        Synth s;
        s.newSound(12466032,true,true);
        s.prepareToPlay(sr,64);
        juce::MidiBuffer midi;
        on(midi,52);
        for(int i=0; i<2000; ++i)
        {
            if (i%7 == 0)
                for(auto id: {"reverb_size","reverb_mix","layer1_lp","layer2_hp","phaser_mix",
                              "delay_time","delay_feedback","chorus_mix","drive_amount","chaos"})
                    set(s,id,float(i%2));
            if (i%73==0) on(midi,48+i%19);
            tick(s,a,midi);
            check(a.getMagnitude(0,64) < .891252f, "master bound during automation");
        }
    }
    std::cout << "FX latency, motor seeds, sleep/wake, linked peaks, automation OK" << std::endl;
}
