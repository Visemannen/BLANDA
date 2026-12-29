// Alternate the two actual DLLs on one thread, without a clock pump or editor.
#define wmain checkOriginal
#include "vst3.cpp"
#undef wmain
#include <chrono>
#include <vector>
#include <algorithm>

static int probeRate=48000;
struct Instance
{
    HMODULE module{};
    IPluginFactory *factory{};
    IComponent *instrument{};
    IAudioProcessor *audio{};
    bool (*done)(){};
    int open(const wchar_t *path)
    {
    module = LoadLibraryW(path);
    if (!module)
        return 2;
    auto init = reinterpret_cast<bool (*)()>(GetProcAddress(module, "InitDll"));
    auto get = reinterpret_cast<IPluginFactory *(*)()>(GetProcAddress(module, "GetPluginFactory"));
    done = reinterpret_cast<bool (*)()>(GetProcAddress(module, "ExitDll"));
    if (!init || !get || !done || !init())
        return 3;
    factory = get();
    PClassInfo info{};
    if (!factory || factory->getClassInfo(0, &info) != kResultOk)
        return 4;
    if (factory->createInstance(info.cid, IComponent_iid, (void **)&instrument) != kResultOk)
        return 5;
    if (instrument->initialize(nullptr) != kResultOk)
        return 6;
    if (instrument->queryInterface(IAudioProcessor_iid, (void **)&audio) != kResultOk)
        return 7;
    ProcessSetup setup{kRealtime, kSample32, 512, double(probeRate)};
    if (audio->setupProcessing(setup) != kResultOk)
        return 8;
    instrument->activateBus(kAudio, kOutput, 0, true);
    instrument->activateBus(kEvent, kInput, 0, true);
    if (instrument->setActive(true) != kResultOk)
        return 9;
    audio->setProcessing(true);
    return 0;
    }
    void close()
    {
        audio->setProcessing(false);
        instrument->setActive(false);
        audio->release();
        instrument->terminate();
        instrument->release();
        factory->release();
        done();
        FreeLibrary(module);
    }
};
int wmain(int argc, wchar_t **argv)
{
    if(argc<3)return 1;
    if(argc==4)probeRate=std::wcstol(argv[3],nullptr,10);
    Instance p[2];
    for(int i=0;i<2;++i)
        if(p[i].open(argv[1+i]))return 2;
    auto latency=p[0].audio->getLatencySamples();
    if(latency!=p[1].audio->getLatencySamples() || (probeRate==48000 && latency!=4))return 2;
    if(p[0].module==p[1].module)return 3;
    std::cout<<"samples,blocks,old_us,new_us,old_p99,new_p99,latency_samples,old_over,new_over"<<std::endl;
    struct Trigger : Borrowed<IEventList>
    {
        int32 PLUGIN_API getEventCount() override {return 1;}
        tresult PLUGIN_API getEvent(int32, Event &e) override
        {
            e={};e.type=Event::kNoteOnEvent;e.sampleOffset=11;
            e.noteOn.pitch=40;e.noteOn.velocity=.83f;e.noteOn.noteId=1;
            return kResultOk;
        }
        tresult PLUGIN_API addEvent(Event &) override {return kNotImplemented;}
    } events;
    float samples[2][2][512]{};
    for(int size:{64,128,256,512})
    {
        std::vector<double> results[2];
        constexpr int blocks=6000;
        for(int i=-512;i<blocks;++i)
        {
            for(int order=0;order<2;++order)
            {
                const int j=(order+i+512)%2;
                float *channels[]{samples[j][0],samples[j][1]};
                AudioBusBuffers bus{};
                bus.numChannels=2;
                bus.channelBuffers32=channels;
                ProcessData data{};
                data.numOutputs=1; data.outputs=&bus;
                data.numSamples=size;
                if(i%128==0) data.inputEvents=&events;
                auto start=std::chrono::steady_clock::now();
                if(p[j].audio->process(data)!=kResultOk)return 4;
                auto end=std::chrono::steady_clock::now();
                if(i>=0)results[j].push_back(std::chrono::duration<double,std::micro>(end-start).count());
            }
            if(std::memcmp(samples[0],samples[1],sizeof(samples[0])))return 5;
        }
        for(auto &r:results)std::sort(r.begin(),r.end());
        std::cout<<size<<","<<blocks<<","<<results[0][blocks/2]<<","<<results[1][blocks/2]<<","<<results[0][blocks*99/100]<<","<<results[1][blocks*99/100]<<","<<latency;
        for(auto& r:results)std::cout<<","<<std::count_if(r.begin(),r.end(),[&](double t){return t>size*1.e6/probeRate;});
        std::cout<<std::endl;
    }
    p[1].close();p[0].close();
}
