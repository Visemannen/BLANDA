#pragma once
#include "../DSP/Recipe.h"
#include <juce_data_structures/juce_data_structures.h>

namespace blanda
{
// Slots keep their letters across deletion, export, and host recall.
struct Takes
{
    static constexpr int limit = 26;
    static bool validSlot(int i) { return juce::isPositiveAndBelow(i, limit); }
    static juce::String letter(int i) { return juce::String::charToString(juce::juce_wchar('A'+i)); }
    struct Item { juce::ValueTree state; juce::String name; };
    std::array<Item,limit> items;
    int active=0, pin=0, other=-1;
    bool has(int i) const { return validSlot(i) && items[i].state.hasType("Parameters"); }
    int size() const
    {
        int n=0;
        for (auto& t:items) n+=t.state.isValid();
        return n;
    }
    int first(int except=-1) const
    {
        for(int i=0;i<limit;++i) if(i!=except && has(i))return i;
        return -1;
    }
    bool valid() const
    {
        if(!has(active)||!has(pin)|| (active!=pin && active!=other))return false;
        return size()==1 ? other==-1 : other!=pin && has(other);
    }
    static bool validName(const juce::String& name)
    {
        return name.length()<=40 && !name.containsAnyOf("\r\n\t");
    }
    void write(juce::XmlElement& parent) const
    {
        auto* list=parent.createNewChildElement("Takes");
        list->setAttribute("active",active);
        list->setAttribute("pin",pin);
        list->setAttribute("other",other);
        for(int i=0;i<limit;++i) if(has(i))
        {
            auto* t=list->createNewChildElement("Take");
            t->setAttribute("slot",i);
            t->setAttribute("name",items[i].name);
            t->addChildElement(items[i].state.createXml().release());
        }
    }
};

// A borrowed layer retains its original base recipe and local engine route.
// A new build flattens these fields, never nests another preset or bank.
struct Origin
{
    int seed=-1;
    LayerRoutes routes{};
    static juce::String key(int i) { return "origin"+juce::String(i); }
    static Origin read(const juce::ValueTree& s,int i)
    {
        const auto id=key(i);
        return {int(s.getProperty(id,-1)),{int(s.getProperty(id+"Routes",0))}};
    }
    static bool check(const juce::ValueTree& s)
    {
        for(int i=0;i<4;i++)
        {
            const auto id=key(i);
            const auto o=read(s,i);
            if(s.hasProperty(id) && parseSeed(s[id].toString())!=o.seed)return false;
            if(s.hasProperty(id) && !blanda::valid(o.seed))return false;
            if(s.hasProperty(id+"Routes") && (!s.hasProperty(id) || i==3 ||
               !o.routes.valid() || s[id+"Routes"].toString()!=juce::String(o.routes.bits)))return false;
        }
        return true;
    }
    void write(juce::ValueTree& s,int i) const
    {
        const auto id=key(i);
        s.removeProperty(id,nullptr);
        s.removeProperty(id+"Routes",nullptr);
        if(seed<0)return;
        s.setProperty(id,seed,nullptr);
        if(i<3 && routes.bits)s.setProperty(id+"Routes",routes.bits,nullptr);
    }
};
}
