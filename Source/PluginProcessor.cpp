#include "PluginProcessor.h"
#include "PluginEditor.h"

// Hard loudness guardrail — the single chokepoint that caps plugin output.
// Applied in processBlock before the safety limiter. At kMasterTrim=0.18f,
// even with every FX maxed and user gain at 1.5, peak output stays well below
// 0 dBFS and the pre-limiter compressor evens out patch-to-patch loudness.
// DO NOT raise above 0.35f — see implementation_plan.md "Loudness Guardrails".
static constexpr float kMasterTrim = 0.18f;

BlandaAudioProcessor::BlandaAudioProcessor()
    : AudioProcessor(BusesProperties()

                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      vts(*this, nullptr, "Parameters", createParameterLayout())
{
    cacheParameters();
    newSound(1377);
    history.clear();
    // Compatibility compressor — sits between kMasterTrim and the old brick-wall
    // limiter. Gently catches dense/hot patches so they sit at similar perceived
    // loudness as quieter patches, without audibly squashing transients.
    levelCompressor.setThreshold(-12.0f);
    levelCompressor.setRatio(4.0f);
    levelCompressor.setAttack(30.0f);
    levelCompressor.setRelease(120.0f);

    // Prior sessions only. New sessions use StereoMaster with a shared detector.
    // Threshold leaves real headroom below 0 dBFS; release is slow enough to
    // avoid pumping clicks. DO NOT raise threshold above -1.0 dBFS.
    limiter.setThreshold(-2.5f);
    limiter.setRelease(50.0f);
}

BlandaAudioProcessor::~BlandaAudioProcessor() = default;
const juce::String BlandaAudioProcessor::getName() const { return "BLANDA"; }

bool BlandaAudioProcessor::acceptsMidi() const { return true; }
bool BlandaAudioProcessor::producesMidi() const { return false; }
bool BlandaAudioProcessor::isMidiEffect() const { return false; }
double BlandaAudioProcessor::getTailLengthSeconds() const { return 18.0; }

int BlandaAudioProcessor::getNumPrograms() { return 1; }
int BlandaAudioProcessor::getCurrentProgram() { return 0; }
void BlandaAudioProcessor::setCurrentProgram(int index) {}
const juce::String BlandaAudioProcessor::getProgramName(int index) { return {}; }
void BlandaAudioProcessor::changeProgramName(int index, const juce::String &newName) {}

void BlandaAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    display.sampleRate.store(float(std::max(sampleRate, 1.0)), std::memory_order_relaxed);
    director.prepare(sampleRate, samplesPerBlock);
    master.prepare(sampleRate, samplesPerBlock);

    juce::dsp::ProcessSpec spec{sampleRate, static_cast<juce::uint32>(samplesPerBlock), 2};
    levelCompressor.prepare(spec);
    limiter.prepare(spec);

    setLatencySamples(director.latency());
    gainSmooth.reset(sampleRate, .008);
    widthSmooth.reset(sampleRate, .008);
    gainSmooth.setCurrentAndTargetValue(gainParam->load());
    widthSmooth.setCurrentAndTargetValue(widthParam->load());
    last = controls();
}

namespace
{
constexpr const char *fxNames[]{"drive_amount", "reverb_size",    "reverb_damp", "reverb_mix",
                                "delay_time",   "delay_feedback", "delay_mix",   "chorus_rate",
                                "chorus_depth", "chorus_mix",     "phaser_mix"};
constexpr const char *macroNames[]{"macro_bright", "macro_texture", "macro_move", "macro_unison", "chaos"};
juce::String prefix(int layer) { return "layer" + juce::String(layer + 1) + "_"; }
} // namespace
void BlandaAudioProcessor::cacheParameters()
{
    auto get = [this](auto id) { return vts.getRawParameterValue(id); };
    for (int i = 0; i < 3; ++i)
    {
        auto id = prefix(i);
        lp[i] = {get(id + "seed"), get(id + "enabled"), get(id + "vol"), get(id + "lp"),
                 get(id + "hp"),   get(id + "pan"),     get(id + "atk"), get(id + "rel")};
    }
    for (int i = 0; i < 11; ++i)
        fx[i] = get(fxNames[i]);
    for (int i = 0; i < 5; ++i)
        macro[i] = get(macroNames[i]);
    seedParam = get("seed");
    for (int i = -1; i < 3; ++i)
        banks[i+1] = get((i < 0 ? juce::String() : prefix(i)) + "seed_bank");
    for (int i = -1; i < 3; ++i)
        high[i+1] = get((i < 0 ? juce::String() : prefix(i)) + "seed_high");
    syncParam = get("bpm_sync");
    widthParam = get("master_width");
    gainParam = get("gain");
}

Director::Controls BlandaAudioProcessor::controls() const noexcept
{
    Director::Controls c{};
    c.generation = generation.load();
    c.classicChaos = classicChaos.load();
    c.classicFx = classicFx.load();
    c.seed = exactSeed();
    c.routes = layerRoutes();
    for(int i=0;i<4;i++)c.origins[i]=origin(i);
    c.sync = syncParam->load() > .5f;
    for (int i = 0; i < 3; ++i)
    {
        auto &l = lp[i];
        c.layers[i] = {exactSeed(i), l.vol->load() * l.enabled->load(),
                       l.lp->load(),        l.hp->load(),
                       l.pan->load(),       l.attack->load(),
                       l.release->load()};
    }
    c.colour = {*macro[0], *macro[1], *macro[2], *macro[3], *macro[4]};
    c.fx = {*fx[0], *fx[1], *fx[2], *fx[3], *fx[4], *fx[5], *fx[6], *fx[7], *fx[8], *fx[9], *fx[10]};
    return c;
}
void BlandaAudioProcessor::setRaw(const juce::String &id, float value)
{
    auto *p = vts.getParameter(id);
    p->setValueNotifyingHost(p->convertTo0to1(value));
}
blanda::Seed BlandaAudioProcessor::exactSeed(int layer) const noexcept
{
    const Seed low = Seed((layer < 0 ? seedParam : lp[layer].seed)->load());
    return low < 0 ? -1 : low + blanda::bankSize * Seed(banks[layer+1]->load()) + blanda::highBank * Seed(high[layer+1]->load());
}
void BlandaAudioProcessor::setSeed(int layer, Seed seed)
{
    auto id = (layer < 0 ? juce::String() : prefix(layer)) + "seed";
    setRaw(id + "_high", float(seed / blanda::highBank));
    setRaw(id + "_bank", float(seed / blanda::bankSize % 10));
    setRaw(id, float(seed % blanda::bankSize));
}
void BlandaAudioProcessor::applyLayer(int i, Seed seed)
{
    originSeed[i].store(-1); originRoute[i].store(0);
    setSeed(i, seed);
    auto id = prefix(i);
    const auto patch = exactSeed();
    const auto routes = layerRoutes().next(i, seed);
    routeBits.store(routes.bits);
    const auto family = routes.apply(blanda::arrangement(patch));
    auto ar = blanda::timing(family, seed, i, blanda::layerSeedFor(patch, seed, i));
    juce::Random r(blanda::derive(seed, 111 + i));
    const bool slow = family.hint == 2 || family.hint == 3 || family.hint == 7;
    // Keep an audible front edge even when a pad normally takes over a second to bloom.
    ar.attack = juce::jlimit(.003f, slow ? .16f : .042f, ar.attack * (.45f + r.nextFloat()));
    if (slow && family.engine[i] != blanda::Attack)
        ar.attack = .006f + .15f * r.nextFloat();
    ar.release = juce::jlimit(.045f, 3.2f, ar.release * (.75f + .6f * r.nextFloat()));
    setRaw(id + "lp", .78f + .22f * r.nextFloat());
    setRaw(id + "hp", (i == 0 || family.hint == 0 ? .08f : .22f) * r.nextFloat());
    setRaw(id + "atk", std::sqrt(ar.attack / 4));
    setRaw(id + "rel", std::sqrt(ar.release / 5));
}
int BlandaAudioProcessor::dialLocks() const
{
    // Called with stateLock on the control thread, never during audio processing.
    if (uiOptions.isEmpty()) return 0;
    return int(juce::JSON::parse(uiOptions).getProperty("dialLocks", 0)) & blanda::extraDialLocks;
}
void BlandaAudioProcessor::setEffects(blanda::Effects f, int locks)
{
    float values[]{f.drive, f.room, f.damp,  f.rev,    f.time,  f.feedback,
                   f.delay, f.rate, f.depth, f.chorus, f.phaser};
    for (int i = 0; i < 11; ++i)
        if (!(locks & (1 << (7 + i)))) setRaw(fxNames[i], values[i]);
}
// Only an explicit UI edit changes a legacy sound model. Host playback
// of recorded automation must never silently change its sound model.
void BlandaAudioProcessor::editChaos(float normalized)
{
    const juce::ScopedLock lock(stateLock);
    if (classicChaos.load())
    {
        remember();
        classicChaos.store(false);
    }
    vts.getParameter("chaos")->setValueNotifyingHost(normalized);
}
void BlandaAudioProcessor::rollEffects(Seed seed, bool chaos, bool width)
{
    if (!blanda::valid(seed)) return;
    const juce::ScopedLock lock(stateLock);
    const auto locks = (dialLocks() & blanda::extraEffectLocks) | (holdDrive ? 1 << 7 : 0);
    if (!chaos && !width && locks == (blanda::extraEffectLocks | (1 << 7))) return;
    remember("FX roll");
    ++revision;
    classicFx.store(false);
    setEffects(blanda::effects(exactSeed(), seed, true), locks);
    juce::Random r(blanda::stream(seed, 57));
    float amount = .05f + r.nextFloat() * .75f;
    if (chaos)
    {
        classicChaos.store(false);
        setRaw("chaos", amount);
    }
    if (width) setRaw("master_width", .6f + r.nextFloat() * 1.2f);
    ++revision;
}
void BlandaAudioProcessor::rollMacros(Seed seed, bool wobble)
{
    if (!blanda::valid(seed)) return;
    const juce::ScopedLock lock(stateLock);
    const auto locks = dialLocks();
    if (!wobble && (locks & blanda::extraMacroLocks) == blanda::extraMacroLocks) return;
    remember("Macro roll");
    ++revision;
    juce::Random r(blanda::stream(seed, 58));
    for (int i = 0; i < 4; ++i)
    {
        auto value = r.nextFloat();
        if ((i != 2 || wobble) && !(locks & (1 << (i + 1)))) setRaw(macroNames[i], value);
    }
    ++revision;
}
int BlandaAudioProcessor::layerLocks() const
{
    // Called only while holding stateLock on the control thread.
    if (uiOptions.isEmpty()) return 0;
    const auto settings = juce::JSON::parse(uiOptions);
    int mask = 0;
    for (int i = 0; i < 3; ++i)
        if (bool(settings.getProperty("holdL" + juce::String(i + 1), false)))
            mask |= 1 << i;
    return mask;
}
void BlandaAudioProcessor::rollLayer(int layer, Seed seed)
{
    if (layer < 0 || layer >= 3 || !blanda::valid(seed)) return;
    const juce::ScopedLock lock(stateLock);
    if (layerLocks() & (1 << layer)) return;
    remember("L"+juce::String(layer+1)+" sound");
    ++revision;
    applyLayer(layer, seed);
    ++revision;
}
blanda::Context BlandaAudioProcessor::context(blanda::Options opts) const
{
    const juce::ScopedLock lock(stateLock);
    auto c = controls();
    return {opts, vts.getRawParameterValue("fx_link")->load() > .5f, c.sync, c.colour, c.fx, widthParam->load(), holdDrive, dialLocks()};
}

void BlandaAudioProcessor::newSound(Seed seed, bool second, bool third, bool macros, bool wobble, bool chaos,
                                    bool width)
{
    if (!blanda::valid(seed)) return;
    const juce::ScopedLock lock(stateLock);
    // A new base changes every engine, pitch, voice count and shared effects.
    // Instead roll the free layers as one undoable edit on the existing base.
    if (const int held = layerLocks())
    {
        if (held == 7) return;
        remember("Unlocked layers");
        ++revision;
        for (int i = 0; i < 3; ++i)
            if (!(held & (1 << i)))
                applyLayer(i, 10000000 + blanda::derive(seed, 130 + i) % 990000000);
        ++revision;
        return;
    }
    applySound(seed, context({second, third, macros, wobble, chaos, width}), false);
}
void BlandaAudioProcessor::baseSeed(Seed seed, bool keepFX)
{
    if (!blanda::valid(seed)) return;
    const juce::ScopedLock lock(stateLock);
    blanda::Context ctx;
    ctx.fxLink=!keepFX;
    applySound(seed,ctx,false,true,keepFX);
}
void BlandaAudioProcessor::applySound(Seed seed, const blanda::Context &ctx, bool seedOnly, bool shared, bool keep)
{
    const auto [second, third, macros, wobble, chaos, width] = ctx.options;
    auto patch = blanda::patchFor(seed, ctx);
    auto &c = patch.ctl;
    remember(seedOnly?"Load preset":shared?"Base seed":"BLANDA");
    auto previousDrive=identity.lastDrive;
    if(!seedOnly && compared>=0 && identity.id.isNotEmpty())identity.lastDrive=0;
    else identity={};
    if (keep || (!shared && !seedOnly && (!ctx.fxLink || holdDrive))) identity.lastDrive=previousDrive;
    identity.edited=keep;
    if(seedOnly)holdDrive=false;
    ++revision;
    if(!keep) { classicChaos.store(seedOnly); classicFx.store(seedOnly); }
    if(shared && !keep) setRaw("bpm_sync",0);
    if (seedOnly)
    {
        setRaw("fx_link", 1);
        setRaw("bpm_sync", ctx.sync ? 1.f : 0.f);
        setRaw("gain", .668f);
        uiOptions.clear();
    }
    routeBits.store(0);
    for(int i=0;i<(keep?3:4);++i){originSeed[i].store(-1);originRoute[i].store(0);}
    setSeed(-1, seed);
    for (int i = 0; i < 3; ++i)
    {
        auto id = prefix(i);
        auto &l = c.layers[i];
        setSeed(i, -1);
        setRaw(id + "atk", l.attack);
        setRaw(id + "rel", l.release);
        setRaw(id + "enabled", i == 0 || (i == 1 ? second : third) ? 1.f : 0.f);
        setRaw(id + "vol", l.vol);
        setRaw(id + "lp", l.lp);
        setRaw(id + "hp", l.hp);
        setRaw(id + "pan", l.pan);
    }
    if (ctx.fxLink)
    {
        setEffects(c.fx, ctx.dialLocks | (ctx.holdDrive ? 1 << 7 : 0));
        if (chaos) setRaw("chaos", c.colour.chaos);
        if (width) setRaw("master_width", patch.width);
    }
    if (macros)
    {
        if (!ctx.held(1)) setRaw("macro_bright", c.colour.bright);
        if (!ctx.held(2)) setRaw("macro_texture", c.colour.texture);
        if (!ctx.held(4)) setRaw("macro_unison", c.colour.unison);
        if (wobble) setRaw("macro_move", c.colour.move);
    }
    ++generation;
    ++revision;
}
void BlandaAudioProcessor::loadSeedOnly(Seed seed, bool sync)
{
    if (!blanda::valid(seed)) return;
    // A file without VTS has no prior FX to retain. Rebuild the linked base
    // patch independently of the editor's last lock and sync settings.
    const juce::ScopedLock lock(stateLock);
    blanda::Context ctx;
    ctx.sync = sync;
    applySound(seed, ctx, true);
}
void BlandaAudioProcessor::setOptions(juce::String ui)
{
    const juce::ScopedLock lock(stateLock);
    uiOptions = ui;
}
juce::String BlandaAudioProcessor::options() const
{
    const juce::ScopedLock lock(stateLock);
    return uiOptions;
}
juce::ValueTree BlandaAudioProcessor::snapshot()
{
    const juce::ScopedLock lock(stateLock);
    auto state = vts.copyState();
    for(int i=0;i<4;++i)origin(i).write(state,i);
    if (auto bits = routeBits.load()) state.setProperty("layerRoutes", bits, nullptr);
    else state.removeProperty("layerRoutes", nullptr);
    state.setProperty("lastDrive",identity.lastDrive,nullptr);
    state.setProperty("recipeVersion", 13, nullptr); // split-bank storage, including mixed legacy layers
    state.setProperty("fxModel", classicFx.load() ? 0 : 1, nullptr);
    state.setProperty("chaosModel", classicChaos.load() ? 0 : 1, nullptr);
    state.setProperty("ui_state", uiOptions, nullptr);
    state.setProperty("driveHold",int(holdDrive),nullptr);
    return state;
}
bool BlandaAudioProcessor::hasOtherSlot() const
{
    const juce::ScopedLock lock(stateLock);
    return compared>=0;
}
int BlandaAudioProcessor::currentSlot() const
{
    const juce::ScopedLock lock(stateLock);
    return activeSlot;
}
int BlandaAudioProcessor::session() const
{
    const juce::ScopedLock lock(stateLock);
    return hostSession;
}
void BlandaAudioProcessor::park()
{
    auto& t=bank[activeSlot];
    t.state=snapshot();
    t.ref=identity;
    t.past.swap(history);
    t.next.swap(future);
}
void BlandaAudioProcessor::activate(int slot)
{
    auto& t=bank[slot];
    activeSlot=slot;
    if(slot!=pinned)compared=slot;
    identity=t.ref;
    history.swap(t.past);
    future.swap(t.next);
    recall(t.state.createCopy());
    t.state={};
    t.ref={};
}
int BlandaAudioProcessor::freeTake() const
{
    const juce::ScopedLock lock(stateLock);
    for(int i=0;i<Takes::limit;i++)if(!occupied(i))return i;
    return -1;
}
BlandaAudioProcessor::Takes BlandaAudioProcessor::takes()
{
    const juce::ScopedLock lock(stateLock);
    Takes result;
    result.active=activeSlot;result.pin=pinned;result.other=compared;
    for(int i=0;i<Takes::limit;i++)if(occupied(i))
        result.items[i]={i==activeSlot?snapshot():bank[i].state.createCopy(),bank[i].name};
    return result;
}
void BlandaAudioProcessor::compare(int target, bool copy)
{
    const juce::ScopedLock lock(stateLock);
    if(!Takes::validSlot(target)||target==activeSlot)return;
    auto& t=bank[target];
    if(copy || !occupied(target))
    {
        t=Parked{};
        t.state=snapshot();
        t.ref.lastDrive=identity.lastDrive;
        t.ref.edited=true;
        t.name=bank[activeSlot].name.isEmpty()?juce::String():(bank[activeSlot].name.substring(0,35)+" copy");
        if(compared<0)compared=target;
        if(copy)return;
    }
    park();
    activate(target);
}
bool BlandaAudioProcessor::takeAction(const juce::String& op,int slot,juce::String name)
{
    const juce::ScopedLock lock(stateLock);
    if(op=="duplicate")
    {
        if(freeTake()<0)return false;
        compare(freeTake());
        return true;
    }
    if(!occupied(slot))return false;
    if(op=="pin")
    {
        if(slot==pinned)return true;
        compared=activeSlot==slot?pinned:activeSlot;
        pinned=slot;
    }
    else if(op=="rename")
    {
        name=name.trim();
        if(!Takes::validName(name))return false;
        if(bank[slot].name!=name){bank[slot].name=name;bank[slot].renamed=true;}
    }
    else if(op=="remove")
    {
        if(compared<0)return false;
        if(slot==activeSlot)compare(partner());
        bank[slot]=Parked{};
        if(pinned==slot)pinned=activeSlot;
        if(compared==slot || pinned==compared)
        {
            compared=-1;
            for(int i=0;i<Takes::limit;++i)if(occupied(i)&&i!=pinned){compared=i;break;}
        }
    }
    else return false;
    return true;
}
bool BlandaAudioProcessor::buildTake(std::array<int,4> sources)
{
    const juce::ScopedLock lock(stateLock);
    const int dest=freeTake();
    if(dest<0)return false;
    for(int i:sources)if(!occupied(i))return false;
    auto live=snapshot(), mix=live.createCopy();
    auto& out=bank[dest];
    out=Parked{};
    out.name="Blend ";
    const auto flags=[](juce::ValueTree t){
        auto v=juce::JSON::parse(t["ui_state"].toString());
        return v.isObject()?v:juce::var(new juce::DynamicObject());
    };
    auto opts=flags(mix);
    int locks=int(opts.getProperty("dialLocks",0));
    for(int i=0;i<4;i++)
    {
        const int from=sources[i];
        const auto src=from==activeSlot?live:bank[from].state;
        out.name+=Takes::letter(from);
        auto o=blanda::Origin::read(src,i);
        if(o.seed<0 && from!=activeSlot)
        {
            o.seed=int(src.getChildWithProperty("id","seed")["value"])+
                   10000000*int(src.getChildWithProperty("id","seed_bank")["value"])+
                   100000000*int(src.getChildWithProperty("id","seed_high")["value"]);
            if(i<3)o.routes.bits=int(src.getProperty("layerRoutes",0));
        }
        o.write(mix,i);
        const auto input=flags(src);
        auto option=[&](juce::String key,bool fallback){
            opts.getDynamicObject()->setProperty(key,input.getProperty(key,fallback));
        };
        auto copyParam=[&](const juce::String& key){
            auto p=src.getChildWithProperty("id",key);
            if(p.isValid())mix.getChildWithProperty("id",key).setProperty("value",p["value"],nullptr);
        };
        if(i<3)
        {
            for(auto p:src)if(p["id"].toString().startsWith(prefix(i)))copyParam(p["id"].toString());
            option("holdL"+juce::String(i+1),false);
            if(i)option("l"+juce::String(i+1)+"Lock",i==1);
        }
        else
        {
            for(auto key:fxNames)copyParam(key);
            for(auto key:{"bpm_sync","master_width","fx_link"})copyParam(key);
            for(auto key:{"fxModel","driveHold","lastDrive"})mix.setProperty(key,src[key],nullptr);
            option("fxLink",true);option("widthLock",true);
            constexpr int fxMask=((1<<18)-1) ^ ((1<<7)-1);
            locks=(locks&~fxMask)|(int(input.getProperty("dialLocks",0))&fxMask);
        }
    }
    opts.getDynamicObject()->setProperty("dialLocks",locks);
    mix.setProperty("ui_state",juce::JSON::toString(opts,true),nullptr);
    out.state=mix;out.ref.lastDrive=float(mix["lastDrive"]);out.ref.edited=true;
    park();activate(dest);
    return true;
}
void BlandaAudioProcessor::visitIdentities(const std::function<void(Identity&)>& fn)
{
    auto visit=[&](Identity& ref,auto& past,auto& next){
        fn(ref);
        for(auto* h:{&past,&next})for(auto& step:*h)fn(step.identity);
    };
    visit(identity,history,future);
    for(auto& t:bank)visit(t.ref,t.past,t.next);
}
void BlandaAudioProcessor::remember(juce::String action)
{
    const juce::ScopedLock lock(stateLock);
    future.clear();
    if (history.size() >= 24) history.pop_front();
    history.push_back({snapshot(),identity,std::move(action)});
}
void BlandaAudioProcessor::travel(std::deque<Step>& from, std::deque<Step>& to)
{
    const juce::ScopedLock lock(stateLock);
    if (from.empty()) return;
    auto step=std::move(from.back());
    from.pop_back();
    to.push_back({snapshot(),identity,step.label});
    identity=std::move(step.identity);
    recall(step.state);
}
void BlandaAudioProcessor::undo(){ travel(history,future); }
void BlandaAudioProcessor::redo(){ travel(future,history); }

bool BlandaAudioProcessor::driveHeld() const
{
    const juce::ScopedLock lock(stateLock);
    return holdDrive;
}
void BlandaAudioProcessor::setDriveHold(bool value)
{
    const juce::ScopedLock lock(stateLock);
    if (holdDrive==value) return;
    remember("Drive hold");
    holdDrive=value;
}
void BlandaAudioProcessor::editValue(juce::RangedAudioParameter& p,float value,const juce::String& name,bool first)
{
    const juce::ScopedLock lock(stateLock);
    const auto old=p.getValue();
    if (old==value) return;
    if (first) remember(name);
    if (p.getParameterID()=="chaos") classicChaos.store(false);
    if (p.getParameterID()=="drive_amount")
    {
        if(value==0 && old>0){if(identity.lastDrive<=0 || first)identity.lastDrive=old;}
        else if(first)identity.lastDrive=old;
    }
    p.setValueNotifyingHost(value);
}
void BlandaAudioProcessor::recall(juce::ValueTree state)
{
    // Do not feed an identical patch through reset. Ignore non-audio preferences.
    auto a=snapshot(), b=state.createCopy();
    for(auto key:{"ui_state","driveHold","lastDrive"})
    {
        a.removeProperty(key,nullptr);
        b.removeProperty(key,nullptr);
    }
    // FX link affects the next roll only. It never enters Director::Controls.
    const auto link=b.getChildWithProperty("id","fx_link");
    if (link.isValid()) a.getChildWithProperty("id","fx_link").setProperty("value",link["value"],nullptr);
    if (!a.isEquivalentTo(b)) {restoreSnapshot(state);return;}
    if(link.isValid() && float(link["value"])!=vts.getRawParameterValue("fx_link")->load())
        setRaw("fx_link",float(link["value"]));
    uiOptions=state["ui_state"].toString();
    holdDrive=bool(state.getProperty("driveHold",false));
}
void BlandaAudioProcessor::remapPreset(const juce::String& id,const juce::String& next,const juce::String& stamp)
{
    const juce::ScopedLock lock(stateLock);
    auto update=[&](Identity& item){
        if (item.id==id) {item.id=next;item.stamp=stamp;if(next.isEmpty())item.saved={};}
    };
    visitIdentities(update);
}
juce::ValueTree BlandaAudioProcessor::otherSnapshot() const
{
    const juce::ScopedLock lock(stateLock);
    return occupied(partner())?bank[partner()].state.createCopy():juce::ValueTree{};
}
namespace
{
void migrateFields(juce::ValueTree state,float remembered=0)
{
    const int version=int(state.getProperty("recipeVersion",11));
    // APVTS retains current values for absent children. A legacy project must
    // always start in bank zero, even when replacing a high-numbered patch.
    for (int i = -1; i < 3; ++i)
    {
        auto base = (i < 0 ? juce::String() : prefix(i));
        for(auto suffix:{"seed_bank","seed_high"})
        {
            auto id = base+suffix;
            auto child = state.getChildWithProperty("id", id);
            if (!child.isValid())
                state.appendChild(juce::ValueTree("PARAM", {{"id",id},{"value",0}}),nullptr);
            else if (version < (id.endsWith("_high") ? 13 : 12))
                child.setProperty("value",0,nullptr);
        }
    }
    state.setProperty("recipeVersion",13,nullptr);
    if(!state.hasProperty("lastDrive"))state.setProperty("lastDrive",remembered,nullptr);
    for(auto key:{"fxModel","chaosModel","driveHold"})
        if(!state.hasProperty(key))state.setProperty(key,0,nullptr);
    if(!state.hasProperty("ui_state"))state.setProperty("ui_state","",nullptr);
}
}
void BlandaAudioProcessor::loadPair(juce::ValueTree a,juce::ValueTree b,int start,juce::String id,juce::String stamp)
{
    Takes t;
    t.items[0].state=a;t.items[1].state=b;t.active=start;t.other=1;
    loadTakes(t,id,stamp);
}
bool BlandaAudioProcessor::loadTakes(const Takes& set,juce::String id,juce::String stamp)
{
    const juce::ScopedLock lock(stateLock);
    if(!set.valid())return false;
    park();
    for(int i=0;i<Takes::limit;i++)
    {
        auto& t=bank[i];
        if(!set.has(i)){t=Parked{};continue;}
        if(t.state.isValid())
        {
            if(t.past.size()>=24)t.past.pop_front();
            t.past.push_back({t.state,t.ref,"Load takes"});
        }
        t.next.clear();
        t.state=set.items[i].state.createCopy();
        migrateFields(t.state);
        t.name=set.items[i].name;
        t.renamed=false;
        t.ref={id,stamp,t.state.createCopy(),float(t.state.getProperty("lastDrive",0)),i};
    }
    pinned=set.pin;compared=set.other;
    activate(set.active);
    return true;
}
void BlandaAudioProcessor::markPreset(juce::String id,juce::String stamp,int part,bool writing,
                                       juce::ValueTree saved,juce::ValueTree second)
{
    const juce::ScopedLock lock(stateLock);
    if(!saved.isValid())saved=snapshot();
    identity={id,stamp,saved,identity.lastDrive,part};
    bank[activeSlot].renamed=false;
    if(writing)
    {
        Takes t;t.items[0].state=saved;t.items[1].state=second;
        if(second.isValid())t.other=1;
        savedTakes(t,id,stamp,second.isValid(),false);
    }
}
void BlandaAudioProcessor::savedTakes(const Takes& set,const juce::String& id,const juce::String& stamp,bool all,bool update)
{
    const juce::ScopedLock lock(stateLock);
    if(all)
    {
        for(int i=0;i<Takes::limit;++i)if(occupied(i))
        {
            auto& ref=i==activeSlot?identity:bank[i].ref;
            ref.id=id;ref.part=i;
            bank[i].renamed=false;
        }
    }
    else
    {
        identity.id=id;
        if(!update)identity.part=0;
        bank[activeSlot].renamed=false;
    }
    visitIdentities([&](Identity& ref){
        if(ref.id!=id)return;
        if(!set.has(ref.part)){ref.id.clear();ref.saved={};ref.edited=true;return;}
        ref.saved=set.items[ref.part].state;
        ref.stamp=stamp;ref.edited=false;
    });
}
void BlandaAudioProcessor::describe(juce::DynamicObject& obj)
{
    const juce::ScopedLock lock(stateLock);
    obj.setProperty("undoLabel",history.empty()?juce::String():history.back().label);
    obj.setProperty("redoLabel",future.empty()?juce::String():future.back().label);
    obj.setProperty("id",identity.id);
    obj.setProperty("stamp",identity.stamp);
    const auto live=snapshot();
    obj.setProperty("part",identity.part);
    obj.setProperty("pin",pinned);obj.setProperty("compared",compared);
    juce::Array<juce::var> rows;
    for(int i=0;i<Takes::limit;i++)if(occupied(i))
    {
        auto& t=bank[i];
        const bool current=i==activeSlot;
        const auto& ref=current?identity:t.ref;
        const auto& value=current?live:t.state;
        const bool dirty=t.renamed || ref.edited || (ref.saved.isValid() ? !value.isEquivalentTo(ref.saved)
                                                      : !(current?history:t.past).empty());
        const auto record=PresetManager::record(value);
        const auto seed=record.seed;
        juce::DynamicObject::Ptr row=new juce::DynamicObject();
        row->setProperty("slot",i);row->setProperty("name",t.name);
        row->setProperty("id",ref.id);row->setProperty("part",ref.part);
        row->setProperty("dirty",dirty);row->setProperty("seed",juce::String(seed));
        juce::Array<juce::var> layers;
        for(int k=0;k<3;++k)
        {
            const auto o=blanda::Origin::read(value,k);
            const auto routes=o.seed>=0?o.routes:blanda::LayerRoutes{int(value.getProperty("layerRoutes",0))};
            layers.add(PresetManager::engine(o.seed>=0?o.seed:seed,k,record.number(prefix(k),-1),routes)
                       +(record.value(prefix(k)+"enabled",k==2?0.f:1.f)>.5f?"":" off"));
        }
        row->setProperty("layers",layers);
        rows.add(juce::var(row.get()));
        if(current)obj.setProperty("dirty",dirty);
    }
    obj.setProperty("takes",rows);
    obj.setProperty("lastDrive",identity.lastDrive);
    obj.setProperty("holdDrive",holdDrive);
    obj.setProperty("classicChaos",classicChaos.load());
    obj.setProperty("sampleRate",double(display.sampleRate.load()));
    juce::Array<juce::var> variations;
    for(int j=0;j<3;j++)variations.add(juce::String(exactSeed(j)));
    obj.setProperty("variations",variations);
}
void BlandaAudioProcessor::restoreSnapshot(juce::ValueTree state)
{
    migrateFields(state,identity.lastDrive);
    ++revision;
    holdDrive=int(state.getProperty("driveHold",0))!=0;
    classicFx.store(int(state.getProperty("fxModel", 0)) == 0);
    classicChaos.store(int(state.getProperty("chaosModel", 0)) == 0);
    uiOptions = state["ui_state"].toString();
    blanda::LayerRoutes routes{int(state.getProperty("layerRoutes", 0))};
    routeBits.store(routes.valid() ? routes.bits : 0);
    const bool validOrigins=blanda::Origin::check(state);
    for(int i=0;i<4;++i)
    {
        const auto o=validOrigins?blanda::Origin::read(state,i):blanda::Origin{};
        originSeed[i].store(o.seed);
        originRoute[i].store(o.routes.bits);
    }
    vts.replaceState(state);
    ++generation;
    ++revision;
}
void BlandaAudioProcessor::restore(const juce::ValueTree &state)
{
    const juce::ScopedLock lock(stateLock);
    if (!state.hasType("Parameters")) return;
    remember("Load preset");
    identity={};
    identity.lastDrive=float(state.getProperty("lastDrive",0));
    restoreSnapshot(state.createCopy());
}
bool BlandaAudioProcessor::canUndo() const
{
    const juce::ScopedLock lock(stateLock);
    return !history.empty();
}
void BlandaAudioProcessor::releaseResources() {}

bool BlandaAudioProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono() &&
        layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void BlandaAudioProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() == 0)
        return;
    // A message-thread batch may span a block. Keep playing the last complete
    // recipe until all its new parameters have been published.
    const auto startRevision = revision.load();
    if (!(startRevision & 1))
    {
        auto next = controls();
        float width = widthParam->load(), gain = gainParam->load();
        if (startRevision == revision.load())
        {
            if (next.generation != last.generation || next.seed != last.seed || next.classicFx != last.classicFx)
                master.reset();
            last = next;
            widthSmooth.setTargetValue(width);
            gainSmooth.setTargetValue(gain);
        }
    }
    last.bpm = 120;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                last.bpm = juce::jlimit(30., 400., *bpm);
    auto capture = display.begin(buffer.getNumSamples());
    unsigned markers = 0;
    director.update(last);
    director.applyEditorWheels(); // Block boundary, before sample-timed host MIDI.
    int cursor = 0;
    auto renderTo = [&](int limit)
    {
        while (cursor < limit)
        {
            int n = std::min(Director::quantum, limit - cursor);
            director.render(buffer, cursor, n, capture);
            cursor += n;
        }
    };
    for (const auto event : midiMessages)
    {
        renderTo(juce::jlimit(0, buffer.getNumSamples(), event.samplePosition));
        if (event.numBytes <= 3)
        {
            auto msg = event.getMessage();
            if (capture.frames)
            {
                if (msg.isNoteOn()) markers |= 1;
                if (msg.isNoteOff() || msg.isAllNotesOff() || msg.isAllSoundOff()) markers |= 2;
            }
            director.midi(msg);
        }
    }
    renderTo(buffer.getNumSamples());
    midiMessages.clear();
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        float width = widthSmooth.getNextValue(), gain = kMasterTrim * gainSmooth.getNextValue();
        float l = buffer.getSample(0, i);
        if (buffer.getNumChannels() == 1)
        {
            float v = l * gain;
            if (!last.classicFx) v *= master.linkedGain(std::abs(v));
            buffer.setSample(0, i, v);
        }
        else
        {
            float r = buffer.getSample(1, i), mid = (l + r) * .5f, side = (l - r) * .5f * width;
            if (!last.classicFx)
            {
                side = master.widen(mid, (l-r)*.5f, width);
                gain *= master.linkedGain((std::abs(mid) + std::abs(side)) * gain);
            }
            buffer.setSample(0, i, (mid + side) * gain);
            buffer.setSample(1, i, (mid - side) * gain);
        }
    }

    if (last.classicFx)
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        levelCompressor.process(context);
        limiter.process(context);
    }

    display.publish(capture, buffer, kMasterTrim * gainSmooth.getCurrentValue(), markers);
}

bool BlandaAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor *BlandaAudioProcessor::createEditor()
{
    return new BlandaAudioProcessorEditor(*this);
}

void BlandaAudioProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    const juce::ScopedLock lock(stateLock);
    auto state=snapshot();
    auto xml=state.createXml();
    // Keep active Parameters at the root for older hosts. Never pass session data to APVTS.
    auto* sessionData=xml->createNewChildElement("BlandaSession");
    sessionData->setAttribute("active",activeSlot);
    auto store=[](juce::XmlElement& e,const Identity& ref,const juce::ValueTree& value,bool hasEdits){
        e.setAttribute("id",ref.id);e.setAttribute("stamp",ref.stamp);
        e.setAttribute("part",ref.part);e.setAttribute("lastDrive",double(ref.lastDrive));
        e.setAttribute("edited",ref.edited||(ref.saved.isValid()?!value.isEquivalentTo(ref.saved):hasEdits));
    };
    store(*sessionData,identity,state,!history.empty());
    sessionData->setAttribute("format",2);
    sessionData->setAttribute("pin",pinned);
    sessionData->setAttribute("compared",compared);
    sessionData->setAttribute("name",bank[activeSlot].name);
    sessionData->setAttribute("renamed",bank[activeSlot].renamed);
    for(int i=0;i<Takes::limit;++i)if(i!=activeSlot && occupied(i))
    {
        const auto& t=bank[i];
        auto* other=sessionData->createNewChildElement("Take");
        other->setAttribute("slot",i);other->setAttribute("name",t.name);
        other->setAttribute("renamed",t.renamed);
        store(*other,t.ref,t.state,!t.past.empty());
        other->addChildElement(t.state.createXml().release());
    }
    copyXmlToBinary(*xml, destData);
}

void BlandaAudioProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    auto xml=getXmlFromBinary(data,sizeInBytes);
    if(!xml || !xml->hasTagName("Parameters"))return;
    const juce::ScopedLock lock(stateLock);
    auto read=[](const juce::XmlElement& e,Parked& t){
        t.name=e.getStringAttribute("name").substring(0,40);
        t.renamed=e.getBoolAttribute("renamed");
        auto& ref=t.ref;
        ref.id=e.getStringAttribute("id");ref.stamp=e.getStringAttribute("stamp");
        ref.part=juce::jlimit(0,25,e.getIntAttribute("part"));
        ref.lastDrive=float(juce::jlimit(0.,1.,e.getDoubleAttribute("lastDrive")));
        ref.edited=e.getBoolAttribute("edited");
    };
    std::array<Parked,Takes::limit> incoming;
    int start=0,pin=0,other=-1;
    if(auto* info=xml->getChildByName("BlandaSession"))
    {
        const bool modern=info->getIntAttribute("format")==2;
        if(modern || info->getChildByName("Other"))
            start=info->getIntAttribute("active");
        if(!Takes::validSlot(start)||(!modern && start>1))return;
        read(*info,incoming[start]);
        for(auto* e:info->getChildIterator())
        {
            if(!e->hasTagName(modern?"Take":"Other"))continue;
            int k=modern?e->getIntAttribute("slot",-1):1-start;
            auto* p=e->getChildByName("Parameters");
            if(!p||!Takes::validSlot(k)||k==start||incoming[k].state.isValid())return;
            auto& t=incoming[k];
            read(*e,t);
            t.state=juce::ValueTree::fromXml(*p);
            if(!blanda::Origin::check(t.state)||t.state.getChildWithName("BlandaSession").isValid())return;
            migrateFields(t.state,t.ref.lastDrive);
            if(t.ref.id.isNotEmpty())t.ref.saved=t.state.createCopy();
        }
        pin=modern?info->getIntAttribute("pin"):0;
        other=modern?info->getIntAttribute("compared",-1):(info->getChildByName("Other")?1:-1);
        xml->removeChildElement(info,true);
    }
    auto live=juce::ValueTree::fromXml(*xml);
    if(!blanda::Origin::check(live)||live.getChildWithName("BlandaSession").isValid())return;
    Takes check;
    check.active=start;check.pin=pin;check.other=other;
    for(int i=0;i<Takes::limit;i++)check.items[i].state=i==start?live:incoming[i].state;
    if(!check.valid())return;
    history.clear();future.clear();
    bank=std::move(incoming);
    activeSlot=start;pinned=pin;compared=other;
    identity=bank[start].ref;bank[start].ref={};
    ++hostSession;
    restoreSnapshot(live);
    if(identity.id.isNotEmpty())identity.saved=snapshot();
}

juce::AudioProcessorValueTreeState::ParameterLayout BlandaAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Explicit, continuous ranges. A fixed 0.01 step defeats Shift-drag
    // and changes the timings of short envelopes on preset round trips.
    auto knob = [&](const char* id,const char* name,float value,float maximum=1.f) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id,1},name,juce::NormalisableRange<float>(0.f,maximum),value));
    };
    // Basic volume and randomized seed
    // Default 0.668f ≈ −3.5 dBFS — leaves clean headroom below unity for hot
    // patches and matches the gain knob's reset target. Range 0..1.5 so users
    // can push quiet patches up to ~+3.5 dB without touching the safety chain.
    knob("gain", "Gain", 0.668f, 1.5f);
    auto seedRange = [](float minimum)
    {
        return juce::NormalisableRange<float>(
            minimum, 9999999.f,
            [](float lo, float hi, float t) { return float(std::round(lo + double(t) * (hi - lo))); },
            [](float lo, float hi, float x) { return float(double(x - lo) / (hi - lo)); },
            [](float lo, float hi, float x) { return juce::jlimit(lo, hi, std::round(x)); });
    };
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"seed", 1}, "Random Seed",
                                                                 seedRange(0), 1377.f));
    for (int i = 0; i < 3; ++i)
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{prefix(i) + "seed", 1}, "Layer " + juce::String(i + 1) + " variation",
            seedRange(-1), -1.f));
    params.push_back(
        std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bpm_sync", 1}, "BPM Sync", false));
    params.push_back(
        std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"fx_link", 1}, "FX Link", true));

    // User FX controls — absolute sends, zero is dry
    knob("reverb_mix", "Reverb Mix", 0.3f);
    knob("delay_mix", "Delay Mix", 0.3f);
    knob("chorus_mix", "Chorus Mix", 0.3f);
    knob("chaos", "Chaos", 0.12f);
    params.push_back(
        std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"layer1_enabled", 1}, "Layer 1", true));
    params.push_back(
        std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"layer2_enabled", 1}, "Layer 2", true));
    params.push_back(
        std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"layer3_enabled", 1}, "Layer 3", false));

    // Per-layer mixer controls
    knob("layer1_vol", "L1 Volume", 1.0f);
    knob("layer2_vol", "L2 Volume", 1.0f);
    knob("layer3_vol", "L3 Volume", 1.0f);
    knob("layer1_lp", "L1 Lowpass", 1.0f);
    knob("layer1_hp", "L1 Highpass", 0.0f);
    knob("layer2_lp", "L2 Lowpass", 1.0f);
    knob("layer2_hp", "L2 Highpass", 0.0f);
    knob("layer3_lp", "L3 Lowpass", 1.0f);
    knob("layer3_hp", "L3 Highpass", 0.0f);
    knob("layer1_atk", "L1 Attack", 0.5f);
    knob("layer1_rel", "L1 Release", 0.5f);
    knob("layer2_atk", "L2 Attack", 0.5f);
    knob("layer2_rel", "L2 Release", 0.5f);
    knob("layer3_atk", "L3 Attack", 0.5f);
    knob("layer3_rel", "L3 Release", 0.5f);

    // Macro knobs — unidirectional "shine boosts" (0=no effect/as-rolled, 1=full boost).
    // Default 0 so a fresh RAND sounds exactly as the randomizer designed it, with macros parked off.
    // No position can silence or break the patch — turning a knob only adds a creative flavor.
    knob("macro_bright", "Bright", 0.0f);
    knob("macro_texture", "Texture", 0.0f);
    knob("macro_move", "Wobble", 0.0f);
    knob("macro_unison", "Unison", 0.0f);

    // FX character knobs — these ARE the baseFX fields the user now drives directly.
    knob("drive_amount", "Drive", 0.5f);
    knob("reverb_size", "Reverb Size", 0.5f);
    knob("reverb_damp", "Reverb Damp", 0.5f);
    knob("delay_time", "Delay Time", 0.3f);
    knob("delay_feedback", "Delay FB", 0.3f);
    knob("chorus_rate", "Chorus Rate", 0.3f);
    knob("chorus_depth", "Chorus Depth", 0.3f);
    knob("phaser_mix", "Phaser Mix", 0.1f);

    // Master stereo width (0=mono, 1=neutral, 2=max spread)
    knob("master_width", "Width", 1.0f, 2.0f);

    // Per-layer pan (0=L, 0.5=C, 1=R)
    knob("layer1_pan", "L1 Pan", 0.5f);
    knob("layer2_pan", "L2 Pan", 0.5f);
    knob("layer3_pan", "L3 Pan", 0.5f);

    // Append only. Preserve every legacy ID, position and normalised scale.
    for (int i = -1; i < 3; ++i)
    {
        auto id = (i < 0 ? juce::String() : prefix(i)) + "seed_bank";
        params.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id,2},
            i < 0 ? juce::String("Seed Bank") : "Layer " + juce::String(i+1) + " Seed Bank", 0,9,0));
    }
    for (int i = -1; i < 3; ++i)
    {
        auto id = (i < 0 ? juce::String() : prefix(i)) + "seed_high";
        params.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id,3},
            i < 0 ? juce::String("Seed Hundreds of Millions") : "Layer " + juce::String(i+1) + " Seed High", 0,9,0));
    }
    return {params.begin(), params.end()};
}

// This creates the processor
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new BlandaAudioProcessor(); }
