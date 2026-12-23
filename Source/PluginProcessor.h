#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CrucibleEngine.h"
#include "CrucibleFx.h"
#include "Seed.h"
#include "ParamMap.h"
#include <array>
#include <atomic>

class CrucibleProcessor : public juce::AudioProcessor
{
public:
    using Values = std::array<float, pid::count>;   // valori "veri" (non normalizzati) di tutti i parametri

    CrucibleProcessor();
    ~CrucibleProcessor() override;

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
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // dati per l'interfaccia (scritti dal thread audio, letti dal timer dell'interfaccia)
    static constexpr int kScope = 1024;
    std::array<std::atomic<float>, kScope> scope {};
    std::atomic<int> scopePos { 0 }, voiceCount { 0 }, strandCount { 0 };
    std::atomic<double> currentBpm { 120.0 };
    std::atomic<float> leadVar[3][16] {}; std::atomic<bool> leadVarOk { false };   // VARIATION della nota piu recente, per CAPTURE

    // MOTION disegnati a mano (forma "Custom")
    void setMotionData (int slot, const MotionData&);
    MotionData getMotionData (int slot) const;
    std::atomic<int> motionVersion { 0 };

    // ordine degli effetti
    void setFxOrder (const int* order);
    void getFxOrder (int* order) const;
    std::atomic<int> fxVersion { 0 };

    // SEED: genera candidati, li ascolta offline, tiene il migliore. I giudizi insegnano i gusti.
    void requestSeed (int category);
    void rateCurrent (bool like);
    void requestMutate();

    // preset: quelli di fabbrica (dentro il plugin) e quelli salvati dall'utente (file nella cartella dei preset)
    struct Preset { juce::String name, category; bool user = false; Values values {}; juce::File file;
                    std::array<int, crucible::kNumFx> order { 0, 1, 2, 3, 4, 5, 6, 7 }; };   // ordine degli effetti (preset di fabbrica: "fxo=")
    int getNumPresets() const { return (int) presets.size(); }
    const Preset& getPreset (int i) const { return presets[(size_t) i]; }
    void loadPreset (int index);
    bool saveUserPreset (const juce::String& name, const juce::String& category = {});
    bool editUserPreset (int index, const juce::String& name, const juce::String& category);   // nome e categoria
    static juce::String validCategory (const juce::String& c);
    bool deleteUserPreset (int index);
    int findUserPreset (const juce::String& name) const;
    std::atomic<int> currentPreset { -1 }, presetVersion { 0 };
    std::atomic<bool> seedBusy { false };
    std::atomic<int> seedDone { 0 }, tasteLikes { 0 }, tasteDislikes { 0 };

    juce::RangedAudioParameter* param (int i) const { return params[(size_t) i]; }

private:
    class SeedThread;
    crucible::Engine engine;
    crucible::Fx fx;
    std::atomic<int> fxOrder[crucible::kNumFx];
public:
    // scelte della pagina che non sono parametri (categoria di SEED, categoria dei preset, pagina aperta, griglia...):
    // la pagina le manda come testo JSON, qui si salvano con il progetto
    juce::String getUiState() const { const juce::SpinLock::ScopedLockType l (uiLock); return uiState; }
    void setUiState (const juce::String& s) { const juce::SpinLock::ScopedLockType l (uiLock); uiState = s; }
private:
    mutable juce::SpinLock uiLock; juce::String uiState;
private:
    crucible::FxParams buildFx (const Values& v) const;
    std::array<std::atomic<float>*, pid::count> raws {};
    std::array<juce::RangedAudioParameter*, pid::count> params {};

    std::atomic<int> mdKind[3], mdN[3];
    std::atomic<float> mdSteps[3][16], mdSlide[3][16], mdPts[3][8];
    std::atomic<int> mdNp[3];
    std::atomic<float> mdPx[3][crucible::kMaxPoints], mdPy[3][crucible::kMaxPoints], mdPc[3][crucible::kMaxPoints];

    crucible::Params buildParams (const Values& v) const;
    Values currentValues() const;
    Values generate (int category, juce::Random& rng) const;
    void applyValues (const Values& v);
    std::vector<float> normalised (const Values& v) const;

    juce::CriticalSection tasteLock;
    std::vector<std::vector<float>> likes, dislikes;
    juce::File tasteFile() const;
    void loadTaste();
    void saveTaste();

    std::unique_ptr<SeedThread> seedThread;
    std::atomic<int> pendingCategory { -1 };
    static constexpr int kMutate = 100;
    std::array<bool, pid::count> isFloat {};
    float volNow = 1.0f;   // VOLUME applicato (scivola fino al valore nuovo)
    std::vector<Preset> presets;
    void loadFactoryPresets();
    void scanUserPresets();
    juce::File userPresetFolder() const;
    std::unique_ptr<juce::XmlElement> stateXml();
    void restoreFromXml (const juce::XmlElement& xml);

    JUCE_DECLARE_WEAK_REFERENCEABLE (CrucibleProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrucibleProcessor)
};
