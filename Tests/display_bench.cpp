#define NOMINMAX
// Standalone timing harness for the shared Release processor and its actual WebView2 editor.
// No device, audio output, DAW or user project is opened. Run one revision per process.
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <windows.h>
#include <tlhelp32.h>
#include <iostream>
#include <numeric>
#include <fstream>
#include <set>
#include <thread>
#include <chrono>
using Clock = std::chrono::steady_clock;
static void pump(int ms)
{
    auto until=Clock::now()+std::chrono::milliseconds(ms);
    do {
        MSG m;
        while(PeekMessage(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessage(&m);}
        Sleep(1);
    }while(Clock::now()<until);
}
struct Times { double host=0, web=0; int children=0; };
static Times cpu()
{
    Times result;
    std::set<DWORD> tree{GetCurrentProcessId()};
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    PROCESSENTRY32 e{};e.dwSize=sizeof(e);
    size_t n;
    do{
        n=tree.size();
        if(Process32First(snap,&e))do{
            if(tree.count(e.th32ParentProcessID))tree.insert(e.th32ProcessID);
        }while(Process32Next(snap,&e));
    }while(n!=tree.size());
    CloseHandle(snap);
    for(auto id:tree){
        auto handle=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,id);
        FILETIME a,b,k,u;
        if(handle && GetProcessTimes(handle,&a,&b,&k,&u)){
            auto seconds=[](FILETIME t){return ((uint64_t(t.dwHighDateTime)<<32)+t.dwLowDateTime)*1.e-7;};
            double t=seconds(k)+seconds(u);
            if(id==GetCurrentProcessId())result.host=t;
            else {result.web+=t;result.children++;}
        }
        if(handle) CloseHandle(handle);
    }
    return result;
}
int main(int argc,char **argv)
{
    if(argc<2)return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    const bool old=std::string(argv[1])=="old";
    const bool paired=old || std::string(argv[1])=="paired";
    int seconds=argc>2 ? atoi(argv[2]):8;
    auto synth=std::make_unique<BlandaAudioProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::WebBrowserComponent *web=nullptr;
    auto js=[&](juce::String script){
        auto result=std::make_shared<juce::String>();
        web->evaluateJavascript(script,[result](auto r){if(auto* p=r.getResult())*result=p->toString();});
        for(int i=0;i<200 && result->isEmpty();i++)pump(5);
        return *result;
    };
    constexpr int N=256,rate=48000;
    synth->prepareToPlay(rate,N);
    synth->newSound(38585692,true,true);
    std::cout<<"phase,seconds,latency_samples,block_mean_us,block_p99_us,block_max_us,over_budget,host_pct_core,web_pct_core,children,frames,peak"<<std::endl;
    for(std::string phase:{"closed","terrain","layers","tails","freeze","idle","reclosed"}){
        if(paired && (phase=="layers"||phase=="tails"||phase=="freeze"))continue;
        if(phase=="terrain"){
            editor.reset(synth->createEditorIfNeeded());
            editor->setTopLeftPosition(-4000,0);
            editor->addToDesktop(juce::ComponentPeer::windowIsTemporary|juce::ComponentPeer::windowIgnoresKeyPresses);
            editor->setVisible(true);
            pump(2500);
            for(auto *child:editor->getChildren()) if(auto *p=dynamic_cast<juce::WebBrowserComponent*>(child))web=p;
            if(!web)return 3;
            auto status=js("String(!!document.querySelector('.scope-canvas'))+'_'+document.visibilityState");
            if(status!="true_visible"){std::cerr<<status<<std::endl;return 4;}
        }
        if(phase=="reclosed"){
            editor->setVisible(false); editor->removeFromDesktop(); editor.reset(); web=nullptr; pump(1400);
        }
        if(web && !old){
            if(phase=="layers"||phase=="tails")
                js("document.querySelector('.kl-mode[data-mode=\""+juce::String(phase=="layers"?"1":"2")+"\"]').click();'ok'");
            if(phase=="freeze"||(!paired && phase=="idle"))js("document.querySelector('.kl-freeze').click();'ok'");
            pump(300);
        }
        if(phase=="idle"){synth->newSound(93755332,true,true);pump(300);}
        std::atomic<bool> done{false},ready{false},go{false};
        const int count=rate*seconds/N;
        std::vector<double> us(count);
        float peak=0;
        std::ofstream file(std::string(argv[1])+"-"+phase+".raw",std::ios::binary);
        std::vector<float> output(2*N*count);
        std::thread audioThread{[&]{
            juce::ScopedNoDenormals no;
            juce::AudioBuffer<float> b(2,N);
            juce::MidiBuffer midi;midi.ensureSize(4096);
            HANDLE timer=CreateWaitableTimerEx(nullptr,nullptr,2,TIMER_ALL_ACCESS);
            auto base=Clock::now();
            for(int i=-375;i<count;i++){
                if(i==0){ready=true;while(!go.load())Sleep(1);base=Clock::now();}
                midi.clear();b.clear();
                if(phase!="idle"){
                    int step=(i+375)%188;
                    if(step==0)for(int note:{48,55,60,64}) midi.addEvent(juce::MidiMessage::noteOn(1,note,(juce::uint8)103),0);
                    if(step==130)midi.addEvent(juce::MidiMessage::allNotesOff(1),0);
                }
                auto start=Clock::now();
                synth->processBlock(b,midi);
                auto end=Clock::now();
                if(i>=0){
                    us[i]=std::chrono::duration<double,std::micro>(end-start).count();
                    peak=std::max(peak,b.getMagnitude(0,N));
                    for(int ch=0;ch<2;ch++)std::copy_n(b.getReadPointer(ch),N,output.data()+(2*i+ch)*N);
                }
                auto target=base+std::chrono::microseconds((i+1+(i<0?375:0))*int64_t(N)*1000000/rate);
                LARGE_INTEGER delay;delay.QuadPart=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-target).count()/100;
                if(delay.QuadPart<0){
                    if(timer){SetWaitableTimer(timer,&delay,0,nullptr,nullptr,FALSE);WaitForSingleObject(timer,50);}
                    else std::this_thread::sleep_until(target);
                }
            }
            if(timer)CloseHandle(timer);
            done=true;
        }};
        while(!ready.load())pump(4);
        auto frames=[&](){return web?js("String(document.querySelector('.scope-canvas').dataset.frames||0)").getIntValue():0;};
        int first=frames();
        Times a=cpu(); auto begin=Clock::now();go=true;
        while(!done.load())pump(3);
        double dt=std::chrono::duration<double>(Clock::now()-begin).count();
        Times b=cpu();audioThread.join();
        auto f=frames()-first;
        std::sort(us.begin(),us.end());
        std::cout<<phase<<","<<dt<<","<<synth->getLatencySamples()<<","<<std::accumulate(us.begin(),us.end(),0.)/count<<","<<us[count*99/100]<<","<<us.back()<<","<<std::count_if(us.begin(),us.end(),[](double x){return x>N*1e6/rate;})<<","<<(b.host-a.host)*100/dt<<","<<(b.web-a.web)*100/dt<<","<<b.children<<","<<f<<","<<peak<<std::endl;
        file.write((char*)output.data(),output.size()*sizeof(float));
    }
}