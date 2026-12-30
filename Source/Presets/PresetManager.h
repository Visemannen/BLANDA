#pragma once
#include "Takes.h"
#include <charconv>
#include <map>
#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <set>
#include <juce_data_structures/juce_data_structures.h>

class PresetManager
{
    using File = juce::File;
    using String = juce::String;
    using Xml = juce::XmlElement;
    File root;
    static bool valid(const String& name)
    {
        if (name.isEmpty() || name.trim()!=name || name.endsWithChar('.') ||
            name.containsAnyOf("<>:\"/\\|?*\r\n\t")) return false;
        const auto stem=name.upToFirstOccurrenceOf(".",false,false).toUpperCase();
        if (stem=="CON" || stem=="NUL" || stem=="PRN" || stem=="AUX") return false;
        return !(stem.length()==4 && (stem.startsWith("LPT") || stem.startsWith("COM"))
                 && juce::CharacterFunctions::isDigit(stem[3]));
    }
    File folder(const String& category) const
    {
        if (category.isEmpty()) return root;
        if (!valid(category)) return {};
        auto d=root.getChildFile(category);
        return d.isSymbolicLink() ? File{} : d;
    }
    File file(const String& name,const String& cat) const
    {
        auto d=folder(cat);
        if (d==File{} || !valid(name)) return {};
        auto f=d.getChildFile(name+".xml");
        return f.isSymbolicLink() ? File{} : f;
    }
    static std::unique_ptr<Xml> parse(const File& f)
    {
        if (f==File{} || !f.existsAsFile() || f.isSymbolicLink() || f.getSize()>4194304) return {};
        // Parse bounded UTF-8 data, never a document with a base path or DTD.
        juce::FileInputStream in(f);
        if(!in.openedOk())return {};
        juce::MemoryBlock bytes;
        in.readIntoMemoryBlock(bytes,4194305);
        auto n=bytes.getSize();
        auto* raw=static_cast<const char*>(bytes.getData());
        if(!n || n>4194304 || std::memchr(raw,0,n) || !juce::CharPointer_UTF8::isValidString(raw,int(n)))return {};
        int tags=0,depth=0;
        for(size_t i=0;i+1<n;++i)
        {
            if(raw[i]=='<')
            {
                const char next=raw[i+1];
                if(next=='!' || ++tags>3200 || (next=='?' && i>3))return {};
                if(next=='/')--depth;
                else if(next!='?' && ++depth>8)return {};
            }
            if(raw[i]=='/' && raw[i+1]=='>')--depth;
            if(depth<0)return {};
        }
        auto text=juce::String::fromUTF8(raw,int(n));
        if(depth!=0 || !text.trimEnd().endsWithChar('>'))return {};
        auto x=juce::XmlDocument::parse(text);
        if (!x || !x->hasTagName("BLANDA_PRESET")) return {};
        return x;
    }
    static bool store(const File& f,Xml& xml,bool replace=true)
    {
        xml.setAttribute("revision",juce::Uuid().toString());
        if (!xml.hasAttribute("modified"))
            xml.setAttribute("modified",String(f.getLastModificationTime().toMilliseconds()));
        juce::TemporaryFile tmp(f);
        if(!xml.writeTo(tmp.getFile()))return false;
        if(f.existsAsFile() && tmp.getFile().getLastModificationTime()<=f.getLastModificationTime())
            tmp.getFile().setLastModificationTime(f.getLastModificationTime()+juce::RelativeTime::milliseconds(1));
        return replace ? tmp.overwriteTargetFileWithTemporary() : publish(tmp,f);
    }
public:
    // Publish from the same directory without a replace flag. MoveFileW
    // refuses an existing target even if a different host wins the race.
    static bool publish(juce::TemporaryFile& tmp,const File& dest)
    {
        if(dest.exists() || dest.isSymbolicLink())return false;
       #if JUCE_WINDOWS
        return ::MoveFileW(tmp.getFile().getFullPathName().toWideCharPointer(),
                           dest.getFullPathName().toWideCharPointer())!=0;
       #else
        return tmp.getFile().moveFileTo(dest);
       #endif
    }
    static bool portableName(const String& name){return valid(name)&&name.length()<=120;}
    static auto readExternal(const File& f){return parse(f);}
    auto readLibrary(const String& name,const String& cat) const{return parse(file(name,cat));}
    bool taken(const String& name,const String& cat) const {auto f=file(name,cat);return f==File{}||f.exists();}
    static File defaultLocation()
    {
        const auto documents=File::getSpecialLocation(File::userDocumentsDirectory);
        auto current=documents.getChildFile("BLANDA 2.0").getChildFile("Presets");
        auto workspace=documents.getChildFile("BLANDA 1.1").getChildFile("Presets");
        // Preserve the existing working bank without moving or copying user files.
        return !current.isDirectory() && workspace.isDirectory() ? workspace : current;
    }
    explicit PresetManager(File location = defaultLocation()) : root(location) {}
    String stamp(const String& name,const String& cat) const
    {
        auto f=file(name,cat);
        auto x=parse(f);
        return x ? revision(f,*x) : String();
    }
    static String revision(const File& f,const Xml& x)
    {
        return String(f.getLastModificationTime().toMilliseconds())+"-"+String(f.getSize())+"-"+x.getStringAttribute("revision");
    }
    bool unchanged(const String& name,const String& cat,const String& stamp) const
    {
        auto f=file(name,cat);
        return f!=File{} && f.existsAsFile() && stamp.isNotEmpty() && this->stamp(name,cat)==stamp;
    }
    static String engine(blanda::Seed seed, int j, blanda::Seed variant, blanda::LayerRoutes routes)
    {
        constexpr const char* names[]{"SUB","WT","FM","NZ","PM","AIR","BOW","GLS","PLS","REED"};
        const auto kind=routes.apply(blanda::arrangement(seed)).engine[j];
        return names[kind==blanda::Noise ? 5+int(blanda::textureStyle(blanda::layerSeedFor(seed,variant,j))) : int(kind)];
    }
    struct Record
    {
        blanda::Seed seed=-1;
        juce::ValueTree state;
        bool sync=false, fav=false;
        String options;
        float value(String id,float fallback) const
        {
            return float(state.getChildWithProperty("id",id).getProperty("value",fallback));
        }
        blanda::Seed number(String prefix,int fallback) const
        {
            const int low=int(value(prefix+"seed",float(fallback)));
            if (low<0 || int(state.getProperty("recipeVersion",11))<12) return low;
            return low+blanda::bankSize*int(value(prefix+"seed_bank",0)) +
                (int(state["recipeVersion"])>=13 ? blanda::highBank*int(value(prefix+"seed_high",0)) : 0);
        }
    };
    Record load(const String& name,const String& cat,int part=0) const
    {
        auto xml=parse(file(name,cat));
        return decode(xml.get(),part);
    }
    static Record decode(const Xml* xml,int part)
    {
        Record r;
        if (!xml) return {};
        if(xml->getChildByName("Takes"))
        {
            auto t=readSet(xml);
            if(!t.has(part))return {};
            r=record(t.items[part].state);
            r.fav=xml->getBoolAttribute("favourite");
            return r;
        }
        if(xml->hasAttribute("formatVersion")&&xml->getStringAttribute("formatVersion")!="1")return {};
        if (auto* wrap=xml->getChildByName(part?"VersionB":"VTS"))
        {
            auto* p=wrap->getFirstChildElement();
            if (!p || !p->hasTagName("Parameters")) return {};
            r.state=juce::ValueTree::fromXml(*p);
            if (!blanda::Origin::check(r.state))return {};
            if (r.state.hasProperty("layerRoutes"))
            {
                const auto text = r.state["layerRoutes"].toString();
                const blanda::LayerRoutes routes{text.getIntValue()};
                if (text != String(routes.bits) || !routes.valid()) return {};
            }
            std::set<String> seen;
            for (auto child:r.state)
            {
                auto id=child["id"].toString();
                const auto raw=child["value"].toString();
                double val=0;
                const char* first=raw.toRawUTF8();
                const char* end=first+raw.getNumBytesAsUTF8();
                auto result=std::from_chars(first,end,val);
                if (!child.hasType("PARAM") || child.getNumChildren() || !seen.insert(id).second || id.isEmpty() || result.ec!=std::errc{} || result.ptr!=end ||
                    !std::isfinite(val) || val < -1 || val>9999999) return {};
                if ((id.endsWith("seed_bank") || id.endsWith("seed_high")) && (val<0 || val>9 || std::trunc(val)!=val)) return {};
                if (id.endsWith("seed") && std::trunc(val)!=val) return {};
                if(id.endsWith("seed") && id!="seed" && !blanda::valid(r.number(id.dropLastCharacters(4),-1)) && val!=-1)return {};
            }
            r.seed=r.number("",-1);
        }
        else if(part || xml->getChildByName("VersionB"))return {};
        else r.seed=blanda::parseSeed(xml->getStringAttribute("seed"));
        if (!blanda::valid(r.seed)) return {};
        r.sync=r.value("bpm_sync",xml->getBoolAttribute("bpm_sync")?1.f:0.f)>.5f;
        r.fav=xml->getBoolAttribute("favourite");
        r.options=r.state.getProperty("ui_state",xml->getStringAttribute("ui_state")).toString();
        if (r.state.isValid()) r.state.setProperty("ui_state",r.options,nullptr);
        return r;
    }
    using Takes=blanda::Takes;
    static Record record(const juce::ValueTree& value)
    {
        Record r;r.state=value;r.options=value["ui_state"].toString();
        r.seed=r.number("",-1);r.sync=r.value("bpm_sync",0)>.5f;
        return r;
    }
    static Takes readSet(const Xml* x)
    {
        Takes t;
        if(!x)return {};
        if(const auto* list=x->getChildByName("Takes"))
        {
            if(x->getStringAttribute("formatVersion")!="2" || x->getStringAttribute("recipeVersion")!="13" ||
               x->getNumChildElements()!=1 || list->getNumChildElements()>Takes::limit ||
               x->getStringAttribute("parts")!=String(list->getNumChildElements()))return {};
            auto number=[](const Xml& e,const char* key){
                const int v=e.getIntAttribute(key,-2);
                return String(v)==e.getStringAttribute(key)?v:-2;
            };
            t.active=number(*list,"active");t.pin=number(*list,"pin");t.other=number(*list,"other");
            for(auto* take:list->getChildIterator())
            {
                const int i=number(*take,"slot");
                auto name=take->getStringAttribute("name");
                if(!take->hasTagName("Take") || !Takes::validSlot(i)||t.has(i)||
                   !Takes::validName(name)||take->getNumChildElements()!=1)return {};
                Xml wrapper("BLANDA_PRESET");
                wrapper.createNewChildElement("VTS")->addChildElement(new Xml(*take->getFirstChildElement()));
                auto r=decode(&wrapper,0);
                if(!r.state.isValid()||r.state.getNumChildren()!=53||
                   r.state.getProperty("recipeVersion").toString()!="13")return {};
                t.items[i]={r.state,name};
            }
            if(!t.valid() || blanda::parseSeed(x->getStringAttribute("seed"))!=record(t.items[t.active].state).seed)return {};
        }
        else
        {
            if(x->hasAttribute("formatVersion") && x->getStringAttribute("formatVersion")!="1")return {};
            t.items[0].state=decode(x,0).state;
            if(x->getChildByName("VersionB"))
            {
                t.items[1].state=decode(x,1).state;
                t.other=1;
            }
        }
        return t.valid()?t:Takes{};
    }
    bool saveSet(const String& name,const String& cat,bool fav,bool overwrite,const String& tags,const Takes& t)
    {
        if(!t.valid())return false;
        auto r=record(t.items[t.active].state);
        if(!blanda::valid(r.seed))return false;
        return savePreset(name,r.seed,r.sync,blanda::family(r.seed).name,"",cat,fav,r.options,{},overwrite,tags,{},&t);
    }
    std::unique_ptr<Xml> loadPresetVTS(const String& name,const String& cat)
    {
        return load(name,cat).state.createXml();
    }
    bool savePreset(const String& name,blanda::Seed seed,bool sync,const String& family,
                    const String& layers,const String& cat,bool fav,const String& ui,
                    std::unique_ptr<Xml> state={}, bool overwrite=false, String tags={},
                    std::unique_ptr<Xml> second={},const Takes* takes=nullptr)
    {
        auto f=file(name,cat);
        if (f==File{} || !blanda::valid(seed) || (overwrite ? !parse(f) : f.exists())) return false;
        if ((!cat.isEmpty() && !folder(cat).isDirectory()) || root.createDirectory().failed()) return false;
        Xml x("BLANDA_PRESET");
        x.setAttribute("name",name);
        x.setAttribute("seed",String(seed));
        x.setAttribute("bpm_sync",sync);
        x.setAttribute("archetype",family);
        x.setAttribute("layers",layers);
        x.setAttribute("category",cat);
        x.setAttribute("favourite",fav);
        x.setAttribute("ui_state",ui);
        x.setAttribute("modified",String(juce::Time::currentTimeMillis()));
        x.setAttribute("tags",tags.substring(0,512));
        if(takes){
            x.setAttribute("formatVersion","2");x.setAttribute("recipeVersion","13");
            x.setAttribute("parts",takes->size());
            takes->write(x);
            if(!readSet(&x).valid())return false;
        }
        if(second){
            if(!state)return false;
            x.createNewChildElement("VersionB")->addChildElement(second.release());
        }
        if (state) x.createNewChildElement("VTS")->addChildElement(state.release());
        return store(f,x,overwrite);
    }
    bool setPresetFavourite(const String& name,const String& cat,bool value)
    {
        auto f=file(name,cat);
        auto x=parse(f);
        if (!x) return false;
        x->setAttribute("favourite",value);
        return store(f,*x);
    }
    bool relocate(const String& name,const String& cat,const String& next,const String& dest,
                  const String* tags=nullptr)
    {
        auto from=file(name,cat), to=file(next,dest);
        auto x=parse(from);
        if (!x || to==File{} || !to.getParentDirectory().isDirectory()) return false;
        if(tags)x->setAttribute("tags",tags->substring(0,512));
        if (from==to) return name==next && cat==dest && (!tags || store(from,*x));
        if (to.exists()) return false;
        x->setAttribute("name",next);
        x->setAttribute("category",dest);
        if (!store(to,*x,false)) return false;
        if (from.deleteFile()) return true;
        to.deleteFile();
        return false;
    }
    bool deletePreset(const String& name,const String& cat)
    {
        auto f=file(name,cat);
        return parse(f) && f.deleteFile();
    }
    bool createCategory(const String& name)
    {
        auto d=folder(name);
        return valid(name) && d!=File{} && !d.exists() && d.createDirectory().wasOk();
    }
    bool renameCategory(const String& name,const String& next)
    {
        auto d=folder(name), to=folder(next);
        return valid(name) && valid(next) && d!=File{} && to!=File{} &&
               d.isDirectory() && !to.exists() && d.moveFileTo(to);
    }
    bool deleteCategory(const String& name)
    {
        auto d=folder(name);
        if (!valid(name) || d==File{} || !d.isDirectory()) return false;
        auto items=d.findChildFiles(File::findFilesAndDirectories,false,"*");
        for (auto& f:items)
            if (!f.hasFileExtension("xml") || !parse(f) || root.getChildFile(f.getFileName()).exists())
                return false;
        int moved=0;
        for (auto& f:items)
        {
            if (!f.moveFileTo(root.getChildFile(f.getFileName()))) break;
            ++moved;
        }
        if (moved==items.size() && d.deleteFile()) return true;
        while (moved>0)
        {
            auto f=items[--moved];
            if (!f.exists()) root.getChildFile(f.getFileName()).moveFileTo(f);
        }
        return false;
    }
    static void describe(juce::DynamicObject& p,const Record& r)
    {
        p.setProperty("seed",String(r.seed));
        p.setProperty("sync",r.sync);
        p.setProperty("family",blanda::family(r.seed).name);
        juce::Array<juce::var> eng,on,vol;
        for(int j=0;j<3;++j){
            auto prefix="layer"+String(j+1)+"_";
            const auto o=blanda::Origin::read(r.state,j);
            eng.add(engine(o.seed>=0?o.seed:r.seed,j,r.number(prefix,-1),
                           o.seed>=0?o.routes:blanda::LayerRoutes{int(r.state.getProperty("layerRoutes",0))}));
            on.add(r.value(prefix+"enabled",j==2?0.f:1.f)>.5f);
            vol.add(r.value(prefix+"vol",-1.f));
        }
        p.setProperty("eng",eng);p.setProperty("on",on);p.setProperty("vol",vol);
        p.setProperty("legacy",int(r.state.getProperty("fxModel",0))==0);
        // Missing historical values are unknown, not zero or inferred loudness.
        for(auto pair: {std::pair{"drive","drive_amount"},{"rev","reverb_mix"},{"delay","delay_mix"},
                        {"chorus","chorus_mix"},{"phaser","phaser_mix"},{"chaos","chaos"},{"width","master_width"}})
            p.setProperty(pair.first,r.value(pair.second,-1.f));
    }
    struct Entry { juce::int64 time=0,size=0;juce::var data; };
    using Index=std::map<String,Entry>;
    juce::var getPresetsAndCategories(Index* index=nullptr,const std::atomic<bool>* alive=nullptr) const
    {
        juce::Array<juce::var> presets,cats;
        int skipped=0;
        Index next;
        auto scan=[&](File d,String cat){
            for(auto& f:d.findChildFiles(File::findFiles,false,"*.xml")){
                if(alive&&!alive->load())return;
                const auto name=f.getFileNameWithoutExtension(),key=f.getFullPathName();
                if(file(name,cat)!=f){++skipped;continue;}
                const auto time=f.getLastModificationTime().toMilliseconds(),size=f.getSize();
                if(index){
                    auto it=index->find(key);
                    if(it!=index->end()&&it->second.time==time&&it->second.size==size){
                        presets.add(it->second.data);next.emplace(key,it->second);continue;
                    }
                }
                auto xml=parse(f);
                if(!xml){++skipped;continue;}
                const bool modern=xml->getChildByName("Takes")!=nullptr;
                auto t=readSet(xml.get());
                if((modern||xml->getChildByName("VersionB"))&&!t.valid()){++skipped;continue;}
                auto r=modern?record(t.items[t.active].state):decode(xml.get(),0);
                r.fav=xml->getBoolAttribute("favourite");
                if(r.seed<0){++skipped;continue;}
                juce::DynamicObject::Ptr p=new juce::DynamicObject();
                describe(*p,r);
                juce::Array<juce::var> versions;
                for(int i=0;i<Takes::limit;i++)if(t.has(i))
                {
                    juce::DynamicObject::Ptr item=new juce::DynamicObject();
                    describe(*item,record(t.items[i].state));
                    item->setProperty("slot",i);item->setProperty("takeName",t.items[i].name);
                    versions.add(juce::var(item.get()));
                    if(i==1)p->setProperty("second",juce::var(item.get()));
                }
                p->setProperty("modern",modern);p->setProperty("takes",versions);p->setProperty("start",t.active);
                p->setProperty("name",name);p->setProperty("cat",cat);
                p->setProperty("time",xml->getStringAttribute("modified",String(time)).getLargeIntValue());
                p->setProperty("stamp",revision(f,*xml));p->setProperty("fav",r.fav);
                p->setProperty("tags",xml->getStringAttribute("tags").substring(0,512));
                juce::var data(p.get());
                presets.add(data);
                if(index)next.emplace(key,Entry{time,size,data});
            }
        };
        scan(root,"");
        for (auto& d:root.findChildFiles(File::findDirectories,false,"*"))
            if (!d.isSymbolicLink() && valid(d.getFileName()))
            {
                cats.add(d.getFileName());
                scan(d,d.getFileName());
            }
        if(index)index->swap(next);
        auto* result=new juce::DynamicObject();
        result->setProperty("presets",presets);
        result->setProperty("categories",cats);
        result->setProperty("skipped",skipped);
        return juce::var(result);
    }
};
