#pragma once

#include "PluginProcessor.h"
#include "Landscape.h"
#include "Presets/Share.h"
#include "DSP/Selector.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <atomic>
#include <functional>

// Thin subclass that exposes pageFinishedLoading as a std::function callback.
// JUCE 8.0.0's WebBrowserComponent only offers this via a virtual override, not
// a listener — subclassing is the cleanest way to get a page-load signal.
struct BlandaWebBrowserComponent : public juce::WebBrowserComponent
{
    using juce::WebBrowserComponent::WebBrowserComponent;

    std::function<void()> onPageFinishedLoading;

    void pageFinishedLoading (const juce::String& /*url*/) override
    {
        if (onPageFinishedLoading)
            onPageFinishedLoading();
    }
};

class BlandaAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    BlandaAudioProcessorEditor (BlandaAudioProcessor&, PresetManager = PresetManager());
    ~BlandaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using Completion=juce::WebBrowserComponent::NativeFunctionCompletion;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<blanda::Share> pending;
    int previewSession=-1;
    bool browsing=false;
    void chooseFile(const juce::Array<juce::var>&, Completion);
    juce::var importCopies(const juce::Array<juce::var>&);

    BlandaAudioProcessor& processor;
    PresetManager library;
    PresetManager::Index presetIndex; // accessed only on the scanner thread
    std::unique_ptr<juce::ThreadPool> scanner;
    juce::var uiState();
    juce::var command(const juce::Array<juce::var>&);
    std::vector<float> previous;
    juce::String previousOptions;
    int previousSession=-1;
    int previousWheels=-1;
    bool bending = false;
    void releasePitch();
    bool previousUndo=false;
    int dragging=-1;
    bool started=false;
    void finishGesture();
    blanda::Selector selector;
    blanda::Landscape landscape;
    bool capturing = false;

    // Wait for the first page load before sending events to WebView2.
    std::atomic<bool> pageLoaded { false };

    // Set false at the very top of the destructor, BEFORE webComponent is
    // torn down. Every native-function lambda (randomize, savePreset, etc.)
    // checks this first — if WebView2 dispatches a queued JS call while the
    // editor is mid-destruction, the lambda early-returns instead of touching
    // a half-destroyed `this`. Declared BEFORE webComponent so it outlives
    // webComponent's destructor (members destruct in reverse declaration order).
    std::atomic<bool> editorAlive { true };

    // JUCE 8 Web Browser Component (subclassed for page-load callback)
    BlandaWebBrowserComponent webComponent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlandaAudioProcessorEditor)
};
