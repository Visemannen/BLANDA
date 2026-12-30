#include "PluginEditor.h"
#include "BinaryData.h"

#if JUCE_WINDOWS
bool blandaWebViewStarted() noexcept;
#endif
#include "Presets/PresetManager.h"

static juce::String getArchetypeFromSeed(blanda::Seed seed) { return blanda::family(seed).name; }

static int familyFilter(const juce::String &name)
{
    for (int i=0; i<int(std::size(blanda::bank)); ++i)
        if (name == blanda::bank[i].name) return i;
    return -1;
}

BlandaAudioProcessorEditor::BlandaAudioProcessorEditor (BlandaAudioProcessor& p, PresetManager presets)
    : AudioProcessorEditor (&p), processor (p), library(std::move(presets)),
      webComponent (juce::WebBrowserComponent::Options{}
                    .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
                    .withNativeIntegrationEnabled ()
                    // Separate WebView2 profiles by host executable. Concurrent hosts
                    // sharing the same user data folder can display a blank editor.
                    .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2{}
                        .withUserDataFolder (juce::File::getSpecialLocation (juce::File::SpecialLocationType::userApplicationDataDirectory)
                                             .getChildFile ("BLANDA 2.0")
                                             .getChildFile ("WebView2_" + juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                                                                            .getFileNameWithoutExtension())))
                    .withResourceProvider ([this](const juce::String& url) -> std::optional<juce::WebBrowserComponent::Resource> {
                        if (! editorAlive.load()) return std::nullopt;

                        juce::String urlPath = url == "/" ? "index.html" : url.fromLastOccurrenceOf ("/", false, false);
                        if (urlPath.isEmpty()) urlPath = "index.html";

                        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
                        {
                            juce::String originalName = BinaryData::originalFilenames[i];

                            if (urlPath == originalName)
                            {
                                int size = 0;
                                const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);

                                if (data != nullptr)
                                {
                                    juce::String mimeType = "application/octet-stream";
                                    if (urlPath.endsWith (".html")) mimeType = "text/html";
                                    else if (urlPath.endsWith (".js")) mimeType = "text/javascript";
                                    else if (urlPath.endsWith (".css")) mimeType = "text/css";
                                    else if (urlPath.endsWith (".txt")) mimeType = "text/plain";
                                    else if (urlPath.endsWith (".png")) mimeType = "image/png";
                                    else if (urlPath.endsWith (".svg")) mimeType = "image/svg+xml";

                                    return juce::WebBrowserComponent::Resource {
                                        std::vector<std::byte> ((std::byte*)data, (std::byte*)data + size),
                                        mimeType
                                    };
                                }
                            }
                        }

                        return std::nullopt;
                    }, "juce")
                    .withNativeFunction ("control", [this](const juce::Array<juce::var>& args, auto done) {
                        if (!editorAlive.load() || args.isEmpty()) { done(false); return; }
                        if(args[0].toString()=="import" || args[0].toString()=="export" || args[0].toString()=="exportSaved")
                        {
                            chooseFile(args,done);
                            return;
                        }
                        if(args[0].toString()=="addCopies"){done(importCopies(args));return;}
                        if(args[0].toString()=="discardCopies"){pending.clear();done(true);return;}
                        if(args[0].toString()=="list"){
                            if(!scanner)scanner=std::make_unique<juce::ThreadPool>(1);
                            scanner->addJob([this,done](){
                                auto result=library.getPresetsAndCategories(&presetIndex,&editorAlive);
                                if(editorAlive.load())done(std::move(result));
                            });
                            return;
                        }
                        done(command(args));
                    })
                    .withEventListener ("playWheel", [this](juce::var event) {
                        if (!editorAlive.load() || !event.isObject()) return;
                        const auto type = event.getProperty("type", {}).toString();
                        const auto value = event.getProperty("value", {});
                        if (!value.isInt()) return;
                        if (type == "pitch")
                        {
                            bending = true;
                            processor.getDirector().playPitch(int(value));
                        }
                        else if (type == "release") releasePitch();
                        else if (type == "mod") processor.getDirector().playMod(int(value));
                        previousWheels = -1;
                    })
                    .withNativeFunction ("scopeControl", [this](const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                        if (!editorAlive.load() || args.size()!=3) { completion(false); return; }
                        landscape.mode = juce::jlimit(0, 2, int(args[0]));
                        landscape.focus = juce::jlimit(0, 3, int(args[1]));
                        landscape.enabled = bool(args[2]);
                        if (!landscape.enabled)
                        {
                            processor.display.setActive(false);
                            capturing = false;
                        }
                        completion(true);
                    })
                    .withNativeFunction ("resizeEditor", [this](const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                        if (! editorAlive.load()) { completion (juce::var (false)); return; }
                        if (args.size() >= 2)
                        {
                            int w = static_cast<int> (args[0]);
                            int h = static_cast<int> (args[1]);
                            // SafePointer guards against UAF if the editor is destroyed
                            // between this JS call and the async dispatch on the message thread.
                            juce::Component::SafePointer<BlandaAudioProcessorEditor> safeThis (this);
                            juce::MessageManager::callAsync ([safeThis, w, h] {
                                if (safeThis != nullptr) safeThis->setSize (juce::jlimit(660,1650,w), juce::jlimit(414,1035,h));
                            });
                        }
                        completion (juce::var (true));
                    }))
{
    webComponent.onPageFinishedLoading = [this]
    {
        if (! editorAlive.load()) return;
        releasePitch();
        previousWheels = -1;
        pageLoaded.store (true);
        startTimerHz (15);
    };

   #if JUCE_WINDOWS
    if (! blandaWebViewStarted())
    {
        setSize (1100, 690);
        return;
    }
   #endif
    addAndMakeVisible (webComponent);
    webComponent.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    setSize (1100, 690);
    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio (1260.0 / 790.0);
        c->setSizeLimits (660, 414, 1650, 1035);
    }

    // Timer is started inside the onPageFinishedLoading callback above, never
    // in the constructor. Emitting events before the first page load triggers
    // a JUCE 8.0.0 WebView2 bug that crashes the browser process on Windows.
}

BlandaAudioProcessorEditor::~BlandaAudioProcessorEditor()
{
    // Order matters:
    // 1. Flip editorAlive FIRST — every native-function lambda checks this
    //    at entry. If WebView2 dispatches a queued JS call during teardown,
    //    the lambda early-returns instead of touching half-destroyed state.
    // 2. Stop the timer so timerCallback cannot fire during teardown.
    // 3. Null the page-load callback so an in-flight WebView2 load
    //    notification cannot re-enter this object.
    // Do NOT call goToURL here — firing an async WebView2 navigation at
    // destruction time was observed to correlate with heap corruption.
    editorAlive.store (false);
    releasePitch();
    chooser.reset();
    scanner.reset(); // join before the browser and the index are destroyed
    processor.display.setActive(false);
    stopTimer();
    finishGesture();
    webComponent.onPageFinishedLoading = nullptr;
}

void BlandaAudioProcessorEditor::releasePitch()
{
    if (bending) processor.getDirector().releaseEditorPitch();
    bending = false;
}

void BlandaAudioProcessorEditor::timerCallback()
{
    if (! pageLoaded.load()) return;
    const bool visible = webComponent.isShowing();
    const bool capture = visible && landscape.enabled;
    if (capture != capturing)
    {
        capturing = capture;
        processor.display.discard();
        landscape.reset();
        processor.display.setActive(capture);
    }
    if (!visible) { releasePitch(); return; }

    // Reuse the display timer, even when the spectrum is paused. Wheel movement
    // must not rebuild the patch, mark a preset as edited or trigger selection.
    const int wheels = processor.getDirector().wheelPosition();
    if (wheels != previousWheels)
    {
        webComponent.emitEventIfBrowserIsVisible("midiWheels", wheels);
        previousWheels = wheels;
    }

    // Send control data only when a parameter, option or host state changed.
    const auto& params=processor.getParameters();
    previous.resize(size_t(params.size()),-1.f);
    auto ui=processor.options();
    bool changed=previousOptions!=ui || previousSession!=processor.session() || previousUndo!=processor.canUndo();
    for (int i=0;i<params.size();++i)
    {
        float v=params[i]->getValue();
        changed |= previous[i]!=v;
        previous[i]=v;
    }
    if (changed)
    {
        previousOptions=ui;
        previousSession=processor.session();
        previousUndo=processor.canUndo();
        auto settings=juce::JSON::parse(ui);
        auto flag=[&](const char *name,bool fallback=true){return bool(settings.getProperty(name,fallback));};
        blanda::Options opts{flag("l2Lock"),flag("l3Lock",false),flag("macroLink"),flag("wobbleLock"),
                             true,flag("widthLock")};
        selector.prepare(blanda::request(processor.context(opts),
                         familyFilter(settings.getProperty("family","All").toString())));
        webComponent.emitEventIfBrowserIsVisible("paramSync",uiState());
    }
    if (capturing)
    {
        auto frame=landscape.next(processor.display);
        if (frame.isNotEmpty()) webComponent.emitEventIfBrowserIsVisible("landscape",frame);
    }
}

namespace
{
constexpr const char* controls[]={
    "gain","macro_bright","macro_texture","macro_move","macro_unison","chaos","master_width",
    "drive_amount","reverb_size","reverb_damp","reverb_mix","delay_time","delay_feedback","delay_mix",
    "chorus_rate","chorus_depth","chorus_mix","phaser_mix",
    "layer1_vol","layer1_pan","layer1_atk","layer1_rel","layer1_lp","layer1_hp",
    "layer2_vol","layer2_pan","layer2_atk","layer2_rel","layer2_lp","layer2_hp",
    "layer3_vol","layer3_pan","layer3_atk","layer3_rel","layer3_lp","layer3_hp",
    "layer1_enabled","layer2_enabled","layer3_enabled","bpm_sync","fx_link"
};
}

juce::var BlandaAudioProcessorEditor::uiState()
{
    auto* obj=new juce::DynamicObject();
    juce::Array<juce::var> values,engines;
    for (auto id:controls) values.add(processor.getVTS().getParameter(id)->getValue());
    auto seed=processor.exactSeed();
    for (int j=0;j<3;++j)
    {
        const auto o=processor.origin(j);
        engines.add(PresetManager::engine(o.seed>=0?o.seed:seed,j,processor.exactSeed(j),o.seed>=0?o.routes:processor.layerRoutes()));
    }
    obj->setProperty("v",values);
    obj->setProperty("eng",engines);
    obj->setProperty("seed",juce::String(seed));
    obj->setProperty("family",getArchetypeFromSeed(seed));
    obj->setProperty("opts",processor.options());
    obj->setProperty("undo",processor.canUndo());
    obj->setProperty("hasOther",processor.hasOtherSlot());
    obj->setProperty("slot",processor.currentSlot());
    obj->setProperty("session",processor.session());
    processor.describe(*obj);
    return juce::var(obj);
}

void BlandaAudioProcessorEditor::finishGesture()
{
    if (dragging>=0) processor.getVTS().getParameter(controls[dragging])->endChangeGesture();
    dragging=-1;
    started=false;
}

juce::var BlandaAudioProcessorEditor::command(const juce::Array<juce::var>& args)
{
    const auto op=args[0].toString();
    auto str=[&](int i){return args[i].toString();};
    if (op=="state") return uiState();
    if (op=="openDiscord")
    {
        // Only this fixed invite may leave the editor. No URL from the web view.
        if (args.size()!=1) return false;
        const juce::String invite ("https://discord.com/invite/PeJfSu767P");
        if (juce::URL (invite).launchInDefaultBrowser()) return true;
        return invite; // The user can copy it if the OS could not open a browser.
    }
    if (op=="list") return library.getPresetsAndCategories();
    if (op=="begin" && args.size()==2)
    {
        auto i=int(args[1]);
        if(!juce::isPositiveAndBelow(i,36))return false;
        finishGesture();
        dragging=i;
        processor.getVTS().getParameter(controls[i])->beginChangeGesture();
        return true;
    }
    if (op=="end"){finishGesture();return uiState();}
    if (op!="set")finishGesture();
    if (op=="set" && args.size()==3)
    {
        const int i=int(args[1]);
        const float value=float(args[2]);
        if (!juce::isPositiveAndBelow(i,int(std::size(controls))) || !(value>=0 && value<=1)) return false;
        auto* p=processor.getVTS().getParameter(controls[i]);
        if (dragging!=i)finishGesture();
        if (p->getValue()!=value)
        {
            if(dragging<0)p->beginChangeGesture();
            processor.editValue(*p,value,p->getName(64),!started);
            if(dragging<0)p->endChangeGesture();else started=true;
        }
        return true;
    }
    if (op=="options" && args.size()==2)
    {
        if(processor.options()!=str(1)){processor.remember("Roll settings");processor.setOptions(str(1));}
        return true;
    }
    auto identify=[](const juce::String& name,const juce::String& cat){return cat+"/"+name;};
    // Serialise compare-and-write across cooperating hosts. Never wait on the audio thread.
    const bool files=op=="save"||op=="star"||op=="move"||op=="delete"||op=="load"||
                     op=="create"||op=="renameCat"||op=="deleteCat";
    std::unique_ptr<juce::InterProcessLock> bankLock;
    if(files){
        bankLock=std::make_unique<juce::InterProcessLock>("Wiseman-BLANDA-2-Presets");
        if(!bankLock->enter(75))return false;
    }
    const juce::ScopeGuard release([&]{if(bankLock)bankLock->exit();});
    if (op=="move" || op=="delete" || op=="star" || (op=="save" && bool(args[4])) || (op=="load" && args.size()==6))
        if (!library.unchanged(str(1),str(2),args.getLast().toString())) return false;
    if (op=="save" && args.size()==8)
    {
        const auto session=processor.session();
        const auto id=identify(str(1),str(2));
        const bool all=bool(args[6]),update=bool(args[4]);
        const int part=update?processor.updatePart(id,str(7)):0;
        if(part<0)return false;
        auto work=processor.takes();
        blanda::Takes saved;
        if(all)saved=work;
        else
        {
            if(update)
            {
                auto xml=library.readLibrary(str(1),str(2));
                if(!xml)return false;
                saved=PresetManager::readSet(xml.get());
                if(xml->getChildByName("Takes") && !saved.valid())return false;
                if(xml->getChildByName("VersionB"))
                {
                    auto legacy=blanda::Share::decode(xml.get(),str(1));
                    if(!legacy.valid()||!legacy.b.isValid())return false;
                    saved.items[0].state=legacy.a;saved.items[1].state=legacy.b;
                }
                if(!saved.has(part) && (part!=0 || xml->getChildByName("VTS")))return false;
            }
            saved.items[part]=work.items[work.active];
        }
        if(!saved.valid() || (update&&!library.unchanged(str(1),str(2),str(7))))return false;
        auto ok=library.saveSet(str(1),str(2),bool(args[3]),update,str(5),saved);
        if(ok && processor.session()==session && processor.currentSlot()==work.active)
            processor.savedTakes(saved,id,library.stamp(str(1),str(2)),all,update);
        return ok;
    }
    if (op=="star" && args.size()==5){
        if(!library.setPresetFavourite(str(1),str(2),bool(args[3])))return false;
        auto id=identify(str(1),str(2));
        processor.remapPreset(id,id,library.stamp(str(1),str(2)));return true;
    }
    if (op=="move" && (args.size()==6||args.size()==7)){
        auto tags=str(5);
        if(!library.relocate(str(1),str(2),str(3),str(4),args.size()==7?&tags:nullptr))return false;
        processor.remapPreset(identify(str(1),str(2)),identify(str(3),str(4)),library.stamp(str(3),str(4)));return true;
    }
    if (op=="delete" && args.size()==4){
        if(!library.deletePreset(str(1),str(2)))return false;
        processor.remapPreset(identify(str(1),str(2)),{},{});return true;
    }
    if (op=="create" && args.size()==2) return library.createCategory(str(1));
    if ((op=="renameCat" && args.size()==3)||(op=="deleteCat" && args.size()==2)){
        auto before=library.getPresetsAndCategories();
        auto dest=op=="renameCat"?str(2):juce::String();
        if(!(op=="renameCat"?library.renameCategory(str(1),dest):library.deleteCategory(str(1))))return false;
        if(auto* rows=before["presets"].getArray())
            for(auto& row:*rows)if(row["cat"].toString()==str(1)){
                auto name=row["name"].toString();
                processor.remapPreset(identify(name,str(1)),identify(name,dest),library.stamp(name,dest));
            }
        return true;
    }
    if (op=="load" && args.size()==6)
    {
        const int choice=int(args[4]),dest=int(args[3]);
        if(!blanda::Takes::validSlot(dest))return false;
        if(choice==-1)
        {
            auto xml=library.readLibrary(str(1),str(2));
            auto t=PresetManager::readSet(xml.get());
            if(!t.valid())return false;
            if(!xml->getChildByName("Takes")){t.active=dest;if(!t.valid())return false;}
            if(!processor.loadTakes(t,identify(str(1),str(2)),str(5)))return false;
            return uiState();
        }
        if(!blanda::Takes::validSlot(choice))return false;
        auto preset=library.load(str(1),str(2),choice);
        if (!blanda::valid(preset.seed)) return false;
        processor.compare(dest);
        if (preset.state.isValid()) processor.restore(preset.state);
        else
        {
            processor.loadSeedOnly(preset.seed,preset.sync);
            processor.setOptions(preset.options);
        }
        const auto source=PresetManager::readSet(library.readLibrary(str(1),str(2)).get());
        processor.takeAction("rename",dest,source.items[choice].name);
        processor.markPreset(identify(str(1),str(2)),str(5),choice);
    }
    else if (op=="compare" && args.size()==3) processor.compare(int(args[1]),bool(args[2]));
    else if(op=="take" && args.size()==4)
    {
        if(!processor.takeAction(str(1),int(args[2]),str(3)))return false;
    }
    else if(op=="buildTake" && args.size()==5)
    {
        if(!processor.buildTake({int(args[1]),int(args[2]),int(args[3]),int(args[4])}))return false;
    }
    else if (op=="undo") processor.undo();
    else if (op=="redo") processor.redo();
    else if (op=="driveHold" && args.size()==2) processor.setDriveHold(bool(args[1]));
    else if (op=="base" && args.size()==3 && blanda::valid(blanda::parseSeed(str(1))))processor.baseSeed(blanda::parseSeed(str(1)),bool(args[2]));
    else if (op=="layer" && args.size()==3) processor.rollLayer(int(args[1]),blanda::parseSeed(str(2)));
    else if (args.size()==2 && (op=="all" || op=="fx" || op=="macro" || op=="randomTake"))
    {
        // Resolve locks and family in native event order. A delayed browser echo
        // must not reuse the previous selection after a filter change.
        auto settings=juce::JSON::parse(processor.options());
        auto flag=[&](const char *name,bool fallback=true){return bool(settings.getProperty(name,fallback));};
        blanda::Options opts{flag("l2Lock"),flag("l3Lock",false),flag("macroLink"),flag("wobbleLock"),
                             flag("chaosLock"),flag("widthLock")};
        auto seed=blanda::parseSeed(str(1));
        const bool randomTake=op=="randomTake";
        if(randomTake && (processor.freeTake()<0 || (flag("holdL1",false)&&flag("holdL2",false)&&flag("holdL3",false))))return false;
        if ((op=="all"||randomTake) && str(1)=="next" && (flag("holdL1",false) || flag("holdL2",false) || flag("holdL3",false)))
            seed=juce::Random::getSystemRandom().nextInt(1000000000);
        else if ((op=="all"||randomTake) && str(1)=="next")
            seed=selector.next(blanda::request(processor.context(opts),
                               familyFilter(settings.getProperty("family","All").toString())));
        if(randomTake && (!blanda::valid(seed)||!processor.takeAction("duplicate",0)))return false;
        if (!blanda::valid(seed)) return false;
        if (op=="macro") processor.rollMacros(seed,opts.wobble);
        else if (op=="fx") processor.rollEffects(seed,opts.chaos,opts.width);
        else processor.newSound(seed,opts.second,opts.third,opts.macros,opts.wobble,opts.chaos,opts.width);
    }
    else return false;
    return uiState();
}

void BlandaAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    if (! webComponent.isVisible())
    {
        g.setColour (juce::Colours::white);
        g.drawFittedText ("BLANDA 2.0\nThe editor could not start. Install or repair the Microsoft Edge WebView2 "
                          "Evergreen Runtime and restart your host.\nSee the user guide for system requirements.",
                          getLocalBounds().reduced (24), juce::Justification::centred, 5);
    }
}

void BlandaAudioProcessorEditor::resized()
{
    webComponent.setBounds (getLocalBounds());

    // Guard: resized() fires from setSize() in the constructor, BEFORE
    // onPageFinishedLoading has set pageLoaded = true. Emitting events before
    // the first page load triggers a JUCE 8.0.0 WebView2 bug that crashes the
    // browser process on Windows.
    if (! pageLoaded.load()) return;

    auto* obj = new juce::DynamicObject();
    obj->setProperty ("w", getWidth());
    obj->setProperty ("h", getHeight());
    webComponent.emitEventIfBrowserIsVisible ("windowResized", juce::var (obj));
}

void BlandaAudioProcessorEditor::chooseFile(const juce::Array<juce::var>& args,Completion done)
{
    if(browsing){done("A file picker is already open.");return;}
    finishGesture();
    const auto session=processor.session();
    const auto op=args[0].toString();
    const bool reading=op=="import";
    blanda::Share patch;
    if(op=="export" && args.size()==4)
    {
        patch.name=args[1].toString(); patch.tags=args[2].toString();
        auto work=processor.takes();
        if(bool(args[3]))patch.takes=work;
        else patch.takes.items[0]=work.items[work.active];
        patch.a=patch.takes.items[patch.takes.active].state;
    }
    else if(op=="exportSaved" && args.size()==4)
    {
        auto name=args[1].toString(),cat=args[2].toString();
        if(!library.unchanged(name,cat,args[3].toString())){done("File changed. Reopen the library.");return;}
        auto x=library.readLibrary(name,cat);
        if(!library.unchanged(name,cat,args[3].toString())){done("File changed. Reopen the library.");return;}
        patch=blanda::Share::decode(x.get(),name);
        patch.name=name;
    }
    else if(!reading){done(false);return;}
    if(!reading && (!patch.valid() || !PresetManager::portableName(patch.name)))
    {done("Check the preset name and format.");return;}
    using Browser=juce::FileBrowserComponent;
    auto flags=Browser::canSelectFiles | (reading ? Browser::openMode|Browser::canSelectMultipleItems : Browser::saveMode);
    auto initial=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    if(!reading)initial=initial.getChildFile(patch.name+".blanda");
    chooser=std::make_unique<juce::FileChooser>(reading?"Import presets":"Export preset · Choose a new file",
        initial,reading?"*.blanda;*.xml":"*.blanda",true,false,this);
    browsing=true;
    juce::Component::SafePointer<BlandaAudioProcessorEditor> safe(this);
    chooser->launchAsync(flags,[safe,session,reading,patch,done](const juce::FileChooser& picker){
        if(!safe || !safe->editorAlive.load())return;
        safe->browsing=false;
        if(session!=safe->processor.session()){done(false);return;}
        auto files=picker.getResults();
        if(files.isEmpty()){done(false);return;}
        if(!reading)
        {
            auto f=files.getFirst();
            if(!f.hasFileExtension("blanda"))f=f.getSiblingFile(f.getFileName()+".blanda");
            done(patch.write(f)?"Preset exported.":"Could not export. Choose a new name in a writable folder.");
            return;
        }
        safe->pending.clear();
        safe->previewSession=session;
        juce::Array<juce::var> rows;
        for(auto& f:files)
        {
            if(!safe->editorAlive.load())return;
            auto x=PresetManager::readExternal(f);
            auto copy=blanda::Share::decode(x.get(),f.getFileNameWithoutExtension(),f.hasFileExtension("blanda"));
            juce::DynamicObject::Ptr row=new juce::DynamicObject();
            row->setProperty("name",copy.valid()?copy.name:f.getFileName());
            row->setProperty("error",copy.error);row->setProperty("note",copy.note);
            row->setProperty("tags",copy.tags);
            juce::StringArray versions;
            if(copy.valid())
            {
                auto describe=[&](auto state, int i,juce::String name){
                    auto id=PresetManager::record(state).seed;
                    versions.add(blanda::Takes::letter(i)+" · "+(name.isEmpty()?juce::String():name+" · ")+
                        juce::String(blanda::family(id).name)+" · "+juce::String(id));
                };
                if(copy.takes.valid())
                {
                    for(int i=0;i<26;i++)if(copy.takes.has(i))
                        describe(copy.takes.items[i].state,i,copy.takes.items[i].name);
                }
                else{describe(copy.a,0,{});if(copy.b.isValid())describe(copy.b,1,{});}
            }
            row->setProperty("versions",versions);
            rows.add(juce::var(row.get()));
            safe->pending.push_back(std::move(copy));
        }
        done(rows);
    });
}

juce::var BlandaAudioProcessorEditor::importCopies(const juce::Array<juce::var>& args)
{
    if(args.size()!=4 || previewSession!=processor.session() || !args[1].isArray() ||
       args[1].size()!=int(pending.size()))return false;
    juce::InterProcessLock lock("Wiseman-BLANDA-2-Presets");
    if(!lock.enter(75))return false;
    const juce::ScopeGuard guard([&]{lock.exit();});
    juce::Array<juce::var> results;
    int i=0;
    for(auto& patch:pending)
    {
        auto name=args[1][i++].toString();
        bool added=previewSession==processor.session() && patch.add(library,name,args[2].toString(),bool(args[3]));
        results.add(added);
    }
    pending.clear();
    return results;
}
