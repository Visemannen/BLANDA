#pragma once
#include "Patch.h"
#include "StrikePool.h"
#include <deque>

namespace blanda
{
// A request contains only controls retained by the locks. Neither the value
// nor lock of CHAOS participates in sampling, comparisons or cache keys.
struct Request
{
    Context ctx;
    int family = -1;
    bool operator==(const Request &) const = default;
};
inline Request request(Context ctx, int type)
{
    ctx.colour.chaos = .38f;
    ctx.options.chaos = true;
    if (ctx.options.macros)
    {
        if (!ctx.held(1)) ctx.colour.bright = 0;
        if (!ctx.held(2)) ctx.colour.texture = 0;
        if (!ctx.held(4)) ctx.colour.unison = 0;
        if (ctx.options.wobble)
            ctx.colour.move = 0;
    }
    if (ctx.fxLink)
    {
        Effects retained{};
        ctx.retainEffects(retained);
        ctx.fx = retained;
        if (ctx.options.width)
            ctx.width = 1;
    }
    return {ctx, type};
}
struct Candidate
{
    Seed id = -1;
    float band[10]{}, contour[4]{}, stereo = 0;
    bool measured = false, usable = true;
};
using Group = std::array<Candidate, 4>;
#include "Fallbacks.inc"
inline Group draw(juce::Random &rng, int type)
{
    Group g{};
    for (auto &x : g)
    {
        for (int i = 0; i < 512; ++i)
        {
            x.id = rng.nextInt(100)<60 ? highBank+rng.nextInt(900'000'000)
                                        : bankSize+rng.nextInt(90'000'000);
            if (type < 0)
                type = familyIndex(x.id); // Keep the All Types prior.
            if (familyIndex(x.id) == type)
                break;
            x.id = reserves[type];
        }
    }
    return g;
}

// Private, prepared synth for the worker. Audition at a fixed reference
// gain and tempo. Estimate the master gain before dynamics, not output LUFS.
class Audition
{
    static constexpr int N = 1024, sr = 32000;
    Director synth;
    juce::AudioBuffer<float> buffer{2, 64};
    juce::dsp::FFT fft{10};
    juce::dsp::WindowingFunction<float> window{N, juce::dsp::WindowingFunction<float>::hann};
    unsigned serial = 0;

    // Same note with a soft and a firm strike. The two endpoints are
    // judged separately so their difference is never a compression target.
    float strike(Director::Controls c, float width, int f, int velocity)
    {
        c.generation = ++serial;
        synth.update(c);
        synth.isolateAudition();
        synth.noteOn(67, float(velocity));
        const int length = (f==4 || f==5 ? 12 : f==6 || f==8 || f==9 ? 48 : 24)*N;
        double energy = 0;
        for (int i = 0; i < length; i += 64)
        {
            synth.render(buffer, 0, 64);
            for (int k = 0; k < 64; ++k)
            {
                const float l = buffer.getSample(0,k), r = buffer.getSample(1,k);
                const float mid = (l + r) * .1235f, side = (l - r) * width * .1235f;
                energy += mid * mid + side * side;
            }
        }
        synth.noteOff(-1, true);
        return float(10 * std::log10(energy / length + 1.e-14));
    }

  public:
    Audition() { synth.prepare(sr, 64); }
    void measure(Candidate &x, const Request &req)
    {
        auto patch = patchFor(x.id, req.ctx);
        auto &c = patch.ctl;
        c.colour.chaos = .38f;
        if (!req.ctx.options.second)
            c.layers[1].vol = 0;
        if (!req.ctx.options.third)
            c.layers[2].vol = 0;
        const int f = familyIndex(x.id);
        const int frames = f == 6 || f == 8 || f == 9 ? 48 : f == 4 || f == 5 ? 12 : 24;
        constexpr float targets[]{-21, -21, -22, -25, -26, -27, -24, -27, -26, -25, -22};
        // Median at each probe pitch/velocity for 80 independent recipes
        // per family (Tests/Results/FX/calibration.csv, mode 0). Keep the
        // established 4.3 dB strict window as a second check on both notes.
        constexpr float centres[11][2] = {
            {-21.01f, -22.08f},
            {-20.62f, -21.68f},
            {-20.33f, -22.63f},
            {-24.49f, -26.51f},
            {-26.34f, -27.23f},
            {-24.88f, -26.59f},
            {-22.82f, -24.16f},
            {-24.44f, -25.27f},
            {-24.19f, -26.21f},
            {-23.3f, -25.36f},
            {-21.44f, -23.16f},
        };
        for (int pass = 0; pass < 2; ++pass)
        {
            c.generation = ++serial;
            synth.update(c);
            synth.isolateAudition();
            const int key = (f == 0 ? 40 : 60) + pass * 12;
            synth.noteOn(key, pass ? 83.f : 107.f);
            double energy = 0, side = 0, total = 0, fundamental = 0, treble = 0;
            float peak = 0, spec[2 * N]{};
            const int root = juce::roundToInt(juce::MidiMessage::getMidiNoteInHertz(key) * N / sr);
            for (int i = 0; i < frames; ++i)
            {
                for (int j = 0; j < N; j += 64)
                {
                    synth.render(buffer, 0, 64);
                    for (int k = 0; k < 64; ++k)
                    {
                        float l = buffer.getSample(0, k), r = buffer.getSample(1, k);
                        float mid = (l + r) * .1235f, diff = (l - r) * patch.width * .1235f;
                        spec[j + k] = mid;
                        float power = mid * mid + diff * diff;
                        energy += power;
                        side += diff * diff;
                        peak = std::max(peak, std::abs(mid) + std::abs(diff));
                        if (!pass)
                            x.contour[i * 4 / frames] += power;
                    }
                }
                window.multiplyWithWindowingTable(spec, N);
                fft.performFrequencyOnlyForwardTransform(spec, true);
                for (int k = 1; k < N / 2; ++k)
                {
                    float e = spec[k] * spec[k];
                    total += e;
                    if (std::abs(k - root) <= 1)
                        fundamental += e;
                    if (k > 192)
                        treble += e;
                    if (!pass)
                        x.band[std::clamp(int(std::floor(std::log2(k * float(sr) / N / 55))) + 1, 0, 9)] += e;
                }
            }
            synth.noteOff(-1, true);
            // A short strike can finish the feature window before either
            // echo arrives. Check the actual return and the room together.
            // Keep the original features and never exceed the pad horizon.
            if (pass == 0 && c.fx.delay > 0 && frames < 48)
            {
                const double tap = c.sync ? 60.0 / c.bpm * kSyncDivisionBeats[syncIndexFromKnob(c.fx.time)]
                                          : .05 + 1.15 * c.fx.time;
                const int end = std::min(48, int(std::ceil(1.5 * tap * sr / N)) + 1);
                for (int i = frames; i < end; ++i)
                    for (int j = 0; j < N; j += 64)
                    {
                        synth.render(buffer, 0, 64);
                        for (int k = 0; k < 64; ++k)
                        {
                            float l = buffer.getSample(0,k), r = buffer.getSample(1,k);
                            peak = std::max(peak, .1235f * (std::abs(l+r) + patch.width * std::abs(l-r)));
                        }
                    }
            }
            float db = float(10 * std::log10(energy / (frames * N) + 1e-14));
            bool strict = f == 2 || f == 4 || f == 5 || f == 7;
            if (!std::isfinite(db) || std::abs(db - centres[f][pass]) > 4.3f ||
                std::abs(db - targets[f] + pass * 1.3f) > (strict               ? 4.3f
                                                           : (f == 1 || f == 8) ? 4.9f
                                                                                : 5.4f) ||
                peak > .89f || side > .64 * energy || treble > total * .32 ||
                (f == 0 && fundamental < total * .045) || (f != 0 && f != 9 && fundamental > total * .994))
                x.usable = false;
            if (!pass)
            {
                for (auto &b : x.band)
                    b = float(std::sqrt(b / (total + 1.e-14)));
                for (auto &t : x.contour)
                    t = float(std::sqrt(t * 4 / (energy + 1.e-14)));
                x.stereo = float(std::sqrt(side / (energy + 1.e-14)));
            }
        }
        // Extra probes only on borderline families and only after passing
        // the general checks. Fixed CHAOS, no gain changes or audio-thread work.
        if (x.usable && (f == 4 || f == 7))
        {
            // Median dB of 80 recipes per family at MIDI 67, velocities 60/107.
            // Reuse the strict 4.3 dB window independently for each velocity.
            const float soft = f == 4 ? -30.3894f : -28.019f;
            const float firm = f == 4 ? -26.8147f : -25.0461f;
            x.usable = std::abs(strike(c,patch.width,f,60) - soft) <= 4.3f
                    && std::abs(strike(c,patch.width,f,107) - firm) <= 4.3f;
        }
        // Guard an intermediate register where table morphs and moving
        // partials can produce a very different balance than at either C.
        if (x.usable && (f==3 || f==5 || f==6 || f>=8))
        {
            constexpr float mid[]{0,0,0,-25.5f,0,-26.4f,-24.3f,0,-25.5f,-25.7f,-24.4f};
            x.usable=std::abs(strike(c,patch.width,f,83)-mid[f])<4.2f;
        }
        x.measured = true;
    }
};

// Refill a sparse group once. Particularly useful for struck sounds,
// where a short gate rejects more candidates on the level test.
template <typename Next> inline void refill(Group &g, Next next)
{
    if (std::count_if(g.begin(), g.end(), [](auto &x) { return x.usable; }) >= 3)
        return;
    for (auto &x : g)
        if (!x.usable)
            x = next();
}

// Do not run DSP on a click. Map only an empty queue for these
// families to pre-screened recipes. Prepared draws keep the full range.
inline void screenCold(Group &group, juce::Random &rng, const Request &req)
{
    const auto pool = strikePool(familyIndex(group[0].id));
    if (pool.empty()) return;
    for (auto &x : group)
    {
        size_t index = size_t(rng.nextInt(int(pool.size())));
        while (std::any_of(group.data(), &x, [&](auto &prev) { return prev.id == pool[index].id; }))
            index = (index + 1) % pool.size();
        auto &profile = pool[index];
        x.id = profile.id;
        // Only compare stored features for their actual layer and link setup.
        if (req.ctx == request({}, req.family).ctx)
        {
            for (int i = 0; i < 10; ++i) x.band[i] = profile.values[i] / 255.f;
            for (int i = 0; i < 4; ++i) x.contour[i] = profile.values[10+i] / 127.f;
            x.stereo = profile.values[14] / 255.f;
            x.measured = true;
        }
    }
}

class Selection
{
    std::array<std::array<Candidate, 3>, 12> recent{};
    std::array<Request,12> previous{};
    static float distance(const Candidate &a, const Candidate &b, const Request &r)
    {
        if (b.id < 0)
            return 2;
        if (a.id == b.id)
            return 0;
        if (a.measured && b.measured)
        {
            float spectrum = 0, shape = 0;
            for (int i = 0; i < 10; ++i)
                spectrum += juce::square(a.band[i] - b.band[i]);
            for (int i = 0; i < 4; ++i)
                shape += juce::square(a.contour[i] - b.contour[i]);
            return std::sqrt(spectrum) + .35f * std::sqrt(shape) + .5f * std::abs(a.stereo - b.stereo);
        }
        // Immediate path for a cold queue. Compare only audible layers.
        auto x = arrangement(a.id), y = arrangement(b.id);
        if (familyIndex(a.id) != familyIndex(b.id) || x.engine[0] != y.engine[0])
            return true;
        if (r.ctx.options.second && (x.engine[1] != y.engine[1] || octave(a.id, 1) != octave(b.id, 1)))
            return true;
        if (r.ctx.options.third && x.engine[2] != y.engine[2])
            return true;
        auto p = patchFor(a.id, r.ctx).ctl, q = patchFor(b.id, r.ctx).ctl;
        return std::abs(p.colour.bright - q.colour.bright) + std::abs(p.colour.unison - q.colour.unison) +
                   std::abs(p.fx.rev - q.fx.rev) + std::abs(p.fx.chorus - q.fx.chorus) >
               1.f;
    }

  public:
    Seed choose(const Group &group, const Request &req)
    {
        auto &history = recent[req.family + 1];
        auto& lastRequest=previous[req.family+1];
        if(lastRequest!=req)
        {
            for(auto& x:history)x.measured=false;
            lastRequest=req;
        }
        Candidate pick{};
        float best = -1;
        // For screened strikes, compare the full quartet against recent
        // timbres. All candidates still have to pass the same level checks.
        const bool compareAll = group[0].measured && !strikePool(familyIndex(group[0].id)).empty();
        for (auto &x : group)
        {
            if (!x.usable)
                continue;
            float d = 2;
            for (auto &old : history)
                d = std::min(d, distance(x, old, req));
            // Stop once separated. If the pool is tight, prefer a closer
            // match over repeating an exact seed.
            if (d > best)
            {
                best = d;
                pick = x;
            }
            if (d >= .72f && (!compareAll || d >= 2.f))
                break;
        }
        if (pick.id < 0)
        {
            const int f = familyIndex(group[0].id);
            int start = int(group[0].id % 4);
            for (int i = 0; i < 4; ++i)
            {
                pick.id = spare[f][(start + i) % 4];
                if (std::none_of(history.begin(), history.end(), [&](auto &x) { return x.id == pick.id; }))
                    break;
            }
        }
        history[2] = history[1];
        history[1] = history[0];
        history[0] = pick;
        return pick.id;
    }
};

// Owned by the editor only. No processor or live parameter pointers on the
// worker. The queue is bounded and each completed batch has a request epoch.
class Selector final : private juce::Thread
{
    juce::CriticalSection lock;
    juce::Random fallback;
    Request current{};
    uint64_t epoch = 0;
    std::deque<Group> ready;
    Selection selection;
    void run() override
    {
        juce::ScopedNoDenormals no;
        juce::Random rng;
        Audition ear;
        while (!threadShouldExit())
        {
            Request req;
            uint64_t ticket = 0;
            {
                const juce::ScopedLock guard(lock);
                if (ready.size() < 3)
                {
                    ticket = epoch;
                    req = current;
                }
            }
            if (!ticket)
            {
                wait(-1);
                continue;
            }
            auto group = draw(rng, req.family);
            for (auto &x : group)
            {
                if (threadShouldExit())
                    return;
                ear.measure(x, req);
                const juce::ScopedLock guard(lock);
                if (ticket != epoch)
                    break;
            }
            const int type = familyIndex(group[0].id);
            refill(group, [&]() {
                {
                    const juce::ScopedLock guard(lock);
                    if (ticket != epoch || threadShouldExit())
                        return Candidate{};
                }
                auto x = draw(rng, type)[0];
                ear.measure(x, req);
                return x;
            });
            const juce::ScopedLock guard(lock);
            if (ticket == epoch)
                ready.push_back(group);
        }
    }

  public:
    Selector() : Thread("BLANDA audition") { startThread(Priority::low); }
    ~Selector() override { stopThread(-1); }
    void prepare(Request req)
    {
        const juce::ScopedLock guard(lock);
        if (!epoch || current != req)
        {
            current = req;
            ++epoch;
            ready.clear();
            notify();
        }
    }
    Seed next(Request req, bool *measured = nullptr)
    {
        prepare(req);
        Group g;
        {
            const juce::ScopedLock guard(lock);
            if (measured) *measured = !ready.empty();
            if (ready.empty())
            {
                g = draw(fallback, req.family);
                screenCold(g, fallback, req);
            }
            else
            {
                g = ready.front();
                ready.pop_front();
                notify();
            }
        }
        return selection.choose(g, req);
    }
};
} // namespace blanda
