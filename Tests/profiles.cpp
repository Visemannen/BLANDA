// Offline reserve builder. Run in an empty scratch directory.
#define main survey_main
#include "selection.cpp"
#undef main
#include <sstream>
void generate(int offset)
{
    juce::ScopedNoDenormals no;
    Synth s;
    s.prepareToPlay(48000,256);
    juce::dsp::FFT fft(11);
    Audition ear;
    for(int f=offset; f<11; f+=4)
    {
        juce::Random rng(3428019+f);
        std::ofstream out("profiles"+std::to_string(f)+".inc");
        std::ofstream levels("levels"+std::to_string(f)+".csv");
        int n=0;
        constexpr float db[]{-22,-23,-23,-25,-27,-27,-24,-26,-25,-25,-24};
        for(int i=0;i<1400 && n<144;i++)
        {
            Candidate x{draw(rng,f)[0].id};
            ear.measure(x,request({},f));
            if(!x.usable)continue;
            std::ostringstream o;
            render(s,f,int(x.id),1,fft,o);
            auto text=o.str();
            std::replace(text.begin(),text.end(),',',' ');
            std::istringstream reader(text);
            double familyNo,id,pass,level,peak,side;
            reader>>familyNo>>id>>pass>>level>>peak>>side;
            if(!reader || std::abs(db[f]-level)>3.45 || peak>.72 || side>.73)continue;
            levels<<o.str();
            out<<"    {"<<x.id<<", {";
            for(auto v:x.band)out<<juce::roundToInt(v*255)<<", ";
            for(auto v:x.contour)out<<juce::roundToInt(v*127)<<", ";
            out<<juce::roundToInt(x.stereo*255)<<"}},\n";
            n++;
        }
        std::cout<<bank[f].name<<" "<<n<<std::endl;
    }
}
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::thread a(generate,1),b(generate,2),c(generate,3);
    generate(0); a.join(); b.join(); c.join();
}
