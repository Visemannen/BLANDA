// Measure candidate features and evaluate them with a separate MIDI probe.
#include "PluginProcessor.h"
#include <iostream>
#include <fstream>
#include <thread>
#include <random>
#include <map>
#include <vector>
using namespace blanda;
using Synth = BlandaAudioProcessor;
constexpr int count = 80, families = 11;
int seeds[families][count]{};
#include "DSP/Selector.h"
#include <numeric>
void stats()
{
    std::ofstream out("distribution.csv");
    int n[11][6]{}, first[11][6]{}, same = 0, last = -1;
    for (Seed id = bankSize; id <= lastSeed; ++id)
    {
        int f = familyIndex(id), style = juce::Random(stream(id, 6)).nextInt(6);
        ++n[f][style];
        first[f][style] += juce::Random(stream(id, 1)).nextFloat() < .65f;
        same += (last == f);
        last = f;
    }
    out << "family,fx,total,firstDrawBelow65pct\n";
    for (int f = 0; f < 11; ++f)
        for (int i = 0; i < 6; ++i)
            out << bank[f].name << "," << i << "," << n[f][i] << "," << 100. * first[f][i] / n[f][i] << "\n";
    std::cout << "Adjacent in same family " << same << " / 989999999\n";
}
constexpr int N = 2048;
void render(Synth &synth, int f, int seed, int pass, juce::dsp::FFT &fft, std::ostream &out)
{
    synth.newSound(seed);
    juce::MidiBuffer m;
    juce::AudioBuffer<float> b(2, 256);
    int note = (f == 0 ? 40 : 60) + pass * 7, velocity = pass ? 83 : 107;
    int gate = (f == 6 || f == 8 || f == 9) ? 320 : (f == 4 || f == 5) ? 64 : 160;
    const int blocks = gate + 96;
    double energy = 0, side = 0, peak = 0, band[10]{}, window[6]{};
    float spec[N * 2]{};
    for (int i = -16; i < blocks; i++)
    {
        b.clear();
        m.clear();
        if (i == 0)
            m.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8)velocity), 0);
        if (i == gate)
            m.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        synth.processBlock(b, m);
        if (i < 0)
            continue;
        int w = i < gate ? std::min(3, i * 4 / gate) : 4 + (i - gate) / 48;
        for (int j = 0; j < 256; j++)
        {
            float l = b.getSample(0, j), r = b.getSample(1, j);
            if (!std::isfinite(l + r))
                std::abort();
            double e = (l * l + r * r) * .5;
            peak = std::max(peak, double(std::max(std::abs(l), std::abs(r))));
            window[w] += e;
            if (i < gate)
            {
                energy += e;
                side += (l - r) * (l - r) * .25;
            }
        }
        if (i < gate)
            for (int c : {0, 1})
            {
                static thread_local float frame[2][N]{};
                std::copy_n(b.getReadPointer(c), 256, frame[c] + (i % 8) * 256);
                if (i % 8 == 7)
                {
                    std::copy_n(frame[c], N, spec);
                    static thread_local juce::dsp::WindowingFunction<float> windowFn(
                        N, juce::dsp::WindowingFunction<float>::hann);
                    windowFn.multiplyWithWindowingTable(spec, N);
                    fft.performFrequencyOnlyForwardTransform(spec, true);
                    for (int k = 1; k < N / 2; k++)
                    {
                        int bin = std::clamp(int(std::floor(std::log2(k * 48000. / N / 55))) + 1, 0, 9);
                        band[bin] += spec[k] * spec[k];
                    }
                }
            }
    }
    out << f << "," << seed << "," << pass << "," << 10 * std::log10(energy / (gate * 256) + 1e-14) << ","
        << peak << "," << std::sqrt(side / (energy + 1e-14));
    double sum = 0;
    for (auto v : band)
        sum += v;
    for (auto v : band)
        out << "," << std::sqrt(v / (sum + 1e-14));
    for (int i = 0; i < 6; i++)
        out << "," << std::sqrt(window[i] / (i < 4 ? gate / 4 : 48) * gate / (energy + 1e-14));
    out << "\n";
}
void worker(int index)
{
    juce::ScopedNoDenormals no;
    Synth s;
    s.prepareToPlay(48000, 256);
    juce::dsp::FFT fft(11);
    Audition ear;
    for (int f = index; f < families; f += 4)
    {
        std::ofstream o("features" + std::to_string(f) + ".csv");
        Request req = request({}, f);
        std::array<Candidate, count> pool{};
        int ok = 0;
        std::ofstream log("accepted" + std::to_string(f) + ".csv");
        for (int i = 0; i < count; ++i)
        {
            auto &x = pool[i];
            x.id = seeds[f][i];
            ear.measure(x, req);
            ok += x.usable;
            log << x.id << "," << x.usable << "\n";
            render(s, f, int(x.id), 1, fft, o);
        }
        for (auto &profile : strikePool(f))
            render(s, f, int(profile.id), 1, fft, o);
        int verified = 0;
        for (auto id : spare[f])
        {
            Candidate fallback{id};
            ear.measure(fallback,req);
            verified += fallback.usable;
            render(s, f, int(id), 1, fft, o);
        }
        render(s, f, int(reserves[f]), 1, fft, o);
        Candidate reserve{reserves[f]};
        ear.measure(reserve, req);
        std::ofstream trials("trials" + std::to_string(f) + ".csv");
        std::mt19937 order(553 + f);
        juce::Random fastRng(7397 + f);
        std::array<int, count> indices;
        std::iota(indices.begin(), indices.end(), 0);
        for (int k = 0; k < 1000; ++k)
        {
            std::shuffle(indices.begin(), indices.end(), order);
            Selection live, cold;
            for (int j = 0; j < 12; j += 4)
            {
                Group group{}, fast{};
                for (int l = 0; l < 4; ++l)
                {
                    group[l] = pool[indices[j + l]];
                    fast[l].id = group[l].id;
                }
                const auto randomId = fast[0].id;
                screenCold(fast, fastRng, req);
                int pos = 12 + j;
                refill(group, [&]() { return pool[indices[pos++]]; });
                trials << randomId << "," << live.choose(group, req) << "," << cold.choose(fast, req)
                       << "\n";
            }
        }
        std::cout << bank[f].name << " accepted " << ok << " reserve " << reserve.usable << " spares " << verified << std::endl;
    }
}
void demos()
{
    std::ifstream in("demos.txt");
    int f, mode, seed;
    Synth s;
    s.prepareToPlay(48000, 256);
    while (in >> f >> mode)
    {
        for (int take = 0; take < 3; ++take)
        {
            if (!(in >> seed))
                std::abort();
            s.newSound(seed);
            juce::MidiBuffer m;
            juce::AudioBuffer<float> b(2, 256);
            int note = f == 0 ? 47 : 67;
            int gate = (f == 6 || f == 9) ? 320 : 160;
            std::ofstream out(std::to_string(seed) + ".raw", std::ios::binary);
            for (int i = -16; i < gate + 165; ++i)
            {
                b.clear();
                m.clear();
                if (i == 0)
                    m.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8)83), 0);
                if (i == gate)
                    m.addEvent(juce::MidiMessage::noteOff(1, note), 0);
                s.processBlock(b, m);
                if (i >= 0)
                {
                    float lr[512];
                    for (int j = 0; j < 256; j++)
                        for (int c : {0, 1})
                            lr[2 * j + c] = b.getSample(c, j);
                    out.write((char *)lr, sizeof(lr));
                }
            }
        }
    }
}
int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && std::string(argv[1]) == "demos")
    {
        demos();
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "profiles")
    {
        Audition ear;
        std::ofstream out("StrikeProfiles.inc");
        out << "// Generated by SelectionSurvey profiles. 10 bands, 4 contour bins and stereo.\n";
        for (int f=0;f<11;++f)
            for (auto &profile : strikePool(f))
            {
                const auto id = profile.id;
                Candidate x{id};
                ear.measure(x, request({}, f));
                if (!x.usable) return 1;
                out << "    {" << id << ", {";
                for (auto v : x.band) out << juce::roundToInt(v * 255) << ", ";
                for (auto v : x.contour) out << juce::roundToInt(v * 127) << ", ";
                out << juce::roundToInt(x.stereo * 255) << "}},\n";
            }
        return out ? 0 : 1;
    }
    bool holdout = argc > 1 && std::string(argv[1]) == "holdout";
    bool fresh = argc > 1 && std::string(argv[1]) == "fresh";
    bool independent = argc>1 && std::string(argv[1]).starts_with("mix");
    if (!holdout && !fresh && !independent) stats();
    if (argc > 1 && !holdout && !fresh && !independent)
        return 0;
    std::mt19937 rng(independent ? std::atoi(argv[1]+3) : fresh ? 279613 : holdout ? 279612 : 279611);
    int used[families]{}, n = 0;
    while (n < families * count)
    {
        int seed = (independent && rng()%100 < (argc>2 ? std::atoi(argv[2]) : 60))
                 ? std::uniform_int_distribution<int>(100000000,999999999)(rng)
                 : std::uniform_int_distribution<int>(10000000, 99999999)(rng);
        int f = int(&family(seed) - bank);
        if (used[f] < count && std::find(seeds[f], seeds[f] + used[f], seed) == seeds[f] + used[f])
        {
            seeds[f][used[f]++] = seed;
            n++;
        }
    }
    std::thread a(worker, 1), b(worker, 2), c(worker, 3);
    worker(0);
    a.join();
    b.join();
    c.join();
    return 0;
}
