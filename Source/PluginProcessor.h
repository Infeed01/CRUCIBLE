#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CrucibleEngine.h"
#include "CrucibleFx.h"
#include "Seed.h"
#include <array>
#include <atomic>

// elenco unico degli id dei parametri: da qui nascono sia l'enum sia la tabella dei nomi
#define CRUCIBLE_FILTER_IDS(X, S) X(fType##S) X(fPos##S) X(fCut##S) X(fRes##S) X(fDrive##S) X(fEnv##S) X(fDecay##S) X(fKey##S) X(fFm##S) X(fMix##S)
#define CRUCIBLE_MOTION_IDS(X, M) X(M##Form) X(M##Dest) X(M##Depth) X(M##Rate) X(M##Var) X(M##Shape) X(M##Accel) X(M##Retrig) X(M##Loop)
#define CRUCIBLE_PARAM_IDS(X) \
    X(heat) X(temper) \
    X(waveA) X(ratioA) X(fineA) X(levelA) X(xA) X(yA) X(fbA) \
    X(waveB) X(ratioB) X(fineB) X(levelB) X(xB) X(yB) X(fmBA) \
    X(ratioC) X(amtC) X(ratioD) X(amtD) X(fmDecay) \
    X(forgeType) X(forgeSend) X(forgeDrive) X(forgeParam) X(forgeFeedback) X(forgeToA) X(forgeLevel) \
    CRUCIBLE_FILTER_IDS(X, A) CRUCIBLE_FILTER_IDS(X, B) X(routing) \
    X(driveType) X(drive) X(driveParam) X(driveMix) X(core) \
    X(att) X(dec) X(sus) X(rel) \
    X(unison) X(detune) X(width) X(bite) X(sub) X(drift) X(bendRange) X(out) X(horde) \
    CRUCIBLE_MOTION_IDS(X, m1) CRUCIBLE_MOTION_IDS(X, m2) CRUCIBLE_MOTION_IDS(X, m3) \
    X(mpe) X(pressDest) X(pressAmt) X(slideDest) X(slideAmt) \
    X(sqOn) X(sqAmt) X(sqSpeed) X(sqBright) X(sqLink) X(shOn) X(shHz) X(shMix) X(shSpread) X(shLink) X(chOn) X(chPattern) X(chDepth) X(chSmooth) X(chRate) X(chLink) X(ecOn) X(ecRate) X(ecFeedback) X(ecBurn) X(ecTone) X(ecMix) X(ecDuck) X(ecDuckRel) X(ecPing) X(ecLink) X(rvOn) X(rvType) X(rvSize) X(rvDecay) X(rvPre) X(rvTone) X(rvLowCut) X(rvMix) X(rvDuck) X(rvDuckRel) X(rvLink) X(wdOn) X(wdAmt) X(wdRate) X(wdLink) X(frOn) X(frLen) X(frLevel) X(clOn) X(clDrive) X(clHard) X(clLink) X(klOn) X(klDepth) X(klRel) X(klLows) X(quality)

namespace pid
{
#define X(name) name,
enum Id { CRUCIBLE_PARAM_IDS(X) count };
#undef X
extern const char* const names[count];
}

struct MotionData
{
    int kind = 0, n = 16;                 // 0 scalini, 1 curva
    float steps[16] = {}, slide[16] = {}, pts[8] = {};
};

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
    std::atomic<int> scopePos { 0 }, voiceCount { 0 };
    std::atomic<double> currentBpm { 120.0 };

    // MOTION disegnati a mano (forma "Custom")
    void setMotionData (int slot, const MotionData&);
    MotionData getMotionData (int slot) const;
    std::atomic<int> motionVersion { 0 };

    // ordine degli effetti (KICK LOCK e sempre l'ultimo)
    void setFxOrder (const int* order);
    void getFxOrder (int* order) const;
    std::atomic<int> fxVersion { 0 };

    // SEED: genera candidati, li ascolta offline, tiene il migliore. I giudizi insegnano i gusti.
    void requestSeed (int category);
    void rateCurrent (bool like);
    std::atomic<bool> seedBusy { false };
    std::atomic<int> seedDone { 0 }, tasteLikes { 0 }, tasteDislikes { 0 };

    juce::RangedAudioParameter* param (int i) const { return params[(size_t) i]; }

private:
    class SeedThread;
    crucible::Engine engine;
    crucible::Fx fx;
    std::atomic<int> fxOrder[crucible::kNumFx];
    crucible::FxParams buildFx (const Values& v) const;
    std::array<std::atomic<float>*, pid::count> raws {};
    std::array<juce::RangedAudioParameter*, pid::count> params {};

    std::atomic<int> mdKind[3], mdN[3];
    std::atomic<float> mdSteps[3][16], mdSlide[3][16], mdPts[3][8];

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

    JUCE_DECLARE_WEAK_REFERENCEABLE (CrucibleProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrucibleProcessor)
};
