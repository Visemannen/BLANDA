// Offline instrument exercises. No audio device and no MIDI port.
#include "PluginProcessor.h"
#include "DSP/Selector.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <string>
using namespace blanda;
using Synth=BlandaAudioProcessor;
using Midi=juce::MidiMessage;
static void run(Synth& synth, int f,Seed id,std::string name,bool dry,bool shortTake)
{
    synth.newSound(id);
    if(dry)for(auto key:{"reverb_mix","delay_mix","drive_amount","chorus_mix","phaser_mix"})
        synth.getVTS().getParameter(key)->setValueNotifyingHost(0);
    juce::AudioBuffer<float> buffer(2,240);
    juce::MidiBuffer m;
    std::ofstream out(name+".raw",std::ios::binary);
    int end=shortTake ? (f==6||f==8||f==9 ? 530 : 330) : f==6 ? 1850 : f==3 ? 1360 : 930;
    double energy=0;
    float peak=0,step=0,prev=0;
    for(int i=-42;i<end;i++)
    {
        m.clear();buffer.clear();
        auto note=[&](int at,int len,int n,int v){
            if(i==at)m.addEvent(Midi::noteOn(1,n,(juce::uint8)v),0);
            if(i==at+len)m.addEvent(Midi::noteOff(1,n),0);
        };
        if(shortTake)
        {
            int pitch=f==0?36:55;
            if(f==6||f==8||f==9)for(int n:{48,55,62})note(0,325,n,94);
            else {note(0,43,pitch,65);note(56,44,pitch+7,93);note(112,92,pitch+12,115);}
        }
        else if(f==7)
        {
            for(int n:{50,57,60,65}){note(0,244,n,62);note(327,227,n,112);}
        }
        else if(f==5)
        {
            int keys[]{52,59,64,67,62,59,55,52};
            for(int j=0;j<8;j++)note(j*65,j==7?130:33,keys[j],68+8*j);
        }
        else if(f==3)
        {
            for(int j=0;j<3;j++)
            {
                int n=j==0?48:72;
                note(j*368,83,n,89);note(j*368+92,83,n+3,108);note(j*368+184,141,n+7,96);
            }
        }
        else
        {
            for(int n:{48,55,64})note(0,548,n,78);
            for(int n:{45,52,60})note(500,548,n,91);
            for(int n:{50,57,65})note(1000,530,n,94);
        }
        synth.processBlock(buffer,m);
        if(i<0)continue;
        float lr[480];
        for(int j=0;j<240;j++)
        {
            float l=buffer.getSample(0,j),r=buffer.getSample(1,j);
            if(!shortTake && f==3 && i>=732)l=r=.5f*(l+r);
            lr[2*j]=l;lr[2*j+1]=r;
            energy+=l*l+r*r;
            peak=std::max(peak,std::max(std::abs(l),std::abs(r)));
            step=std::max(step,std::abs(l-prev));prev=l;
        }
        out.write((char*)lr,sizeof(lr));
    }
    if(!out || !(energy>0 && std::isfinite(energy)) || peak>=1)std::exit(2);
    std::cout<<name<<","<<f<<","<<id<<","<<10*std::log10(energy/(end*480))<<","<<peak<<","<<step<<std::endl;
}
int main(int argc,char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::ScopedNoDenormals no;
    if(argc==1)return 1;
    auto s=std::make_unique<Synth>();s->prepareToPlay(48000,240);
    std::string mode=argv[1];
    if(mode=="queue"){
        Selector picker;
        for(int family=0;family<11;++family)
        {
            auto req=request({},family);
            for(int j=0;j<9;j++){
                if(j)juce::Thread::sleep(j<6?50:550);
                bool ready=false;
                double start=juce::Time::getMillisecondCounterHiRes();
                auto id=picker.next(req,&ready);s->newSound(id);
                std::cout<<family<<","<<j<<","<<ready<<","<<id<<","<<juce::Time::getMillisecondCounterHiRes()-start<<std::endl;
                if(familyIndex(id)!=family)return 3;
            }
        }
        return 0;
    }
    if(mode=="triples"){
        juce::Random rng(6600357);
        for(int f=0;f<11;++f)
        {
            Selection pick;
            for(int n=0;n<30;n++){
                auto g=draw(rng,f);auto req=request({},f);
                screenCold(g,rng,req);
                run(*s,f,pick.choose(g,req),"take"+std::to_string(f)+"-"+std::to_string(n),false,true);
            }
        }
        return 0;
    }
    int f;Seed id;
    while(std::cin>>f>>id)for(int d:{0,1})
        run(*s,f,id,mode+std::to_string(f)+(d?"dry":"wet"),d!=0,false);
}
