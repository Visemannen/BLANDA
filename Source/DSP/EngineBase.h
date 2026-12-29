#pragma once
#include "Recipe.h"

#include <juce_audio_basics/juce_audio_basics.h>

/**
 * Base class for all synthesis engines in BLANDA.
 */
class EngineBase
{
public:
    virtual ~EngineBase() = default;

    virtual void prepare (double sampleRate, int samplesPerBlock) = 0;
    
    /** 
     * Process a block of audio. 
     * In a polyphonic context, this might be called per voice.
     */
    virtual void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples) = 0;

    /**
     * Randomize the internal state of this specific engine.
     * categoryHint: 0=Bass, 1=Lead, 2=Pad, 3=Texture
     */
    virtual void randomize (blanda::Seed seed, int categoryHint = 0) = 0;

    /**
     * Set a normalized parameter [0, 1].
     */
    virtual void setParameter (int index, float value) = 0;

    virtual void noteOn (int midiNoteNumber, float velocity) = 0;
    virtual void noteOff (float velocity) = 0;

    /** Returns true when the engine's envelope has fully released and the voice is silent. */
    virtual bool isSilent() const = 0;

    virtual void setBPM (double bpm, bool sync) {}
    virtual void setDetuneScale   (float /*scale*/)       {}
    virtual void setUnisonSpread  (float /*spreadCents*/) {}

    virtual void setAttackRelease (float atkSec, float relSec) {}
    virtual float getAttack()  const { return 0.1f; }
    virtual float getRelease() const { return 0.5f; }

    void setModWheel  (float norm) noexcept { modWheel      = norm; }
    void setPitchBend (float mult) noexcept { pitchBendMult = mult; }

    void setColour(blanda::Colour c) noexcept { colour=c; }
    void setStyle(int index) noexcept { recipeStyle=index; }
    void setVoiceIndex(int index) noexcept { voiceIndex=index; }

protected:
    blanda::Colour colour;
    int voiceIndex=0, recipeStyle=-1;
    float modWheel      = 0.0f;
    float pitchBendMult = 1.0f;
};
