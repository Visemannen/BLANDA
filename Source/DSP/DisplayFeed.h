#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>

namespace blanda
{
// One producer (processBlock), one consumer (editor timer). Storage belongs
// to the processor even while the GUI closes. Never stall audio for a frame.
class DisplayFeed
{
public:
    struct Pair { float l, r; };
    struct Frame { Pair channel[4]; };
    struct Writer
    {
        Frame *frames = nullptr;
        int offset = 0;
        Frame &operator[](int i) const { return frames[(i + offset) & (capacity - 1)]; }
    };
    std::atomic<float> sampleRate{48000};
    void setActive(bool on) { active.store(on, std::memory_order_relaxed); }
    Writer begin(int n)
    {
        if (!active.load(std::memory_order_relaxed) || n <= 0 || n > fifo.getFreeSpace()) return {};
        int start, first, next, second;
        fifo.prepareToWrite(n, start, first, next, second);
        return {storage.get(), start};
    }
    void publish(Writer writer, const juce::AudioBuffer<float>& audio, float trim, unsigned events)
    {
        if (!writer.frames) return;
        const int n = audio.getNumSamples();
        auto *l = audio.getReadPointer(0);
        auto *r = audio.getReadPointer(audio.getNumChannels() > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i)
        {
            auto &frame = writer[i];
            frame.channel[0] = {l[i], r[i]};
            // Put pre-FX layers on the master trim scale for comparison.
            for (int j = 1; j <= 3; ++j)
            {
                frame.channel[j].l *= trim;
                frame.channel[j].r *= trim;
            }
        }
        if (events) markers.fetch_or(events, std::memory_order_relaxed);
        fifo.finishedWrite(n);
    }
    template<typename Read>
    int consume(Read read)
    {
        int start, first, next, second;
        fifo.prepareToRead(capacity, start, first, next, second);
        const int count = first + second;
        if (count)
        {
            read(Writer{storage.get(), start}, count);
            fifo.finishedRead(count);
        }
        return count;
    }
    unsigned events() { return markers.exchange(0, std::memory_order_relaxed); }
    void discard()
    {
        consume([](Writer, int){});
        events();
    }
private:
    static constexpr int capacity = 32768;
    juce::AbstractFifo fifo{capacity};
    std::unique_ptr<Frame[]> storage{std::make_unique<Frame[]>(capacity)};
    std::atomic<bool> active{false};
    std::atomic<unsigned> markers{0};
};
}
