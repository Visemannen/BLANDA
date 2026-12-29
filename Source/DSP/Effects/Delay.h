#pragma once
#include "../SyncDivisions.h"
#include <juce_audio_basics/juce_audio_basics.h>

// Up to a bar at 30 BPM plus the 3:2 right tap. Crossfade tap changes.
class Delay
{
    juce::AudioBuffer<float> line;
    int pos = 0, valid = 0, fade = 0, fadeLength = 1, now = 1, previous = 1;
    juce::SmoothedValue<float> send, wobble, colour;
    float wow = 0, flutter = 0;
    bool synced = false, classic = false;
    juce::Random driftSource{0};
    float speed = 0, acceleration = 0, flutterSpeed = 0, flutterAcceleration = 0;
    int motorLeft = 0, motorPeriod = 0;
    void advanceMotor()
    {
        if (motorLeft == 0)
        {
            // Interpolate speed, not position. This bounds pitch excursion
            // and keeps the read heads continuous across speed changes.
            motorLeft = motorPeriod;
            acceleration = (.16f * (driftSource.nextFloat() * 2 - 1) - speed) / motorPeriod;
            flutterAcceleration = (.16f * (driftSource.nextFloat() * 2 - 1) - flutterSpeed) / motorPeriod;
        }
        speed += acceleration;
        flutterSpeed += flutterAcceleration;
        --motorLeft;
    }
    float sr = 48000, fb = 0, lp[2]{}, loopLow[2]{}, coeff = .5f;

  public:
    void prepare(double rate, int)
    {
        sr = float(rate);
        line.setSize(2, int(12.01 * sr) + 4);
        send.reset(sr, .012);
        wobble.reset(sr, .04);
        colour.reset(sr, .02);
        fadeLength = int(.018f * sr);
        coeff = 1 - std::exp(-juce::MathConstants<float>::twoPi * 5300 / sr);
        motorPeriod = std::max(1, int(rate / 5.31));
        reset();
    }
    void reset(bool legacy = false, juce::int64 seed = 0)
    {
        classic = legacy;
        driftSource.setSeed(seed);
        motorLeft = 0;
        speed = flutterSpeed = 0;
        pos = valid = fade = 0;
        lp[0] = lp[1] = loopLow[0] = loopLow[1] = wow = flutter = 0;
    }
    void setParameters(float knob, float feedback, float mix, double tempo, bool sync, float motion = 0, float drive = 0)
    {
        synced = sync;
        if (valid)
        {
            wobble.setTargetValue(motion);
            colour.setTargetValue(drive);
        }
        else
        {
            wobble.setCurrentAndTargetValue(motion);
            colour.setCurrentAndTargetValue(drive);
        }
        double seconds =
            sync ? 60.0 / juce::jlimit(30., 400., tempo) * kSyncDivisionBeats[syncIndexFromKnob(knob)]
                 : .05 + knob * 1.15;
        int target = juce::jlimit(1, (line.getNumSamples() - 2) * 2 / 3, int(std::round(sr * seconds)));
        if (target != now && fade == 0)
        {
            previous = now;
            now = target;
            fade = valid ? fadeLength : 0;
        }
        fb = juce::jlimit(0.f, .82f, feedback);
        if (valid)
            send.setTargetValue(mix);
        else
            send.setCurrentAndTargetValue(mix);
    }
    void process(juce::AudioBuffer<float> &out)
    {
        int length = line.getNumSamples();
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            const float wet = send.getNextValue();
            // The first synced tap stays on the grid. Only its recirculating copy drifts.
            constexpr float tau = juce::MathConstants<float>::twoPi;
            const float drift = wobble.getNextValue() * sr * (classic ? 1.f : 1.f / 1.16f) *
                                (.0025f * std::sin(wow) + .000126f * std::sin(flutter));
            if (!classic) advanceMotor();
            wow += tau * .51f / sr * (1 + speed);
            flutter += tau * 5.31f / sr * (1 + flutterSpeed);
            if (wow >= tau) wow -= tau;
            if (flutter >= tau) flutter -= tau;
            const float heat = colour.getNextValue();
            for (int c = 0; c < 2; ++c)
            {
                float *data = line.getWritePointer(c);
                auto tap = [&](int delay, float offset)
                {
                    const float t = float(c ? delay + delay / 2 : delay) + offset;
                    const int d = int(t);
                    if (!classic && offset != 0)
                    {
                        // Four-point Lagrange on delays d-1 through d+2.
                        // Never read stale samples behind the validity boundary.
                        auto at = [&](int age)
                        {
                            if (age <= 0 || age > valid) return 0.f;
                            int p = pos - age;
                            return data[p < 0 ? p + length : p];
                        };
                        const float u = t - d;
                        return at(d) * ((1+u)*(1-u)*(2-u)*.5f)
                             + at(d+1) * ((1+u)*u*(2-u)*.5f)
                             - (at(d-1)*(2-u) + at(d+2)*(1+u)) * (u*(1-u)/6.f);
                    }
                    if (d > valid) return 0.f;
                    const int index = (pos + length - d) % length;
                    const float next = d == valid ? 0.f : data[index ? index - 1 : length - 1];
                    return data[index] + (next - data[index]) * (t - d);
                };
                auto head = [&](float offset)
                {
                    const float x = tap(now, offset);
                    return fade ? x + (tap(previous, offset) - x) * float(fade) / fadeLength : x;
                };
                const float repeat = head(drift);
                const float x = synced ? head(0) : repeat;
                lp[c] += coeff * (x - lp[c]);
                // A soft knee and treble loss on successive passes. Unity small-signal gain.
                loopLow[c] += coeff * (repeat - loopLow[c]);
                const float loop = loopLow[c];
                const float tape = loop / std::sqrt(1.f + 2.4f * heat * loop * loop);
                data[pos] = wet > 0 ? out.getSample(c, i) + fb * tape : 0;
                out.addSample(c, i, lp[c] * wet);
            }
            if (fade)
                --fade;
            if (++pos == length)
                pos = 0;
            if (valid < length)
                ++valid;
        }
    }
};
