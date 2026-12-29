#pragma once
#include "Presets/Share.h"
static void sharingTests()
{
    using namespace blanda;
    using T=juce::ValueTree;
    Synth a,b;
    for(int i=1;i<100;i++)
        for(int id:{i*10000000-1,i*10000000})
        {
            a.newSound(id);
            for(int j=0;j<3;j++){a.rollLayer(j,id);check(a.exactSeed(j)==id,"layer boundary");}
            check(a.exactSeed()==id,"bank boundary");
        }
    a.setDriveHold(true);
    a.setOptions(R"({"family":"Bass","l2Lock":false,"l3Lock":true,"macroLink":false})");
    set(a,"drive_amount",.92f);
    auto requestA=request(a.context({}),7);
    check(patchFor(123456789,requestA.ctx).ctl.fx.drive==.92f,"preview Drive Hold");
    set(a,"gain",.38f);set(a,"fx_link",0);set(a,"bpm_sync",1);
    auto before=a.snapshot();
    a.baseSeed(999999999,false);b.baseSeed(999999999,false);
    auto value=[](T t,juce::String key){return float(t.getChildWithProperty("id",key)["value"]);};
    auto same=[&](T t,T u,bool shared=false){
        check(t.getNumChildren()==53 && u.getNumChildren()==53,"53 parameters");
        for(auto c:t){
            auto id=c["id"].toString();
            if(shared && (id=="gain"||id=="fx_link"))continue;
            check(value(t,id)==value(u,id),id.toRawUTF8());
        }
        check(int(t.getProperty("layerRoutes",0))==int(u.getProperty("layerRoutes",0)),"layer routes");
        if(!shared)for(auto key:{"fxModel","chaosModel","driveHold","lastDrive","recipeVersion","ui_state"})
            check(t[key].toString()==u[key].toString(),key);
    };
    same(a.snapshot(),b.snapshot(),true);
    check(a.driveHeld() && a.options()==before["ui_state"].toString() && value(a.snapshot(),"gain")==value(before,"gain"),"local preferences");
    a.undo();same(before,a.snapshot());a.redo();check(a.exactSeed()==lastSeed,"seed redo");
    a.undo();
    auto drive=a.getVTS().getParameter("drive_amount");
    a.editValue(*drive,0,"Drive",true);
    auto off=a.snapshot();
    a.baseSeed(100000001,true);
    auto x=a.snapshot();
    for(auto key:{"chaos","master_width","bpm_sync","drive_amount","reverb_size","reverb_damp","reverb_mix",
                  "delay_time","delay_feedback","delay_mix","chorus_rate","chorus_depth","chorus_mix","phaser_mix"})
        check(value(x,key)==value(off,key),"Keep FX");
    check(float(x["lastDrive"])==.92f && value(x,"drive_amount")==0,"SAT stored");
    for(int i=0;i<3;i++)a.rollLayer(i,lastSeed-i);
    a.setOptions(R"({"holdL1":true,"holdL2":false,"holdL3":true,"l3Lock":true,"dialLocks":261910})");
    x=a.snapshot();
    b.newSound(900000001);
    b.rollEffects(123123123,true,true);
    b.rollLayer(1,905432176);
    auto y=b.snapshot();
    Share pair;pair.name=juce::String::fromUTF8("Café");pair.tags="Warm, Metal";pair.a=x;pair.b=y;
    auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(juce::Uuid().toString());
    check(dir.createDirectory().wasOk(),"test bank");
    auto f=dir.getChildFile("Sound.blanda");
    check(pair.write(f)&&!pair.write(f),"pair export no overwrite");
    auto xml=PresetManager::readExternal(f);
    check(xml && !xml->hasAttribute("category")&&!xml->hasAttribute("revision")&&!xml->hasAttribute("modified"),"private metadata");
    auto received=Share::decode(xml.get(),"",true);
    check(received.valid() && received.name==pair.name && received.tags==pair.tags,"pair preview");
    same(received.a,x);same(received.b,y);
    PresetManager pm(dir);
    check(received.add(pm,"Imported","",true)&&!received.add(pm,"Imported","",false),"new copy");
    auto ra=pm.load("Imported",""),rb=pm.load("Imported","",1);
    check(ra.fav && rb.seed==900000001 && ra.seed==100000001,"index after import");
    Synth c;
    c.loadPair(ra.state,rb.state,1,"/Imported","1");
    same(c.snapshot(),y);c.compare(0);same(c.snapshot(),x);
    c.prepareToPlay(48000,256);a.prepareToPlay(48000,256);
    check(diff(render(a,55,300,true),render(c,55,300,true))==0,"A fresh audio");
    Synth d;
    d.restore(rb.state);d.prepareToPlay(48000,256);b.prepareToPlay(48000,256);
    check(diff(render(b,55,300,true),render(d,55,300,true))==0,"B fresh audio");
    juce::MemoryBlock project;c.getStateInformation(project);d.setStateInformation(project.getData(),int(project.getSize()));
    same(d.snapshot(),x);d.compare(1);same(d.snapshot(),y);
    auto bad=[&](auto modify){
        auto doc=pair.xml();auto* side=doc->getChildByName("VersionB")->getFirstChildElement();
        modify(*doc,*side);check(!Share::decode(doc.get(),"",true).valid(),"corrupt pair accepted");
    };
    bad([](auto& doc,auto&){doc.setAttribute("formatVersion",2);});
    bad([](auto&,auto& t){t.setAttribute("recipeVersion",14);});
    bad([](auto&,auto& t){t.getFirstChildElement()->setAttribute("value",2.4);});
    bad([](auto&,auto& t){t.getFirstChildElement()->setAttribute("id","seed_bank");});
    bad([](auto&,auto& t){t.removeChildElement(t.getFirstChildElement(),true);});
    bad([](auto& doc,auto&){doc.removeChildElement(doc.getChildByName("VersionB"),true);});
    bad([](auto&,auto& t){t.removeAttribute("lastDrive");});
    bad([](auto&,auto& t){t.setAttribute("ui_state",R"({"dialLocks":1})");});
    bad([](auto&,auto& t){t.setAttribute("ui_state",R"({"dialLocks":"invalid"})");});
    bad([](auto&,auto& t){t.setAttribute("layerRoutes",7);});
    bad([](auto&,auto& t){t.setAttribute("layerRoutes",2);}); // would share L2's engine
    bad([](auto&,auto& t){t.setAttribute("layerRoutes","4.25");});
    pair.b={};auto single=dir.getChildFile("Single.blanda");
    check(pair.write(single)&&Share::decode(PresetManager::readExternal(single).get(),"",true).valid(),"single");
    juce::XmlElement old("BLANDA_PRESET");old.setAttribute("seed","1377");
    auto historic=Share::decode(&old,"Old");
    check(historic.valid()&&value(historic.a,"seed_high")==0,"legacy seed");
    auto legacy=x.createCopy();legacy.setProperty("recipeVersion",12,nullptr);
    for(int i=legacy.getNumChildren();i-->0;)if(legacy.getChild(i)["id"].toString().endsWith("_high"))legacy.removeChild(i,nullptr);
    old.createNewChildElement("VTS")->addChildElement(legacy.createXml().release());
    auto migrated=Share::decode(&old,"Old");
    check(migrated.valid() && value(migrated.a,"seed_high")==0,"legacy full");
    c.restore(legacy);check(c.exactSeed()==1 && c.exactSeed(0)==99999999,"old after high");
    legacy.removeProperty("lastDrive",nullptr);
    c.loadPair(y,legacy,0,"","");check(c.otherSnapshot().getNumChildren()==53,"inactive migrated");
    Share changed;changed.name="Old pair";changed.a=c.snapshot();changed.b=c.otherSnapshot();
    check(Share::decode(changed.xml().get(),"",true).valid(),"export old inactive");
    check(!pair.add(pm,"../bad","",true) && !pair.add(pm,"good","../bad",true),"path");
    check(pm.deletePreset("Imported","")&&f.deleteFile()&&single.deleteFile()&&dir.deleteFile(),"share cleanup");
    std::cout<<"99 bank boundaries, base, Keep FX, SAT, pair, legacy, malformed files and identical stereo passed\n";
}
