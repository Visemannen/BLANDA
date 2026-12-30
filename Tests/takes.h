#pragma once
#include "Presets/Share.h"
// Explicit opt-in. Scan and recall without writing to a preset directory.
static void readOnlyBank(const juce::File& root)
{
    check(root.isDirectory(),"missing bank");
    PresetManager pm(root);
    const auto list=pm.getPresetsAndCategories();
    check(int(list["skipped"])==0,"skipped presets");
    int count=0;
    auto p=std::make_unique<Synth>(), q=std::make_unique<Synth>();
    for(auto& row:*list["presets"].getArray())
    {
        const auto x=pm.readLibrary(row["name"].toString(),row["cat"].toString());
        auto set=PresetManager::readSet(x.get());
        if(set.valid())check(p->loadTakes(set,{},{}),"read preset");
        else
        {
            const auto r=PresetManager::decode(x.get(),0);
            check(blanda::valid(r.seed),"invalid seed-only preset");
            p->loadSeedOnly(r.seed,r.sync);
        }
        juce::MemoryBlock data;
        p->getStateInformation(data);q->setStateInformation(data.getData(),int(data.getSize()));
        check(p->exactSeed()==q->exactSeed(),"seed restored");
        p->prepareToPlay(48000,256);q->prepareToPlay(48000,256);
        check(diff(render(*p,55,120,true),render(*q,55,120,true))==0,"preset project audio");
        auto patch=blanda::Share::decode(x.get(),row["name"].toString());
        check(patch.valid(),"legacy import");
        ++count;
    }
    check(count>0,"empty bank");
    std::cout<<count<<" presets read and recalled with identical audio"<<std::endl;
}
static void takeTests()
{
    using namespace blanda;
    auto first=std::make_unique<Synth>(), second=std::make_unique<Synth>();
    auto& p=*first;auto& q=*second;
    p.prepareToPlay(48000,256);q.prepareToPlay(48000,256);
    auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(juce::Uuid().toString());
    check(root.createDirectory().wasOk(),"isolated takes bank");
    const juce::ScopeGuard guard([&]{root.deleteRecursively();});
    PresetManager library(root);
    p.newSound(123456789,true,true);
    auto a=p.snapshot();
    check(!p.takeAction("remove",0),"never remove last take");
    for(int i=1;i<26;i++)
    {
        check(p.takeAction("duplicate",0)&&p.currentSlot()==i&&!p.canUndo(),"duplicate with clean history");
        p.newSound(100000000+i,true,true);
        p.rollEffects(1000+i);
        check(p.takeAction("rename",i,juce::String::fromUTF8("Kör & <test> ")+juce::String(i)),"unicode take");
    }
    check(!p.takeAction("duplicate",0)&&!p.buildTake({0,1,2,3}),"full bank");
    p.takeAction("pin",24);
    auto full=p.takes();
    check(full.valid()&&full.pin==24&&full.active==25&&full.size()==26,"reference");
    p.compare(0);
    check(p.snapshot().isEquivalentTo(a),"original survived");
    p.compare(25);p.undo();p.compare(24);p.compare(25);p.redo();
    check(p.snapshot().isEquivalentTo(full.items[25].state),"redo survives switching");
    auto project=[&]{
        juce::MemoryBlock data;
        p.getStateInformation(data);q.setStateInformation(data.getData(),int(data.getSize()));
        return data.getSize();
    };
    auto bytes=project();
    check(q.currentSlot()==25 && !q.canUndo() && q.takes().pin==24,"project Z");
    for(int i=0;i<26;i++)
    {
        q.compare(i);
        check(q.exactSeed()==(i?100000000+i:123456789),"project recipe");
        check(q.takes().items[i].name==full.items[i].name,"project name");
    }
    check(library.saveSet("Full","",true,false,"tags",full),"save all");
    auto file=library.readLibrary("Full","");
    auto saved=PresetManager::readSet(file.get());
    check(saved.valid()&&saved.size()==26&&saved.active==25&&saved.other==25,"full restore");
    auto oldStamp=library.stamp("Full","");
    p.savedTakes(full,"/Full",oldStamp,true,false);
    p.rollLayer(1,876543210);
    p.compare(4);p.rollEffects(9999);
    auto work=p.takes();
    auto part=p.updatePart("/Full",oldStamp);
    check(part==4 && p.updatePart("/Full","stale")==-1,"update targets loaded part");
    saved.items[part]=work.items[4];
    check(library.saveSet("Full","",true,true,"tags",saved),"update only E");
    auto edited=PresetManager::readSet(library.readLibrary("Full","").get());
    for(int i=0;i<26;i++)
        check(edited.items[i].state.isEquivalentTo(i==4?saved.items[i].state:PresetManager::readSet(file.get()).items[i].state) ||
              (i==4 && edited.items[i].state.createXml()->isEquivalentTo(saved.items[i].state.createXml().get(),true)),"siblings preserved");
    p.savedTakes(saved,"/Full",library.stamp("Full",""),false,true);
    check(!library.unchanged("Full","",oldStamp),"conflicting edit");
    p.compare(25);
    juce::DynamicObject::Ptr status=new juce::DynamicObject();p.describe(*status);
    check(bool(status->getProperty("dirty")),"unsaved Z stays dirty");
    check(p.takeAction("remove",24)&&p.takes().valid()&&!p.takes().has(24),"remove pinned");
    check(p.takeAction("remove",25)&&p.takes().valid(),"remove active");
    check(!p.buildTake({0,1,2,26}) && !p.buildTake({0,1,2,25}),"reject missing or invalid source");
    // All three donor layers use the same engine type, with independent seeds.
    for(int i=0;i<3;i++)
    {
        p.compare(i);
        int seed=10000+i*100;
        while(seed<200000&&arrangement(seed).engine[i]!=Sub)++seed;
        p.newSound(seed,true,true);
    }
    p.compare(3);p.rollEffects(1638399);
    auto original=p.takes();
    check(p.buildTake({0,1,2,3}) && p.currentSlot()==24,"build into lowest free slot");
    auto blend=p.snapshot();
    for(int i=0;i<3;i++){
        auto donor=PresetManager::record(original.items[i].state);
        check(p.origin(i).seed==donor.seed && arrangement(donor.seed).engine[i]==Sub,"donor origin");
        for(auto item:donor.state)if(item["id"].toString().startsWith("layer"+juce::String(i+1)+"_"))
            check(float(item["value"])==float(blend.getChildWithProperty("id",item["id"])["value"]),"exact donor parameters");
    }
    check(p.buildTake({24,24,24,24}),"build from built take");
    check(render(p,55,120,true).getMagnitude(0,120*256)>0,"blend generates audio");
    project();
    check(q.takes().size()==26 && q.currentSlot()==25,"nested blend project");
    p.prepareToPlay(48000,256);q.prepareToPlay(48000,256);
    check(diff(render(p,55,120,true),render(q,55,120,true))==0,"identical reloaded blend audio");
    check(p.takeAction("remove",0),"sparse bank");
    Share share;share.takes=p.takes();share.a=p.snapshot();share.name="Takes";
    auto dest=root.getChildFile("Example.blanda");
    check(share.write(dest)&&!share.write(dest),"export full set");
    auto imported=Share::decode(PresetManager::readExternal(dest).get(),"",true);
    check(imported.valid()&&imported.takes.size()==25&&!imported.takes.has(0),"import gaps");
    check(imported.add(library,"Saved","",false),"add as copy");
    check(q.loadTakes(imported.takes,"/Saved","a"),"restore imported");
    check(q.origin(0).seed==p.origin(0).seed,"origin round trip");
    auto index=library.getPresetsAndCategories();
    check(index["presets"].size()==2,"index all presets");
    for(int i=0;i<5;i++){
        auto bad=share.xml();auto* list=bad->getChildByName("Takes");
        auto* t=list->getFirstChildElement();
        if(i==0)t->setAttribute("slot",26);
        if(i==1)t->setAttribute("slot",2);
        if(i==2)t->getFirstChildElement()->setAttribute("origin0","bad");
        if(i==3)list->setAttribute("pin",0);
        if(i==4)t->getFirstChildElement()->getFirstChildElement()->setAttribute("value","NaN");
        check(!Share::decode(bad.get(),"",true).valid(),"invalid bank rejected as a unit");
    }
    // Original A/B project encoding, including an edited inactive A.
    auto xml=full.items[1].state.createXml();
    auto* session=xml->createNewChildElement("BlandaSession");
    session->setAttribute("active",1);
    auto* old=session->createNewChildElement("Other");
    old->setAttribute("edited",true);old->addChildElement(a.createXml().release());
    juce::MemoryBlock legacy;
    Synth::copyXmlToBinary(*xml,legacy);
    q.setStateInformation(legacy.getData(),int(legacy.getSize()));
    check(q.currentSlot()==1 && q.exactSeed()==100000001 && q.takes().size()==2,"old active B");
    q.compare(0);
    check(q.exactSeed()==123456789 && !q.canUndo(),"old inactive A");
    std::cout<<"Takes A-Z, per-take update, build, import and old session OK. Project bytes "<<bytes<<std::endl;
}
