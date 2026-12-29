#pragma once
#include "DSP/DisplayFeed.h"
#include <juce_dsp/juce_dsp.h>

namespace blanda
{
// Runs only on the editor timer. Packed stereo FFT preserves anti-phase content.
// Wire format: mode, focus, note flags, four sample peaks, four RMS values,
// then 112 log-frequency bins for the focused channel (all four in Layers).
class Landscape
{
    static constexpr int bins = 112, N = 2048;
    using Complex = juce::dsp::Complex<float>;
    juce::dsp::FFT fft{11};
    std::array<Complex,N> input{}, output{};
    std::array<float,N> window{};
    std::array<DisplayFeed::Frame,N> history{};
    std::array<float,bins+1> edges{};
    float rate = 0;
    int position = 0, quiet = 0;
    static uint8_t level(float x)
    {
        if (!(x > .00017782794f)) return 0;
        return uint8_t(juce::jlimit(0,255,juce::roundToInt(255.f + 68.f * std::log10(x))));
    }
    void spectrum(uint8_t *dest, int j)
    {
        for (int i=0; i<N; ++i)
        {
            auto p = history[(position+i)&(N-1)].channel[j];
            input[i] = {p.l * window[i], p.r * window[i]};
        }
        fft.perform(input.data(),output.data(),false);
        auto magnitude = [&](int k){
            return std::sqrt(.5f*(std::norm(output[k])+std::norm(output[(N-k)&(N-1)])));
        };
        for (int i=0; i<bins; ++i)
        {
            float a = edges[i], b = edges[i+1], v = 0;
            if (b-a < 1)
            {
                const float freq = (a+b)*.5f;
                const int k = int(freq);
                v = juce::jmap(freq-k,magnitude(k),magnitude(k+1));
            }
            else
                for (int k=int(std::ceil(a)); k<=int(b); ++k) v=std::max(v,magnitude(k));
            dest[i]=level(v);
        }
    }
public:
    bool enabled=false;
    int mode=0, focus=0;
    Landscape()
    {
        for(int i=0;i<N;++i)
            window[i]=float(2.0/N*(1-std::cos(juce::MathConstants<double>::twoPi*i/N)));
    }
    void reset()
    {
        position=quiet=0;
        history.fill({});
    }
    juce::String next(DisplayFeed &feed)
    {
        const auto sr=feed.sampleRate.load(std::memory_order_relaxed);
        if (rate!=sr)
        {
            rate=sr;
            reset();
            for(int i=0;i<=bins;++i)
                edges[i]=std::min(N*.5f,38.f*std::pow(16000.f/38.f,float(i)/bins)*N/rate);
        }
        float peak[4]{}, sum[4]{};
        const int count=feed.consume([&](DisplayFeed::Writer data,int n){
            for(int i=0;i<n;++i)
            {
                const auto &frame=data[i];
                history[position]=frame;
                position=(position+1)&(N-1);
                for (int j=0;j<4;++j)
                {
                    const auto p=frame.channel[j];
                    peak[j]=std::max(peak[j],std::max(std::abs(p.l),std::abs(p.r)));
                    sum[j]+=p.l*p.l+p.r*p.r;
                }
            }
        });
        uint8_t packet[11+4*bins]{uint8_t(mode),uint8_t(focus),uint8_t(feed.events())};
        bool sound=false;
        for(int j=0;j<4;++j)
        {
            packet[3+j]=level(peak[j]);
            packet[7+j]=level(std::sqrt(sum[j]/(2*std::max(1,count))));
            sound|=packet[3+j]>0;
        }
        if (!sound && !packet[2])
        {
            if(quiet>=2) return {};
            if(!quiet) history.fill({});
            ++quiet;
        }
        else quiet=0;
        int length=11;
        for(int j=0;j<4;++j)
            if(mode==1 || (mode==0 && focus==j))
            {
                if(packet[3+j]) spectrum(packet+length,j);
                length+=bins;
            }
        return juce::Base64::toBase64(packet,length);
    }
};
}
