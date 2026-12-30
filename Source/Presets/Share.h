#pragma once
#include "PresetManager.h"
#include "../PluginProcessor.h"

// Plain versioned XML. Rebuild the document from a whitelist on both
// boundaries. No project references or paths are accepted as destinations.
namespace blanda
{
struct Share
{
    using String=juce::String;
    using Xml=juce::XmlElement;
    using Tree=juce::ValueTree;
    String name,tags,note,error;
    Tree a,b;
    Takes takes;
    bool valid() const { return error.isEmpty() && a.isValid(); }
    static bool number(const String& text,double& v)
    {
        auto first=text.toRawUTF8(),end=first+text.getNumBytesAsUTF8();
        auto r=std::from_chars(first,end,v);
        return r.ec==std::errc{} && r.ptr==end && std::isfinite(v);
    }
    static bool options(String& text,bool strict)
    {
        if(text.isEmpty())return true;
        if(text.length()>2048 || text.contains("[" ) || text.lastIndexOfChar('{')!=0)return false;
        auto settings=juce::JSON::parse(text);
        if(!settings.isObject())return false;
        juce::DynamicObject::Ptr clean=new juce::DynamicObject();
        for(auto& item:settings.getDynamicObject()->getProperties())
        {
            auto key=item.name.toString();
            if(key=="family")
            {
                auto fam=item.value.toString();
                if(fam!="All" && fam!="All Types" && std::none_of(std::begin(bank),std::end(bank),
                    [&](auto& f){return fam==f.name;}))return false;
            }
            else if (key=="dialLocks")
            {
                if (!item.value.isInt() || (int(item.value) & ~extraDialLocks)) return false;
            }
            else if(key=="macroLink" || key=="fxLink" || key=="wobbleLock" || key=="chaosLock"
                    || key=="widthLock" || key=="l2Lock" || key=="l3Lock"
                    || key=="holdL1" || key=="holdL2" || key=="holdL3")
            {
                if(!item.value.isBool())return false;
            }
            else { if(strict)return false; continue; }
            clean->setProperty(item.name,item.value);
        }
        if(!strict)text=juce::JSON::toString(juce::var(clean.get()),true);
        return true;
    }
    static Tree checked(PresetManager::Record r,BlandaAudioProcessor& defaults,bool strict)
    {
        if(!blanda::valid(r.seed))return {};
        auto state=r.state;
        if(strict && !state.isValid())return {};
        auto version=state.getProperty("recipeVersion",11).toString();
        if(version!="11" && version!="12" && version!="13")return {};
        if(strict && version!="13")return {};
        defaults.loadSeedOnly(r.seed,r.sync);
        auto base=defaults.snapshot();
        if (version=="13" && state.hasProperty("layerRoutes"))
        {
            const LayerRoutes routes{int(state["layerRoutes"])};
            if (!routes.valid()) return {};
            if (routes.bits) base.setProperty("layerRoutes",routes.bits,nullptr);
        }
        if(!Origin::check(state))return {};
        for(int i=0;i<4;i++)Origin::read(state,i).write(base,i);
        if(!options(r.options,strict))return {};
        base.setProperty("ui_state",r.options,nullptr);
        for(auto key:{"fxModel","chaosModel","driveHold","lastDrive"})
        {
            if(strict && !state.hasProperty(key))return {};
            double v=0;
            if(!number(state.getProperty(key,0).toString(),v) || v<0 || v>1 ||
               (String(key)!="lastDrive" && v!=0 && v!=1))return {};
            base.setProperty(key,String(key)=="lastDrive"?juce::var(float(v)):juce::var(int(v)),nullptr);
        }
        if(strict && (!state.hasProperty("ui_state") || state.getNumChildren()!=base.getNumChildren()))return {};
        for(auto child:state)
        {
            const auto id=child["id"].toString();
            auto* p=defaults.getVTS().getParameter(id);
            if(!p || child.getNumProperties()!=2)return {};
            double v=0;
            if(!number(child["value"].toString(),v))return {};
            auto range=p->getNormalisableRange();
            if(v<range.start || v>range.end || ((range.interval>=1 || id.endsWith("seed")) && std::trunc(v)!=v))return {};
            if((version!="13" && id.endsWith("seed_high")) || (version=="11" && id.endsWith("seed_bank")))continue;
            base.getChildWithProperty("id",id).setProperty("value",float(v),nullptr);
        }
        return base;
    }
    static Share decode(const Xml* x, String fallback,bool requireFormat=false)
    {
        Share s;
        s.error="Invalid or incomplete preset. No copy was made.";
        if(!x || !x->hasTagName("BLANDA_PRESET"))return s;
        bool strict=x->hasAttribute("formatVersion");
        if(requireFormat && !strict)return s;
        if(x->getStringAttribute("formatVersion")=="2")
        {
            s.name=x->getStringAttribute("name");s.tags=x->getStringAttribute("tags");
            auto t=PresetManager::readSet(x);
            if(!t.valid() || !PresetManager::portableName(s.name)||s.tags.length()>512)return s;
            auto defaults=std::make_unique<BlandaAudioProcessor>();
            for(auto& item:t.items)if(item.state.isValid())
            {
                item.state=checked(PresetManager::record(item.state),*defaults,true);
                if(!item.state.isValid())return s;
            }
            s.takes=t;s.a=t.items[t.active].state;
            s.note="Format 2 · "+String(t.size())+" take(s)";s.error.clear();
            return s;
        }
        bool pair=x->getChildByName("VersionB")!=nullptr;
        if(strict && (x->getStringAttribute("formatVersion")!="1" ||
           x->getStringAttribute("recipeVersion")!="13"))
        { s.error="Unsupported preset version. Check for a BLANDA update.";return s; }
        if(strict && (x->getStringAttribute("parts")!=(pair?"2":"1") ||
           !x->hasAttribute("name") || !x->hasAttribute("seed")))return s;
        if(!strict && (x->hasAttribute("parts") || x->hasAttribute("recipeVersion")))return s;
        auto* wrapper=x->getChildByName("VTS");
        if(x->getNumChildElements()!=int(wrapper!=nullptr)+int(pair) || (pair&&!wrapper))return s;
        for(auto tag:{"VTS","VersionB"})
            if(auto* w=x->getChildByName(tag))
                if(w->getNumChildElements()!=1)return s;
        s.name=x->getStringAttribute("name",fallback);
        s.tags=x->getStringAttribute("tags");
        if(!PresetManager::portableName(s.name) || s.tags.length()>512)return s;
        auto defaults=std::make_unique<BlandaAudioProcessor>();
        auto first=PresetManager::decode(x,0);
        if(strict && first.seed!=parseSeed(x->getStringAttribute("seed")))return s;
        s.a=checked(first,*defaults,strict);
        if(pair)s.b=checked(PresetManager::decode(x,1),*defaults,strict);
        if(!s.a.isValid() || (pair&&!s.b.isValid()))return s;
        s.note=strict?"Format 1 · Recipe 13":wrapper?"Legacy XML · Tone may change":"Seed only · Edits unavailable";
        s.error.clear();
        return s;
    }
    std::unique_ptr<Xml> xml() const
    {
        auto x=std::make_unique<Xml>("BLANDA_PRESET");
        x->setAttribute("formatVersion","1");x->setAttribute("recipeVersion","13");
        x->setAttribute("build","2.0");x->setAttribute("parts",b.isValid()?2:1);
        x->setAttribute("name",name);x->setAttribute("tags",tags);
        PresetManager::Record r;r.state=a;
        x->setAttribute("seed",String(r.number("",-1)));
        if(takes.valid()){
            x->setAttribute("formatVersion","2");x->setAttribute("parts",takes.size());
            takes.write(*x);return x;
        }
        x->createNewChildElement("VTS")->addChildElement(a.createXml().release());
        if(b.isValid())x->createNewChildElement("VersionB")->addChildElement(b.createXml().release());
        return x;
    }
    bool write(const juce::File& dest) const
    {
        if(!valid() || !dest.hasFileExtension("blanda") || dest.exists() || dest.isSymbolicLink())return false;
        auto clean=decode(xml().get(),{},true);
        if(!clean.valid())return false;
        juce::TemporaryFile tmp(dest);
        return clean.xml()->writeTo(tmp.getFile()) && PresetManager::publish(tmp,dest);
    }
    bool add(PresetManager& pm,const String& target,const String& folder,bool fav) const
    {
        if(!valid() || !PresetManager::portableName(target))return false;
        PresetManager::Record r;r.state=a;
        auto id=r.number("",-1);
        if(takes.valid())return pm.saveSet(target,folder,fav,false,tags,takes);
        return pm.savePreset(target,id,r.value("bpm_sync",0)>.5f,family(id).name,"",folder,fav,
            a["ui_state"].toString(),a.createXml(),false,tags,b.isValid()?b.createXml():nullptr);
    }
};
}
