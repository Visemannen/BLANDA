#pragma once
#include "Presets/PresetManager.h"
static void skinTests()
{
    auto a=std::make_unique<Synth>(), other=std::make_unique<Synth>();
    auto& p=*a;
    p.prepareToPlay(48000,64);
    p.newSound(16777217,true,true);
    p.rollLayer(2,99999999);
    p.setOptions(R"({"family":"Keys","l3Lock":true})");
    p.editChaos(.876f);
    auto first=p.snapshot();
    p.compare(1);
    check(p.currentSlot()==1 && !p.canUndo() && p.snapshot().isEquivalentTo(first),"clone A");
    p.newSound(10000000);
    p.rollEffects(12345678,true,true);
    p.setOptions("{}");
    auto second=p.snapshot();
    juce::AudioBuffer<float> buf(2,64);
    juce::MidiBuffer midi;
    for(int i=0;i<256;++i)
    {
        if(i%16==0)on(midi,55);
        if(i%16==15)midi.addEvent(Midi::allNotesOff(1),15);
        p.compare(i%2);
        tick(p,buf,midi);
        check(p.snapshot().isEquivalentTo(i%2?second:first),"A/B state drift");
        check(p.getLatencySamples()==4 && other->exactSeed()==1377 && !other->hasOtherSlot(),"instance isolation");
    }
    juce::MemoryBlock state;
    p.getStateInformation(state);
    other->compare(1);
    other->setStateInformation(state.getData(),int(state.getSize()));
    check(other->hasOtherSlot() && other->currentSlot()==1 && other->exactSeed()==10000000&&!other->canUndo(),"host recall B");
    other->compare(0);
    check(other->exactSeed()==16777217 && other->exactSeed(2)==99999999&&!other->canUndo(),"host recall A");
    other->getStateInformation(state);
    other->setStateInformation(state.getData(),int(state.getSize()));
    check(other->currentSlot()==0&&other->hasOtherSlot()&&!other->snapshot().getChildWithName("BlandaSession").isValid(),"no recursive state");
    other->compare(1);
    check(other->exactSeed()==10000000,"inactive B from A project");
    other->loadPair(first,second,0,"/Pair","1");
    check(other->currentSlot()==0 && other->exactSeed()==16777217 && other->canUndo(),"pair A");
    other->compare(1);
    check(other->exactSeed()==10000000 && other->canUndo(),"pair B");
    other->undo();
    check(other->exactSeed()==10000000,"pair undo");
    {
        juce::MemoryBlock old;
        Synth::copyXmlToBinary(*first.createXml(),old);
        other->setStateInformation(old.getData(),int(old.getSize()));
        check(!other->hasOtherSlot() && other->currentSlot()==0 && other->exactSeed()==16777217,"old project");
        other->compare(1);
        other->getStateInformation(old);
        other->setStateInformation(old.getData(),int(old.getSize()));
        check(other->snapshot().isEquivalentTo(other->otherSnapshot()),"identical after project reload");
        auto ref=std::make_unique<Synth>(), test=std::make_unique<Synth>();
        for(auto* obj:{ref.get(),test.get()}){
            obj->prepareToPlay(48000,64);
            obj->newSound(16777217,true,true);
            set(*obj,"fx_link",0);
            obj->compare(1);
            set(*obj,"fx_link",1);
        }
        Buffer compareBuffer(2,64);
        juce::MidiBuffer referenceMidi;
        on(midi,55);on(referenceMidi,55);
        for(int i=0;i<80;i++){
            if(i==32)test->compare(0);
            tick(*test,buf,midi);tick(*ref,compareBuffer,referenceMidi);
            for(int c=0;c<2;++c)
                check(std::memcmp(buf.getReadPointer(c),compareBuffer.getReadPointer(c),64*sizeof(float))==0,"FX Link interrupted held note");
        }
        check(test->getVTS().getRawParameterValue("fx_link")->load()==0,"FX link restored");
    }
    p.undo();p.undo();
    check(!p.canUndo() && p.snapshot().isEquivalentTo(first),"B history");
    p.compare(0);
    p.undo();
    check(p.exactSeed()==16777217 && p.exactSeed(2)==-1,"A history");
    p.compare(1,true);
    auto copy=p.snapshot();
    p.newSound(0);
    p.compare(1);
    check(!p.canUndo() && p.snapshot().isEquivalentTo(copy),"copy is independent");
    for(int i=0;i<35;++i)p.rollMacros(i,true);
    for(int i=0;i<24;++i){check(p.canUndo(),"24 undo");p.undo();}
    check(!p.canUndo(),"history limit");

    auto folder=juce::File::getCurrentWorkingDirectory().getNonexistentChildFile("SkinChecks","",false);
    PresetManager pm(folder);
    check(pm.createCategory("Studio"),"create");
    auto save=[&](juce::String name,juce::String cat="",bool overwrite=false){
        return pm.savePreset(name,p.exactSeed(),false,"","",cat,false,p.options(),p.snapshot().createXml(),overwrite);
    };
    check(!save("../bad")&&!save("x","..")&&!save("CON")&&!save("a\\b")&&!pm.deleteCategory(""),"reject paths");
    check(save("É & Ω","Studio")&&!save("É & Ω","Studio"),"no clobber");
    check(save("É & Ω")&&!pm.deleteCategory("Studio"),"folder collision");
    check(!pm.relocate("É & Ω","Studio","É & Ω",""),"move collision");
    check(pm.renameCategory("Studio","Test")&&pm.relocate("É & Ω","Test","B","Test"),"move");
    auto txt=folder.getChildFile("Test/other.txt");
    check(txt.replaceWithText("guard")&&!pm.deleteCategory("Test")&&txt.existsAsFile(),"other files");
    check(txt.deleteFile()&&pm.deleteCategory("Test")&&pm.setPresetFavourite("B","",true),"move to root");
    check(pm.load("B","").fav,"favourite");
    for(int i=0;i<120;++i)
    {
        p.newSound(i==0?0:99999999-i*756871,true,i%2==0);
        p.rollLayer(i%3,i==2?0:99999999-i);
        tick(p,buf,midi);
        check(save("B","",true),"overwrite");
        auto r=pm.load("B","");
        check(r.seed==p.exactSeed(),"index seed");
        for (int j=0;j<3;++j)
        {
            auto variant=r.number("layer"+juce::String(j+1)+"_",-1);
            check(variant==p.exactSeed(j) &&
                  PresetManager::engine(r.seed,j,variant,{int(r.state.getProperty("layerRoutes",0))})==p.getDirector().getLayerEngineTag(j),"index engine");
        }
    }
    check(pm.savePreset("Pair",16777217,false,"","","",false,"",first.createXml(),false,"Warm, Intro",second.createXml()),"pair save");
    check(pm.load("Pair","",1).seed==10000000 && pm.load("Pair","").number("layer3_",-1)==99999999,"pair versions");
    auto stamp=pm.stamp("Pair","");
    auto index=pm.getPresetsAndCategories();
    bool found=false;
    for(auto& row:*index["presets"].getArray())if(row["name"].toString()=="Pair"){
        found=row["tags"].toString()=="Warm, Intro"&&row["second"]["seed"].toString()=="10000000"&&row.hasProperty("phaser")&&row["vol"].size()==3;
    }
    check(found && pm.setPresetFavourite("Pair","",true)&&!pm.unchanged("Pair","",stamp)&&pm.load("Pair","",1).seed==10000000,"pair metadata and conflict");
    check(pm.deletePreset("Pair",""),"pair cleanup");
    check(pm.savePreset("Old",1377,true,"","","",false,""),"legacy save");
    check(pm.load("Old","").seed==1377 && !pm.load("Old","").state.isValid(),"seed-only");
    auto bad=folder.getChildFile("broken.xml");
    check(bad.replaceWithText("<BLANDA_PRESET seed=\"12\"><VTS/></BLANDA_PRESET>"),"bad write");
    check(pm.load("broken","").seed<0 && int(pm.getPresetsAndCategories()["skipped"])==1,"corrupt VTS");
    check(bad.deleteFile()&&pm.deletePreset("B","")&&pm.deletePreset("É & Ω","")&&pm.deletePreset("Old","")&&folder.deleteFile(),"cleanup");
    std::cout<<"Skins A/B 256 held switches, isolation, undo, host recall, preset safety and 360 engine tags OK\n";
}
