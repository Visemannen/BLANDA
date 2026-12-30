#pragma once
#include "DSP/Effects/StereoMaster.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Patch.h"
#include <deque>
#include <atomic>

class BlandaAudioProcessor : public juce::AudioProcessor
{
  public:
    BlandaAudioProcessor();
    ~BlandaAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;

    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String &newName) override;

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState &getVTS() { return vts; }
    Director &getDirector() { return director; }

    using Seed = blanda::Seed;
    Seed exactSeed(int layer = -1) const noexcept;
    blanda::Context context(blanda::Options) const;
    juce::ValueTree snapshot();
    void remember(juce::String action = "Patch");
    void redo();
    void markPreset(juce::String id, juce::String stamp, int part=0, bool writing=false,
                    juce::ValueTree saved={}, juce::ValueTree second={});
    juce::ValueTree otherSnapshot() const;
    void loadPair(juce::ValueTree a,juce::ValueTree b,int start,juce::String id,juce::String stamp);
    void remapPreset(const juce::String& id, const juce::String& next, const juce::String& stamp);
    void describe(juce::DynamicObject&);
    void editValue(juce::RangedAudioParameter&, float, const juce::String&, bool first);
    void setDriveHold(bool);
    bool driveHeld() const;
    bool canUndo() const;
    void setOptions(juce::String ui);
    juce::String options() const;
    void newSound(Seed seed, bool second = true, bool third = false, bool macros = true, bool wobble = true,
                  bool chaos = true, bool width = true);
    void baseSeed(Seed, bool keepFX);
    void loadSeedOnly(Seed, bool sync);
    void editChaos(float normalized);
    void rollEffects(Seed seed, bool chaos=false, bool width=false);
    void rollMacros(Seed seed, bool wobble);
    void rollLayer(int layer, Seed seed);
    blanda::LayerRoutes layerRoutes() const { return {routeBits.load()}; }
    void restore(const juce::ValueTree &);
    void undo();
    using Takes = blanda::Takes;
    Takes takes();
    bool loadTakes(const Takes&,juce::String id,juce::String stamp);
    bool takeAction(const juce::String& op,int slot,juce::String name={});
    bool buildTake(std::array<int,4> sources);
    int freeTake() const;
    int updatePart(const juce::String& id,const juce::String& stamp) const
    {
        const juce::ScopedLock lock(stateLock);
        return identity.id==id && identity.stamp==stamp ? identity.part : -1;
    }
    void savedTakes(const Takes&,const juce::String& id,const juce::String& stamp,bool all,bool update);
    blanda::Origin origin(int i) const {return {originSeed[i].load(),{originRoute[i].load()}};}
    // Only the selected patch drives the parameter tree.
    void compare(int target, bool copy = false);
    bool hasOtherSlot() const;
    int currentSlot() const;
    int session() const;
    blanda::DisplayFeed display;

  private:
    Director director;
    StereoMaster master;
    juce::dsp::Compressor<float> levelCompressor;
    juce::dsp::Limiter<float> limiter;
    juce::AudioProcessorValueTreeState vts;
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void setRaw(const juce::String &, float);
    int dialLocks() const;
    void setEffects(blanda::Effects, int locks);
    int layerLocks() const;
    void applyLayer(int layer, Seed seed);
    void cacheParameters();
    Director::Controls controls() const noexcept;
    std::atomic<int> routeBits{0};
    std::atomic<unsigned> revision{0}, generation{0};
    std::atomic<bool> classicChaos{false}, classicFx{false};
    Director::Controls last{};
    mutable juce::CriticalSection stateLock; // Never taken by processBlock.
    struct Identity
    {
        juce::String id, stamp;
        juce::ValueTree saved;
        float lastDrive = 0;
        int part=0;
        bool edited=false;
    };
    struct Step
    {
        juce::ValueTree state;
        Identity identity;
        juce::String label;
    };
    std::deque<Step> history;
    juce::String uiOptions;
    std::atomic<float> *banks[4]{};
    void applySound(Seed, const blanda::Context &, bool, bool shared=false, bool keep=false);
    std::atomic<float> *high[4]{};
    void setSeed(int layer, Seed);
    void restoreSnapshot(juce::ValueTree);
    struct LayerParams
    {
        std::atomic<float> *seed, *enabled, *vol, *lp, *hp, *pan, *attack, *release;
    } lp[3]{};
    std::atomic<float> *seedParam{}, *syncParam{}, *widthParam{}, *gainParam{};
    std::array<std::atomic<float> *, 5> macro{};
    std::array<std::atomic<float> *, 11> fx{};
    juce::SmoothedValue<float> gainSmooth, widthSmooth;
    // After every audio field so their offsets stay identical to the installed build.
    struct Parked
    {
        juce::ValueTree state;
        Identity ref;
        std::deque<Step> past, next;
        juce::String name;
        bool renamed=false;
    };
    std::array<Parked,Takes::limit> bank;
    std::deque<Step> future;
    Identity identity;
    int pinned=0, compared=-1;
    std::atomic<int> originSeed[4]{{-1},{-1},{-1},{-1}}, originRoute[4]{};
    bool occupied(int i) const { return Takes::validSlot(i) && (i==activeSlot || bank[i].state.isValid()); }
    int partner() const { return activeSlot==pinned ? compared : pinned; }
    void park();
    void activate(int slot);
    void visitIdentities(const std::function<void(Identity&)>&);
    bool holdDrive=false;
    void travel(std::deque<Step>& from, std::deque<Step>& to);
    void recall(juce::ValueTree state);
    int activeSlot = 0, hostSession = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlandaAudioProcessor)
};
