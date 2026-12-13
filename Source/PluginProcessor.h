#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CrucibleEngine.h"
#include <array>
#include <atomic>

class CrucibleProcessor : public juce::AudioProcessor
{
public:
    CrucibleProcessor();
    ~CrucibleProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CRUCIBLE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // dati per l'interfaccia (scritti dal thread audio, letti dal timer dell'interfaccia)
    static constexpr int kScope = 1024;
    std::array<std::atomic<float>, kScope> scope {};
    std::atomic<int> scopePos { 0 }, voiceCount { 0 };
    std::atomic<double> currentBpm { 120.0 };
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    crucible::Engine engine;
    crucible::Params readParams() const;
    std::atomic<float>* raw (const char* id) const { return apvts.getRawParameterValue (id); }
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrucibleProcessor)
};
