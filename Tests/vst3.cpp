// Minimal Windows host probe for the actual packaged instrument.
#define NOMINMAX
#include <windows.h>
#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivstevents.h>
#include <iostream>
#include <cmath>
#include <string>
#include <pluginterfaces/base/ibstream.h>
#include <pluginterfaces/vst/ivstparameterchanges.h>

using namespace Steinberg;
using namespace Steinberg::Vst;
template <typename I> struct Borrowed : I
{
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void **out) override
    {
        *out = nullptr;
        return kNoInterface;
    }
};
struct State : Borrowed<IBStream>
{
    std::string bytes;
    int64 cursor = 0;
    tresult PLUGIN_API read(void *dst, int32 n, int32 *done) override
    {
        int32 size = std::min(n, int32(bytes.size() - cursor));
        memcpy(dst, bytes.data() + cursor, size);
        cursor += size;
        if (done)
            *done = size;
        return size > 0 ? kResultOk : kResultFalse;
    }
    tresult PLUGIN_API write(void *src, int32 n, int32 *done) override
    {
        bytes.resize(std::max(bytes.size(), size_t(cursor + n)));
        memcpy(bytes.data() + cursor, src, n);
        cursor += n;
        if (done)
            *done = n;
        return kResultOk;
    }
    tresult PLUGIN_API seek(int64 pos, int32 mode, int64 *out) override
    {
        auto next = pos + (mode == kIBSeekSet ? 0 : mode == kIBSeekCur ? cursor : int64(bytes.size()));
        if (next < 0 || next > int64(bytes.size()))
            return kInvalidArgument;
        cursor = next;
        if (out)
            *out = cursor;
        return kResultOk;
    }
    tresult PLUGIN_API tell(int64 *out) override
    {
        *out = cursor;
        return kResultOk;
    }
    bool contains(const std::string &key, int value)
    {
        const auto token = "id=\"" + key + "\" value=\"";
        auto pos = bytes.find(token);
        return pos != std::string::npos && std::stod(bytes.substr(pos + token.size())) == value;
    }
};
struct Point : Borrowed<IParamValueQueue>
{
    ParamID id = 0;
    double v = 0;
    void assign(const char *name, double value)
    {
        id = 0;
        while (*name)
            id = id * 31 + *name++;
        id &= 0x7fffffff;
        v = value;
    }
    ParamID PLUGIN_API getParameterId() override { return id; }
    int32 PLUGIN_API getPointCount() override { return 1; }
    tresult PLUGIN_API getPoint(int32, int32 &offset, ParamValue &value) override
    {
        offset = 0;
        value = v;
        return kResultOk;
    }
    tresult PLUGIN_API addPoint(int32, ParamValue, int32 &) override { return kNotImplemented; }
};
struct Changes : Borrowed<IParameterChanges>
{
    Point points[7];
    int32 count = 7;
    int32 PLUGIN_API getParameterCount() override { return count; }
    IParamValueQueue *PLUGIN_API getParameterData(int32 i) override { return &points[i]; }
    IParamValueQueue *PLUGIN_API addParameterData(const ParamID &, int32 &) override { return nullptr; }
};
struct Notes final : IEventList
{
    int32 PLUGIN_API getEventCount() override { return 1; }
    tresult PLUGIN_API getEvent(int32 index, Event &e) override
    {
        if (index != 0)
            return kInvalidArgument;
        e = {};
        e.type = Event::kNoteOnEvent;
        e.sampleOffset = 143;
        e.noteOn.pitch = 40;
        e.noteOn.velocity = .83f;
        e.noteOn.noteId = 1;
        return kResultOk;
    }
    tresult PLUGIN_API addEvent(Event &) override { return kNotImplemented; }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID id, void **out) override
    {
        if (!memcmp(id, IEventList_iid, 16) || !memcmp(id, FUnknown_iid, 16))
        {
            *out = this;
            return kResultOk;
        }
        *out = nullptr;
        return kNoInterface;
    }
};
static int checkPlugin(const wchar_t* path, bool sweep, State* fromPrevious=nullptr, State* capture=nullptr)
{
    auto module = LoadLibraryW(path);
    if (!module)
        return 2;
    auto init = reinterpret_cast<bool (*)()>(GetProcAddress(module, "InitDll"));
    auto get = reinterpret_cast<IPluginFactory *(*)()>(GetProcAddress(module, "GetPluginFactory"));
    auto done = reinterpret_cast<bool (*)()>(GetProcAddress(module, "ExitDll"));
    if (!init || !get || !done || !init())
        return 3;
    auto *factory = get();
    PClassInfo info{};
    if (!factory || factory->getClassInfo(0, &info) != kResultOk)
        return 4;
    IComponent *instrument = nullptr;
    if (factory->createInstance(info.cid, IComponent_iid, (void **)&instrument) != kResultOk)
        return 5;
    if (instrument->initialize(nullptr) != kResultOk)
        return 6;
    IAudioProcessor *audio = nullptr;
    if (instrument->queryInterface(IAudioProcessor_iid, (void **)&audio) != kResultOk)
        return 7;
    State initial;
    if(fromPrevious && instrument->getState(&initial)!=kResultOk)return 20;
    ProcessSetup setup{kRealtime, kSample32, 512, 48000};
    if (audio->setupProcessing(setup) != kResultOk)
        return 8;
    instrument->activateBus(kAudio, kOutput, 0, true);
    instrument->activateBus(kEvent, kInput, 0, true);
    if (instrument->setActive(true) != kResultOk)
        return 9;
    audio->setProcessing(true);
    float samples[2][512]{};
    float *channels[]{samples[0], samples[1]};
    AudioBusBuffers bus{};
    bus.numChannels = 2;
    bus.channelBuffers32 = channels;
    Notes events;
    ProcessData data{};
    data.numOutputs = 1;
    data.outputs = &bus;
    data.numSamples = 512;
    data.inputEvents = &events;
    if (audio->process(data) != kResultOk)
        return 10;
    float peak = 0;
    for (auto &channel : samples)
        for (int i = 0; i < 512; ++i)
        {
            if (!std::isfinite(channel[i]) || (i < 143 && channel[i] != 0))
                return 11;
            peak = std::max(peak, std::abs(channel[i]));
        }
    if (std::string(info.name) != "BLANDA") return 16;
    std::cout << info.name << " VST3 peak " << peak << ", latency " << audio->getLatencySamples()
              << std::endl;
    Changes changes;
    data.inputParameterChanges = &changes;
    data.inputEvents = nullptr;
    if (sweep)
    {
        // Channel 1 in the bundled JUCE VST3 wrapper. Exercise both controllers
        // every block while the first note sounds. No editor or real-time waits.
        changes.count = 2;
        changes.points[0].id = 0x6d636d00 + 129; // Pitch bend
        changes.points[1].id = 0x6d636d00 + 1;   // Modulation
        auto cpuTicks = []() -> uint64_t
        {
            FILETIME start{}, end{}, kernel{}, user{};
            if (!GetThreadTimes(GetCurrentThread(), &start, &end, &kernel, &user)) return 0;
            return ((uint64_t(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime)
                 + ((uint64_t(user.dwHighDateTime) << 32) | user.dwLowDateTime);
        };
        constexpr int blocks = 4096;
        uint64_t checksum = 14695981039346656037ull;
        const auto start = cpuTicks();
        for (int block = 0; block < blocks; ++block)
        {
            changes.points[0].v = std::abs((block % 256) - 128) / 128.;
            changes.points[1].v = (block % 128) / 127.;
            bus.silenceFlags = 0;
            if (audio->process(data) != kResultOk) return 17;
            for (const auto &channel : samples)
                for (float sample : channel)
                {
                    if (!std::isfinite(sample)) return 18;
                    uint32 bits{};
                    memcpy(&bits, &sample, sizeof(bits));
                    checksum = (checksum ^ bits) * 1099511628211ull;
                }
        }
        const auto end = cpuTicks();
        if (end <= start) return 19;
        std::cout << "Wheels " << blocks << " blocks, stereo checksum " << checksum
                  << ", thread us/block (including checksum) " << (end - start) * .1 / blocks << "\n";
        changes.count = 7;
    }
    State saved;
    for (int id : {0, 1, 9999999, 10000000, 16777215, 16777216, 16777217, 99999998, 99999999,100000000,100000001,999999998,999999999,99999998})
    {
        int low = id % 10000000, bank = id / 10000000 % 10, high = id / 100000000;
        changes.points[5].assign("seed_high",high/9.);
        changes.points[6].assign("layer1_seed_high",high/9.);
        changes.points[4].assign("chaos", id % 2);
        changes.points[0].assign("seed", low / 9999999.);
        changes.points[1].assign("seed_bank", bank / 9.);
        changes.points[2].assign("layer1_seed", (low + 1) / 10000000.);
        changes.points[3].assign("layer1_seed_bank", bank / 9.);
        if (audio->process(data) != kResultOk)
            return 13;
        State state;
        if (instrument->getState(&state) != kResultOk || !state.contains("seed", low) ||
            !state.contains("seed_high",high) || !state.contains("layer1_seed_high",high) || !state.contains("chaos", id % 2) ||
            !state.contains("seed_bank", bank) || !state.contains("layer1_seed", low) ||
            !state.contains("layer1_seed_bank", bank))
        {
            std::cerr << "VST3 automation mismatch " << id << "\n" << state.bytes.substr(8, 2600) << "\n";
            return 14;
        }
        if (id == 999999999)
            saved.bytes = state.bytes;
    }
    audio->setProcessing(false);
    instrument->setActive(false);
    if(capture)capture->bytes=saved.bytes;
    if(fromPrevious)
    {
        State baseline;
        if(instrument->setState(&initial)!=kResultOk||instrument->getState(&baseline)!=kResultOk||
           !baseline.contains("seed",1377))return 21;
    }
    State restored;
    if (instrument->setState(fromPrevious?fromPrevious:&saved) != kResultOk || instrument->getState(&restored) != kResultOk ||
        !restored.contains("seed_high",9) || !restored.contains("seed", 9999999) || !restored.contains("seed_bank", 9) ||
        !restored.contains("layer1_seed", 9999999) || !restored.contains("chaos", 1) ||
        restored.bytes.find("fxModel=\"1\"") == std::string::npos ||
        restored.bytes.find("chaosModel=\"1\"") == std::string::npos)
        return 15;
    std::cout << "VST3 CHAOS, seed and layer automation, bank boundaries and state OK\n";
    audio->release();
    instrument->terminate();
    instrument->release();
    factory->release();
    done();
    FreeLibrary(module);
    return peak > .0001f && peak < 1 ? 0 : 12;
}
int wmain(int argc, wchar_t **argv)
{
    if(argc==4 && std::wstring(argv[2])==L"--previous")
    {
        State state;
        if(auto result=checkPlugin(argv[3],false,nullptr,&state))return result;
        if(auto result=checkPlugin(argv[1],false,&state))return result;
        std::cout<<"Previous VST3 state accepted by current module\n";
        return 0;
    }
    if(argc!=2 && !(argc==3 && std::wstring(argv[2])==L"--wheels"))return 1;
    return checkPlugin(argv[1],argc==3);
}
