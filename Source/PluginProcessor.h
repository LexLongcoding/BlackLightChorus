#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "dsp/TapeChorusEngine.h"

class BlackLightChorusProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    BlackLightChorusProcessor();
    ~BlackLightChorusProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Black Light Chorus"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.12; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // How much the effect is "applied", from the settings alone (0..1). Used by the
    // black-light bar and by the UV-reactive paint. Safe to call from the UI thread.
    float settingsGlow() const;

    // Live values for the UI (written by the audio thread)
    std::atomic<float> uiActivity { 0.0f };   // 0..1, how much the effect is changing the audio right now
    std::atomic<float> uiInput    { 0.0f };   // input RMS (linear)
    std::atomic<float> uiTransport{ 0.0f };   // transport offset in ms (wow + flutter + drift...)

    blc::Params readParams() const;

private:
    void handleAsyncUpdate() override;
    void applyProgram (int);

    blc::TapeChorusEngine engine;
    std::atomic<int> pendingProgram { -1 };
    int currentProgram = 0;

    struct Ptrs { std::atomic<float>* p[14] {}; } ptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlackLightChorusProcessor)
};
