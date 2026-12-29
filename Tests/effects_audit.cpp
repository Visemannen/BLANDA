// Offline probes only. Never linked into the plugin.
#include "PluginProcessor.h"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <fstream>
#include <numeric>
using B = juce::AudioBuffer<float>;
using Synth = BlandaAudioProcessor;
using Clock = std::chrono::steady_clock;
constexpr double tau = 6.283185307179586;
void set(Synth &s, const char *name, float value)
{
    auto *p = s.getVTS().getParameter(name);
    p->setValueNotifyingHost(p->convertTo0to1(value));
}
void stats(std::string label, std::vector<double> &us, double budget)
{
    std::sort(us.begin(), us.end());
    auto n = us.size();
    std::cout << label << " mean% " << 100*std::accumulate(us.begin(),us.end(),0.)/n/budget
              << " p50% " << 100*us[n/2]/budget << " p99% " << 100*us[n*99/100]/budget
              << " max% " << 100*us.back()/budget << " late "
              << (us.end()-std::upper_bound(us.begin(),us.end(),budget)) << "/" << n << std::endl;
}
void synthTest(int rate, int block, int seed, int notes, float chaos, float uni, float width, int mode)
{
    Synth s;
    s.newSound(seed,true,notes==8);
    if (mode == 1)
        for (auto k : {"delay_mix","reverb_mix","drive_amount","chorus_mix","phaser_mix"}) set(s,k,0);
    set(s,"chaos",chaos);
    set(s,"macro_unison",uni);
    set(s,"master_width",width);
    s.prepareToPlay(rate,block);
    B b(2,block);
    juce::MidiBuffer midi;
    for (int i = 0; i < notes; ++i)
        midi.addEvent(juce::MidiMessage::noteOn(1,40+4*i,(juce::uint8)110),0);
    double sum=0, mid=0, peak=0;
    std::vector<double> us;
    for (int i=-128; i<1600; ++i)
    {
        if (mode==2 && i%10==0) s.newSound(i%20 ? 12466032 : 77353007);
        auto start=Clock::now();
        s.processBlock(b,midi);
        auto elapsed=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        if (i<0 || (mode==2 && i%10)) continue;
        us.push_back(elapsed);
        for (int j=0;j<block;++j)
        {
            double l=b.getSample(0,j), r=b.getSample(1,j);
            sum+=(l*l+r*r)*.5;
            mid+=.25*(l+r)*(l+r);
            peak=std::max({peak,std::abs(l),std::abs(r)});
        }
    }
    std::cout << rate << "/" << block << " seed " << seed << " notes " << notes << " chaos " << chaos
              << " uni " << uni << " width " << width << " peak " << peak << " mono dB " << 10*log10(mid/sum);
    stats(mode==1?" sendsOff":mode==2?" switch":" normal",us,1e6*block/rate);
}
double sink=0;
template <class F> void bench(const char *label, F f)
{
    B b(2,64), src(2,64);
    for(int i=0;i<64;i++)
        for(int c:{0,1}) src.setSample(c,i,float(.6*sin(i*.36+c)));
    std::vector<double> us;
    for(int i=-5;i<80;i++)
    {
        auto start=Clock::now();
        for(int j=0;j<64;j++)
        {
            for(int c:{0,1}) b.copyFrom(c,0,src,c,0,64);
            f(b); sink+=b.getSample(j%2,j);
        }
        if(i>=0) us.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
    }
    stats(label,us,1e6*4096/48000);
}
// Listening experiment: short input allpasses, one chain per side.
// Only used at 48 kHz, with the original dry signal routed around them.
struct Diffusion
{
    float z[2][4][421]{};
    int pos[2][4]{};
    void process(B &b)
    {
        constexpr int len[2][4]={{83,149,251,389},{97,163,269,419}};
        for(int c:{0,1})
            for(int k=0;k<4;k++)
            {
                auto &p=pos[c][k];
                auto *x=b.getWritePointer(c);
                const float g=k%2?.57f:-.61f;
                for(int i=0;i<b.getNumSamples();i++)
                {
                    float v=x[i]-g*z[c][k][p];
                    x[i]=g*v+z[c][k][p];
                    z[c][k][p]=v;
                    if(++p==len[c][k]) p=0;
                }
            }
    }
};
void unitCosts()
{
    bench("copy",[](B&){});
    for(float a:{0.f,1.f})
    {
        std::cout<<"wet "<<a<<std::endl;
        SaturationEffect sat; sat.prepare(48000,64);
        bench("drive",[&](B& b){sat.process(b,.64f*a,0);});
        if(a>0) bench("fold",[&](B& b){sat.process(b,.64f,.4f);});
        Delay echo; echo.prepare(48000,64);echo.setParameters(.31f,.6f,.46f*a,120,false,.6f,.55f);
        bench("echo",[&](B &b){echo.process(b);});
        ChorusEffect ch; ch.prepare(48000,64);ch.setParameters(.33f,.6f,8,.2f,.45f*a);
        bench("chorus",[&](B &b){ch.process(b);});
        PhaserEffect ph;ph.prepare(48000,64);ph.setParameters(.45f,.6f,.2f,.48f*a);
        bench("phaser",[&](B &b){ph.process(b);});
        ReverbEffect rev;rev.prepare(48000,64);rev.setParameters(.66f,.45f,.45f*a);
        bench("room",[&](B &b){rev.process(b);});
    }
    Diffusion d;
    bench("prototypeInput",[&](B &b){d.process(b);});
    std::cout<<"checksum "<<sink<<std::endl;
}
// Alternative quality settings for the isolated steady-state waveshaper.
struct Quality
{
    juce::dsp::Oversampling<float> os;
    explicit Quality(int stages): os(2, stages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,true,true)
    {os.initProcessing(64);}
    void process(B &b,float drive,float fold)
    {
        juce::dsp::AudioBlock<float> block(b);
        auto hi=os.processSamplesUp(block);
        for(size_t i=0;i<hi.getNumSamples();++i)
            for(int c:{0,1})
            {
                auto &x=hi.getChannelPointer(c)[i];
                x+=drive*(std::tanh((1+4*drive)*x)/(1+.65f*drive)-x);
                x+=fold*(.28f*std::sin(6*x)-x);
            }
        os.processSamplesDown(block);
    }
};
void distortion(float drive, float fold, int bin, int stages=0)
{
    constexpr int n=16384;
    Quality q(std::max(1,stages));
    SaturationEffect sat;sat.prepare(48000,64);
    B b(2,64);
    std::vector<float> x(n*2);
    for(int i=-n;i<n;i+=64)
    {
        for(int k=0;k<64;++k)
            for(int c:{0,1}) b.setSample(c,k,float(.8*sin(tau*bin*(i+k)/n)));
        if(stages) q.process(b,drive,fold); else sat.process(b,drive,fold);
        if(i>=0) std::copy_n(b.getReadPointer(0),64,x.data()+i);
    }
    juce::dsp::FFT(14).performFrequencyOnlyForwardTransform(x.data(),true);
    double h=0, other=0;
    for(int i=1;i<=n/2;++i)
        (i%bin ? other : h)+=double(x[i])*x[i];
    std::cout<<"tone "<<48000.*bin/n<<" drive "<<drive<<" fold "<<fold<<" residual dB "<<10*log10(other/h)<<std::endl;
}
void room(bool diffuse,float size,float damp)
{
    constexpr int sr=48000, n=sr*11;
    ReverbEffect r;r.prepare(sr,64);r.reset(diffuse);r.setParameters(size,damp,1);
    Diffusion d;
    B b(2,64);
    std::vector<double> x(n), e(n);
    double cross=0, ll=0, rr=0;
    for(int i=0;i<n;i+=64)
    {
        b.clear();
        if(!i) for(int c:{0,1}) b.setSample(c,0,1);
        if(diffuse) d.process(b);
        float dry[64];
        for(int k=0;k<64;++k) dry[k]=.5f*b.getSample(0,k);
        r.process(b);
        for(int k=0;k<64;++k)
        {
            x[i+k]=b.getSample(0,k)-dry[k];
            if(i>=4800 && i<48000)
            {
                double y=b.getSample(1,k);
                cross+=x[i+k]*y;ll+=x[i+k]*x[i+k];rr+=y*y;
            }
        }
    }
    double energy=0;
    for(int k=n-1;k>=0;k--) e[k]=energy+=x[k]*x[k];
    auto at=[&](double db){int k=0;while(k<n && e[k]>energy*pow(10.,db/10))++k;return k;};
    int first=0;while(first<n && std::abs(x[first])<1e-8)++first;
    std::cout<<"IR archivedPrototype "<<diffuse<<" size "<<size<<" damp "<<damp<<" first(ms) "<<first/48.
             <<" T30x2(s) "<<2.*(at(-35)-at(-5))/sr<<" corr "<<cross/sqrt(ll*rr)<<" NED";
    for(int offset:{0,50,100,200,400,800})
    {
        int a=first+48*offset, last=a+2400;
        double mean=std::accumulate(x.begin()+a,x.begin()+last,0.)/2400.;
        double sd=sqrt((e[a]-e[last])/2400.-mean*mean);
        int hit=0;
        for(int j=a;j<last;j++) hit+=std::abs(x[j]-mean)>sd;
        std::cout<<" "<<hit/(2400*.3173105);
    }
    std::cout<<std::endl;
}
void audition(bool diffuse)
{
    Synth s;
    s.newSound(68236569,false,false);
    for(auto k:{"reverb_mix","delay_mix","phaser_mix","chorus_mix","macro_move","chaos"})set(s,k,0);
    set(s,"layer1_rel",.08f);
    s.prepareToPlay(48000,64);
    B b(2,64),wet(2,64);
    juce::MidiBuffer midi;
    ReverbEffect r;r.prepare(48000,64);r.reset(!diffuse);r.setParameters(.66f,.45f,1);
    std::ofstream out(diffuse?"build/room-b.raw":"build/room-a.raw",std::ios::binary);
    for(int i=-100;i<3000;i++)
    {
        if(i==0)midi.addEvent(juce::MidiMessage::noteOn(1,65,(juce::uint8)110),0);
        if(i==57)midi.addEvent(juce::MidiMessage::noteOff(1,65),0);
        s.processBlock(b,midi);
        if(i<0)continue;
        // The shipping room now includes its own input diffusion.
        for(int c:{0,1})wet.copyFrom(c,0,b,c,0,64);
        r.process(wet);
        for(int j=0;j<64;j++)
            for(int c:{0,1})
            {
                float v=wet.getSample(c,j)-.5f*b.getSample(c,j);
                out.write(reinterpret_cast<char*>(&v),sizeof(v));
            }
    }
}
void peakScan(bool isolate=false)
{
    Synth s;
    s.prepareToPlay(48000,128);
    B b(2,128);
    juce::MidiBuffer midi;
    juce::dsp::Oversampling<float> meter(2,2,juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,true,false);
    meter.initProcessing(128);
    auto run=[&](int seed,int mode)
    {
        s.newSound(seed);
        if(mode==1 || mode==2)
        {
            set(s,"chaos",1);
            set(s,"macro_unison",1);
            set(s,"master_width",2);
        }
        if(mode==3) set(s,"macro_unison",1);
        if(mode==4) set(s,"master_width",2);
        if(mode==5) set(s,"chaos",1);
        if(mode==2)
            for(auto k:{"reverb_mix","delay_mix","phaser_mix","chorus_mix","drive_amount"})set(s,k,0);
        meter.reset();
        midi.addEvent(juce::MidiMessage::allSoundOff(1),0);
        for(int i=0;i<96;i++)s.processBlock(b,midi);
        int voices=blanda::familyIndex(seed)==0?1:4;
        for(int i=0;i<voices;i++) midi.addEvent(juce::MidiMessage::noteOn(1,40+4*i,(juce::uint8)110),0);
        double total=0,mid=0;
        float peak=0,high=0;
        int clips=0;
        for(int i=0;i<1728;i++)
        {
            s.processBlock(b,midi);
            juce::dsp::AudioBlock<float> audio(b);
            auto up=meter.processSamplesUp(audio);
            for(int c:{0,1})
                for(size_t j=0;j<up.getNumSamples();j++)high=std::max(high,std::abs(up.getChannelPointer(c)[j]));
            for(int j=0;j<128;j++)
            {
                float l=b.getSample(0,j),r=b.getSample(1,j);
                peak=std::max({peak,std::abs(l),std::abs(r)});
                clips+=(std::abs(l)>=1)+(std::abs(r)>=1);
                total+=(l*l+r*r)*.5;
                mid+=(l+r)*(l+r)*.25;
            }
        }
        std::cout<<"scan "<<seed<<" family "<<blanda::familyIndex(seed)<<" mode "<<mode
                 <<" peak "<<peak<<" FIR4 "<<high<<" rail "<<clips<<" mono "<<10*log10(mid/total)<<std::endl;
    };
    if(!isolate)run(12466032,2);
    juce::Random rng(11229);
    int counts[11]{},n=0;
    while(n<110)
    {
        int seed=10000000+rng.nextInt(90000000), f=blanda::familyIndex(seed);
        if(counts[f]>=10) continue;
        counts[f]++;n++;
        if(isolate){run(seed,3);run(seed,4);run(seed,5);}
        else {run(seed,0);run(seed,1);}
    }
}
void motionChecks()
{
    // Sign crossings on the return of a sustained 1 kHz test signal.
    for(int kind=0;kind<5;kind++)
    {
        B b(2,64);
        Delay delay;
        ChorusEffect chorus;
        PhaserEffect phase;
        chorus.prepare(48000,64);
        delay.prepare(48000,64);
        phase.prepare(48000,64);
        delay.setParameters(.31f,0,1,120,false,kind==0?1.f:2.65f,.5f);
        chorus.setParameters(.25f,.6f,8,0,1);
        phase.setParameters(kind==3?.6f:5.f,kind==3?.6f:.95f,.25f,.5f);
        double prev=0,last=0,lo=1e9,hi=-1e9,power=0,minRms=1,maxRms=0;
        for(int i=0;i<480000;i+=64)
        {
            for(int j=0;j<64;j++)
                for(int c:{0,1})b.setSample(c,j,float(.5*sin((i+j)*tau/48)));
            if(kind<2) delay.process(b);
            else if(kind==2) chorus.process(b);
            else phase.process(b);
            if(i<48000)continue;
            for(int j=0;j<64;j++)
            {
                double x=b.getSample(0,j);
                if(kind<2) x-=float(.5*sin((i+j)*tau/48));
                power+=x*x;
                if(prev<0 && x>=0)
                {
                    double t=i+j-x/(x-prev);
                    if(last>0)
                    {
                        double cents=1200*log2(48/(t-last));
                        lo=std::min(lo,cents);hi=std::max(hi,cents);
                    }
                    last=t;
                }
                prev=x;
                if((i+j+1)%480==0)
                {
                    double rms=sqrt(power/480);
                    minRms=std::min(minRms,rms);maxRms=std::max(maxRms,rms);
                    power=0;
                }
            }
        }
        if(kind<3)std::cout<<"motion "<<kind<<" cents "<<lo<<" "<<hi<<std::endl;
        else std::cout<<"phaser "<<kind<<" range dB "<<20*log10(maxRms/minRms)<<std::endl;
    }
    // Same setup as the time benchmark, including warm-up and initial phase.
    Synth s;
    s.newSound(12466032);
    for(auto k:{"reverb_mix","delay_mix","phaser_mix","chorus_mix","drive_amount"})set(s,k,0);
    set(s,"chaos",1);set(s,"macro_unison",1);set(s,"master_width",2);
    s.prepareToPlay(48000,128);
    B b(2,128);
    juce::MidiBuffer midi;
    for(int i=0;i<4;i++)midi.addEvent(juce::MidiMessage::noteOn(1,40+4*i,(juce::uint8)110),0);
    juce::dsp::Oversampling<float> meter(2,2,juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,true,false);
    meter.initProcessing(128);
    int rail=0;float peak=0;
    for(int i=0;i<1728;i++)
    {
        s.processBlock(b,midi);
        juce::dsp::AudioBlock<float> audio(b);
        auto up=meter.processSamplesUp(audio);
        for(int c:{0,1})
        {
            for(int j=0;j<128;j++)rail+=std::abs(b.getSample(c,j))>=1;
            for(size_t j=0;j<up.getNumSamples();j++)peak=std::max(peak,std::abs(up.getChannelPointer(c)[j]));
        }
    }
    std::cout<<"cold pad rail "<<rail<<" FIR4 "<<peak<<std::endl;
}
int main(int argc,char**)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::ScopedNoDenormals no;
    std::cout<<std::fixed<<std::setprecision(4);
    if(argc>3){ peakScan(true);return 0; }
    if(argc>2){ motionChecks();return 0; }
    if(argc>1)
    {
        for(int stages:{1,2,3})
        {
            Quality q(stages);
            std::cout<<"factor "<<(1<<stages)<<" latency "<<q.os.getLatencyInSamples()<<std::endl;
            bench("constantFold",[&](B &b){q.process(b,1,.62f);});
            for(int bin:{341,1889,3103})distortion(1,.62f,bin,stages);
        }
        audition(false);
        audition(true);
        peakScan();
        return 0;
    }
    unitCosts();
    for(auto sr:{44100,48000,96000})
        for(auto block:{64,128,256})
        {
            synthTest(sr,block,12466032,8,1,1,1.3f,0);
            if(block==64) synthTest(sr,block,12466032,4,.38f,.5f,1,2);
        }
    for(int seed:{1377,68236569,12466032,77353007,73279783})
    {
        int notes=seed==1377?1:4;
        synthTest(48000,128,seed,notes,.38f,.5f,1,0);
        synthTest(48000,128,seed,notes,1,1,2,0);
        synthTest(48000,128,seed,notes,1,1,2,1);
    }
    for(int bin:{341,1889,3103})
    {
        distortion(0,0,bin);
        distortion(.45f,0,bin);
        distortion(1,0,bin);
        distortion(1,.62f,bin);
        distortion(1,.54f,bin);
    }
    for(float size:{.1f,.66f,.95f})
        for(bool diff:{false,true}) room(diff,size,.45f);
}
