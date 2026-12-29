#pragma once
#include "Landscape.h"

static void displayTests(const std::string &output = {})
{
    blanda::Landscape analyser;
    blanda::DisplayFeed feed;
    check(!feed.begin(256).frames,"closed display collected data");
    feed.setActive(true);
    Buffer b(2,2048);
    for(int sr:{44100,48000,96000,192000})
    {
        feed.sampleRate.store(float(sr));
        analyser.reset();
        auto writer=feed.begin(2048);
        for(int i=0;i<2048;++i)
        {
            float a=.5f*std::sin(float(juce::MathConstants<double>::twoPi*1000*i/sr));
            b.setSample(0,i,a);
            b.setSample(1,i,-a);
            writer[i]={};
            writer[i].channel[2]={a,a};
        }
        feed.publish(writer,b,1,3);
        analyser.mode=1;
        juce::MemoryOutputStream bytes;
        check(juce::Base64::convertFromBase64(bytes,analyser.next(feed)) && bytes.getDataSize()==459,"spectrum size");
        auto *p=static_cast<const uint8_t*>(bytes.getData());
        check(p[2]==3 && p[3]==p[5] && !p[4] && !p[6],"peak/markers");
        check(std::equal(p+11,p+123,p+235),"phase cancellation");
        int k=int(std::max_element(p+11,p+123)-(p+11));
        check(k>=58 && k<=62 && p[k+11]>205,"1 kHz peak");
    }
    check(!feed.begin(32768).frames,"overflow not dropped");
    analyser.reset();
    Synth synth;
    synth.prepareToPlay(48000,256);
    synth.newSound(38585692,true,true);
    synth.display.setActive(true);
    Buffer audio(2,256);
    juce::MidiBuffer midi;
    for(int mode=0;mode<3;++mode)
    {
        analyser.mode=mode;
        for(int source=0;source<4;++source)
        {
            analyser.focus=source;
            std::ofstream out;
            if(!output.empty())out.open(output+"/"+std::to_string(mode)+std::to_string(source)+".txt");
            for(int t=0;t<46;t++)
            {
                for(int block=0;block<12;++block)
                {
                    if(block==0 && t==0)on(midi,55,17,112);
                    if(block==0 && t==15)midi.addEvent(Midi::noteOff(1,55),135);
                    tick(synth,audio,midi);
                }
                auto packet=analyser.next(synth.display);
                if(packet.isEmpty()) continue;
                if(out.is_open())out<<packet<<"\n";
                juce::MemoryOutputStream bytes;
                check(juce::Base64::convertFromBase64(bytes,packet),"display wire");
                auto *p=static_cast<const uint8_t*>(bytes.getData());
                check(bytes.getDataSize()==size_t(mode==0?123:mode==1?459:11) && p[0]==mode && p[1]==source,"mode/focus");
                if(t==0) check((p[2]&1) && p[3] && p[4] && p[5] && p[6],"missing attack/layer");
                if(t==15)check(p[2]&2,"missing release");
            }
        }
    }
    check(synth.getLatencySamples()==4,"display changed latency");
    synth.display.setActive(false);
    check(!synth.display.begin(256).frames,"capture after close");
    // Identical blocks through a separate instance. Exercise wrapping, MIDI
    // slice boundaries and an intentionally stalled editor.
    Synth a,b2;
    for (auto *s : {&a,&b2})
    {
        s->prepareToPlay(48000,2048);
        s->newSound(93755332,true,true);
    }
    for (int k=0;k<200;++k)
    {
        const int n=1+(k*131)%2048;
        Buffer x(2,n),y(2,n);
        b2.display.setActive(k%10!=0);
        for (auto *s : {&a,&b2})
        {
            if(k%11==0) on(midi,55,n/3);
            if(k%11==7)midi.addEvent(Midi::allNotesOff(1),n/2);
            tick(*s,s==&a?x:y,midi);
        }
        for(int ch=0;ch<2;++ch)
            check(!std::memcmp(x.getReadPointer(ch),y.getReadPointer(ch),n*sizeof(float)),"display altered audio");
        if(k%40==39)b2.display.discard();
    }
    std::cout<<"Display 3x4, phase, pitch, MIDI, latency and wrap OK"<<std::endl;
}
