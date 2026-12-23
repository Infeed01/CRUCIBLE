#include "PluginProcessor.h"
#include "BinaryData.h"
#if ! CRUCIBLE_NO_WEBVIEW
 #include "WebEditor.h"
#endif


using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using API = juce::AudioParameterInt;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

static NR logRange (float lo, float hi, float centre)
{
    NR r (lo, hi); r.setSkewForCentre (centre); return r;
}

juce::AudioProcessorValueTreeState::ParameterLayout CrucibleProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const juce::StringArray waves { "Sine", "Saw", "XY" };
    const juce::StringArray dists { "Tube", "Fold", "Hard Clip", "Diode", "Rectify", "Lo-Fi", "Harmonic", "Bias", "Melt" };
    const juce::StringArray filts { "Off", "LP 12", "Ladder 24", "Band", "High", "Notch", "Comb +", "Comb -", "Phaser", "Ring", "Vox" };
    const juce::StringArray poss { "Pre", "Loop", "Post" };
    juce::StringArray dests; for (auto* d : kDestNames) dests.add (d);   // tabella in ParamMap.h
    auto f = [&l] (const juce::String& id, const juce::String& name, NR range, float def) { l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, range, def)); };
    auto c = [&l] (const juce::String& id, const juce::String& name, const juce::StringArray& items, int def) { l.add (std::make_unique<APC> (juce::ParameterID { id, 1 }, name, items, def)); };
    auto b = [&l] (const juce::String& id, const juce::String& name, bool def) { l.add (std::make_unique<APB> (juce::ParameterID { id, 1 }, name, def)); };

    f ("heat", "HEAT", NR (0.0f, 1.0f), 0.5f);
    f ("temper", "TEMPER", NR (0.0f, 1.0f), 0.0f);

    c ("waveA", "A Wave", waves, 0);
    f ("ratioA", "A Ratio", logRange (0.25f, 16.0f, 2.0f), 1.0f);
    f ("fineA", "A Fine", NR (-50.0f, 50.0f), 0.0f);
    f ("levelA", "A Level", NR (0.0f, 1.0f), 0.7f);
    f ("xA", "A X", NR (0.0f, 1.0f), 0.0f);
    f ("yA", "A Y", NR (0.0f, 1.0f), 0.0f);
    f ("fbA", "A Feedback", NR (0.0f, 1.5f), 0.3f);

    c ("waveB", "B Wave", waves, 0);
    f ("ratioB", "B Ratio", logRange (0.25f, 16.0f, 2.0f), 2.0f);
    f ("fineB", "B Fine", NR (-50.0f, 50.0f), 0.0f);
    f ("levelB", "B Level", NR (0.0f, 1.0f), 0.0f);
    f ("xB", "B X", NR (0.0f, 1.0f), 0.0f);
    f ("yB", "B Y", NR (0.0f, 1.0f), 0.0f);
    f ("fmBA", "FM B > A", NR (0.0f, 6.0f), 1.0f);

    f ("ratioC", "C Ratio", logRange (0.25f, 16.0f, 2.0f), 3.0f);
    f ("amtC", "FM C > B", NR (0.0f, 3.0f), 0.0f);
    f ("ratioD", "D Ratio", logRange (0.25f, 16.0f, 2.0f), 1.0f);
    f ("amtD", "FM D > A", NR (0.0f, 3.0f), 0.0f);
    f ("fmDecay", "FM Decay", logRange (0.0f, 2.0f, 0.2f), 0.0f);

    c ("forgeType", "Forge Type", dists, 0);
    f ("forgeSend", "Forge Send", NR (0.0f, 1.0f), 0.5f);
    f ("forgeDrive", "Forge Drive", NR (0.0f, 5.0f), 2.0f);
    f ("forgeParam", "Forge Shape", NR (0.0f, 1.0f), 0.5f);
    f ("forgeFeedback", "Forge Feedback", NR (0.0f, 1.0f), 0.0f);
    f ("forgeToA", "Forge > A", NR (0.0f, 1.5f), 0.3f);
    f ("forgeLevel", "Forge Level", NR (0.0f, 1.0f), 0.4f);

    for (int i = 0; i < 2; ++i)
    {
        const juce::String s = i == 0 ? "A" : "B", n = "Filter " + s + " ";
        c ("fType" + s, n + "Type", filts, 0);
        c ("fPos" + s, n + "Position", poss, i == 0 ? 0 : 2);
        f ("fCut" + s, n + "Cutoff", logRange (20.0f, 18000.0f, 1000.0f), i == 0 ? 1000.0f : 4000.0f);
        f ("fRes" + s, n + "Resonance", NR (0.0f, 0.97f), 0.4f);
        f ("fDrive" + s, n + "Drive", NR (1.0f, 4.0f), 1.0f);
        f ("fEnv" + s, n + "Env", NR (0.0f, 6.0f), 0.0f);
        f ("fDecay" + s, n + "Env Decay", logRange (0.01f, 2.0f, 0.2f), 0.15f);
        f ("fKey" + s, n + "Key Track", NR (0.0f, 1.0f), 0.5f);
        f ("fFm" + s, n + "FM", NR (0.0f, 4.0f), 0.0f);
        f ("fMix" + s, n + "Mix", NR (0.0f, 1.0f), 1.0f);
    }
    c ("routing", "Filter Routing", juce::StringArray { "Series", "Parallel" }, 0);

    c ("driveType", "Drive Type", dists, 0);
    f ("drive", "Drive", NR (0.0f, 5.0f), 1.5f);
    f ("driveParam", "Drive Shape", NR (0.0f, 1.0f), 0.0f);
    f ("driveMix", "Drive Mix", NR (0.0f, 1.0f), 1.0f);
    f ("core", "CORE", NR (0.0f, 1.0f), 0.0f);

    f ("att", "Attack", logRange (0.001f, 2.0f, 0.05f), 0.002f);
    f ("dec", "Decay", logRange (0.01f, 4.0f, 0.4f), 0.3f);
    f ("sus", "Sustain", NR (0.0f, 1.0f), 0.8f);
    f ("rel", "Release", logRange (0.01f, 4.0f, 0.3f), 0.05f);

    l.add (std::make_unique<API> (juce::ParameterID { "unison", 1 }, "Unison", 1, crucible::kMaxUnison, 1));
    f ("detune", "Detune", NR (0.0f, 40.0f), 12.0f);
    f ("width", "Width", NR (0.0f, 1.0f), 0.6f);
    f ("bite", "BITE", NR (0.0f, 1.0f), 0.0f);
    f ("pEnvAmt", "Pitch Env Amount", NR (-48.0f, 48.0f), 0.0f);
    f ("pEnvTime", "Pitch Env Time", logRange (0.01f, 4.0f, 0.25f), 0.2f);
    f ("pEnvCurve", "Pitch Env Curve", NR (0.0f, 1.0f), 0.6f);
    f ("sub", "Sub Lock", NR (0.0f, 1.0f), 0.0f);
    f ("noise", "Noise", NR (0.0f, 1.0f), 0.0f);
    f ("noiseDec", "Noise Decay", logRange (0.005f, 2.0f, 0.15f), 0.15f);
    b ("lvlLock", "Level Lock", false);
    f ("drift", "Drift", NR (0.0f, 1.0f), 0.3f);
    l.add (std::make_unique<API> (juce::ParameterID { "bendRange", 1 }, "Bend Range", 0, 24, 12));
    f ("out", "Output", NR (-24.0f, 6.0f), 0.0f);
    f ("horde", "HORDE", NR (0.0f, 1.0f), 0.0f);

    const juce::StringArray forms { "EMO steps", "Octave steps", "Rise", "Dive", "Gesture", "Siren", "Custom", "Zap", "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Random", "Scream steps", "Stutter steps", "Fifth steps", "Gallop steps", "Riser steps" };
    const juce::StringArray rates { "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" };
    for (int i = 1; i <= 3; ++i)
    {
        const juce::String m = "m" + juce::String (i), n = "Motion " + juce::String (i) + " ";
        c (m + "Form", n + "Form", forms, i == 1 ? 0 : (i == 2 ? 4 : 5));
        c (m + "Dest", n + "Dest", dests, 0);
        f (m + "Depth", n + "Depth", NR (-1.0f, 1.0f), 0.0f);
        c (m + "Rate", n + "Rate", rates, i == 1 ? 1 : (i == 2 ? 5 : 2));
        f (m + "Var", n + "Variation", NR (0.0f, 1.0f), 0.0f);
        f (m + "Shape", n + "Siren Shape", NR (0.0f, 1.0f), 0.3f);
        f (m + "Accel", n + "Siren Accel", NR (0.0f, 4.0f), 0.0f);
        b (m + "Retrig", n + "Retrig", true);
        b (m + "Loop", n + "Loop", true);
    }

    b ("mpe", "MPE", false);
    c ("pressDest", "Pressure Dest", dests, 11);
    f ("pressAmt", "Pressure Amount", NR (-1.0f, 1.0f), 0.5f);
    c ("slideDest", "Slide Dest", dests, 5);
    f ("slideAmt", "Slide Amount", NR (-1.0f, 1.0f), 0.5f);
    const juce::StringArray sources { "Off", "MOTION 1", "MOTION 2", "MOTION 3", "Pressure", "Slide", "Velocity", "Key", "Random", "Mod Wheel" };
    for (int k = 1; k <= crucible::kNumMatrix; ++k)   // matrice libera stile Serum
    {
        const juce::String m = "mx" + juce::String (k), n = "Matrix " + juce::String (k) + " ";
        c (m + "Src", n + "Source", sources, 0);
        c (m + "Dest", n + "Dest", dests, 0);
        f (m + "Amt", n + "Amount", NR (-1.0f, 1.0f), 0.0f);
    }

    // ---- effetti
    const NR unit (0.0f, 1.0f);
    b ("sqOn", "Squash On", false); f ("sqAmt", "Squash Amount", unit, 0.5f); f ("sqSpeed", "Squash Speed", unit, 0.5f); f ("sqBright", "Squash Bright", NR (-1.0f, 1.0f), 0.0f); f ("sqLink", "Squash Heat Link", unit, 0.0f);
    b ("shOn", "Shift On", false); f ("shHz", "Shift Hz", NR (-1000.0f, 1000.0f, 0.0f, 0.4f, true), 50.0f); f ("shMix", "Shift Mix", unit, 1.0f); b ("shSpread", "Shift Stereo", false); f ("shLink", "Shift Heat Link", unit, 0.0f);
    b ("chOn", "Chop On", false); l.add (std::make_unique<API> (juce::ParameterID { "chPattern", 1 }, "Chop Pattern", 0, 65535, 0xB6DB)); f ("chDepth", "Chop Depth", unit, 1.0f); f ("chSmooth", "Chop Smooth", unit, 0.2f);
    c ("chRate", "Chop Rate", juce::StringArray { "1/32", "1/16", "1/8", "1/4" }, 1); f ("chLink", "Chop Heat Link", unit, 0.0f);
    b ("ecOn", "Echo On", false); c ("ecRate", "Echo Time", juce::StringArray { "1/16", "1/8", "1/8 dot", "1/4", "1/4 dot", "1/2" }, 2); f ("ecFeedback", "Echo Feedback", NR (0.0f, 0.95f), 0.45f);
    f ("ecBurn", "Echo Burn", unit, 0.2f); f ("ecTone", "Echo Tone", unit, 0.6f); f ("ecMix", "Echo Mix", unit, 0.3f); f ("ecDuck", "Echo Duck", unit, 0.0f); f ("ecDuckRel", "Echo Duck Release", logRange (0.03f, 1.5f, 0.3f), 0.3f);
    b ("ecPing", "Echo Ping Pong", true); f ("ecLink", "Echo Heat Link", unit, 0.0f);
    b ("rvOn", "Reverb On", false); c ("rvType", "Reverb Type", juce::StringArray { "Metal", "Tank", "Pipe", "Container", "Warehouse", "Hall", "Plate" }, 5); f ("rvSize", "Reverb Size", unit, 0.5f); f ("rvDecay", "Reverb Decay", unit, 0.5f);
    f ("rvPre", "Reverb Pre-delay", NR (0.0f, 0.2f), 0.02f); f ("rvTone", "Reverb Tone", unit, 0.6f); f ("rvLowCut", "Reverb Low Cut", logRange (20.0f, 1000.0f, 200.0f), 200.0f); f ("rvMix", "Reverb Mix", unit, 0.3f);
    f ("rvDuck", "Reverb Duck", unit, 0.0f); f ("rvDuckRel", "Reverb Duck Release", logRange (0.03f, 1.5f, 0.3f), 0.3f); f ("rvLink", "Reverb Heat Link", unit, 0.0f);
    b ("wdOn", "Wide On", false); f ("wdAmt", "Wide Amount", unit, 0.5f); f ("wdRate", "Wide Rate", unit, 0.4f); f ("wdLink", "Wide Heat Link", unit, 0.0f);
    b ("rsOn", "Resonator On", false); f ("rsTune", "Resonator Tune", NR (-24.0f, 24.0f), 0.0f); c ("rsMat", "Resonator Material", juce::StringArray { "Harmonic", "Metal", "Bell", "Tube" }, 1);
    f ("rsDecay", "Resonator Decay", unit, 0.5f); f ("rsBright", "Resonator Bright", unit, 0.5f); f ("rsMix", "Resonator Mix", unit, 0.4f); f ("rsLink", "Resonator HEAT Link", unit, 0.0f);
    b ("clOn", "Clip On", false); f ("clDrive", "Clip Drive", NR (0.0f, 24.0f), 6.0f); f ("clHard", "Clip Hardness", unit, 0.3f); f ("clLink", "Clip Heat Link", unit, 0.0f);
    c ("quality", "Quality", juce::StringArray { "Eco", "High" }, 1);   // Eco: meta sovracampionamento, circa meta CPU; in export si usa sempre High
    c ("mono", "Voice Mode", juce::StringArray { "Poly", "Mono", "Legato" }, 0); f ("glide", "Glide", logRange (0.0f, 2.0f, 0.15f), 0.0f);
    f ("vol", "Volume", NR (-36.0f, 6.0f), 0.0f);   // volume finale, dopo gli effetti (OUT invece spinge dentro gli effetti)
    return l;
}

// ---------------- thread di SEED ----------------
class CrucibleProcessor::SeedThread : public juce::Thread
{
public:
    explicit SeedThread (CrucibleProcessor& p) : juce::Thread ("CRUCIBLE seed"), proc (p) {}
    void run() override
    {
        juce::Random rng;
        auto eng = std::make_unique<crucible::Engine>();
        while (! threadShouldExit())
        {
            wait (-1);
            if (threadShouldExit()) break;
            const int cat = proc.pendingCategory.exchange (-1);
            if (cat < 0) continue;

            std::vector<std::vector<float>> likes, dislikes;
            { const juce::ScopedLock sl (proc.tasteLock); likes = proc.likes; dislikes = proc.dislikes; }

            const bool mutate = cat == CrucibleProcessor::kMutate;
            const auto base = proc.currentValues();
            CrucibleProcessor::Values best {}; double bestScore = -1.0e9;
            static const int notes[seed::kNumCategories][3] = { { 66, -1, -1 }, { 66, -1, -1 }, { 33, -1, -1 }, { 57, 60, 64 }, { 69, -1, -1 }, { 57, -1, -1 }, { 48, -1, -1 }, { 54, -1, -1 } };
            const double sr = 48000.0; const int hold = (! mutate && cat == seed::kPad) ? 43200 : (! mutate && cat == seed::kSequence) ? 76800 : 21600, total = hold + 7200;
            std::vector<float> L ((size_t) total), R ((size_t) total);
            for (int k = 0; k < 12 && ! threadShouldExit(); ++k)
            {
                auto cand = mutate ? base : proc.generate (cat, rng);
                if (mutate)   // piccole variazioni del suono attuale: solo le manopole continue del synth, non gli effetti
                    for (int i = 0; i < (int) pid::sqOn; ++i)
                    {
                        if (! proc.isFloat[(size_t) i] || i == pid::out || i == pid::ratioA || i == pid::fineA || i == pid::fineB || i == pid::att || i == pid::dec || i == pid::sus || i == pid::rel || (i >= (int) pid::mx1Src && i <= (int) pid::mx8Amt) || rng.nextFloat() > 0.45f) continue;
                        auto* r = proc.params[(size_t) i];
                        const float nv = juce::jlimit (0.0f, 1.0f, r->convertTo0to1 (cand[(size_t) i]) + (rng.nextFloat() - 0.5f) * 0.14f);
                        cand[(size_t) i] = r->convertFrom0to1 (nv);
                    }
                { auto ep = proc.buildParams (cand); ep.mono = 0; ep.glide = 0; eng->setParams (ep); }   // i pad si provano con un accordo, anche se tu suoni in MONO
                eng->prepare (sr); eng->setTempo (150.0);
                for (int n : notes[mutate ? 1 : cat]) if (n >= 0) eng->noteOn (n, 1.0);
                eng->render (L.data(), R.data(), hold); eng->allNotesOff(); eng->render (L.data() + hold, R.data() + hold, total - hold);
                for (int i = 0; i < total; ++i) L[(size_t) i] = 0.5f * (L[(size_t) i] + R[(size_t) i]);
                const auto feat = seed::analyze (L.data(), total, sr);
                const double score = (mutate ? (feat.valid ? 0.0 : -99.0) : seed::ruleScore (feat, cat)) + seed::tasteScore (proc.normalised (cand), likes, dislikes) + 0.05 * rng.nextDouble();
                if (score > bestScore) { bestScore = score; best = cand; }
            }
            if (threadShouldExit()) break;
            juce::WeakReference<CrucibleProcessor> weak (&proc);
            juce::MessageManager::callAsync ([weak, best]
            {
                if (auto* p = weak.get()) { p->applyValues (best); p->seedBusy.store (false); p->seedDone.fetch_add (1); }
            });
        }
    }
private:
    CrucibleProcessor& proc;
};

CrucibleProcessor::CrucibleProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CRUCIBLE", createLayout())
{
    for (int i = 0; i < pid::count; ++i)
    {
        raws[(size_t) i] = apvts.getRawParameterValue (pid::names[i]);
        params[(size_t) i] = apvts.getParameter (pid::names[i]);
        jassert (raws[(size_t) i] != nullptr && params[(size_t) i] != nullptr);
    }
    for (int s = 0; s < 3; ++s)
    {
        mdKind[s].store (0); mdN[s].store (16);
        for (int k = 0; k < 16; ++k) { mdSteps[s][k].store ((float) (kEmo[k] / 6.0)); mdSlide[s][k].store ((float) kEmoSlide[k]); }
        for (int k = 0; k < 8; ++k) mdPts[s][k].store ((float) kGesture[k]);
        mdNp[s].store (0);
        for (int k = 0; k < crucible::kMaxPoints; ++k) { mdPx[s][k].store (0.0f); mdPy[s][k].store (0.0f); mdPc[s][k].store (0.0f); }
    }
    for (int i = 0; i < crucible::kNumFx; ++i) fxOrder[i].store (i);
    loadTaste();
    for (int i = 0; i < pid::count; ++i) isFloat[(size_t) i] = dynamic_cast<juce::AudioParameterFloat*> (params[(size_t) i]) != nullptr;
    loadFactoryPresets();
    scanUserPresets();
    { juce::WeakReference<CrucibleProcessor> prime (this); }   // crea il riferimento debole sul thread giusto
    seedThread = std::make_unique<SeedThread> (*this);
    seedThread->startThread();
}

CrucibleProcessor::~CrucibleProcessor()
{
    seedThread->signalThreadShouldExit();
    seedThread->notify();
    seedThread->stopThread (5000);
    masterReference.clear();
}

bool CrucibleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && layouts.getMainInputChannelSet().isDisabled();
}

CrucibleProcessor::Values CrucibleProcessor::currentValues() const
{
    Values v;
    for (int i = 0; i < pid::count; ++i) v[(size_t) i] = raws[(size_t) i] != nullptr ? raws[(size_t) i]->load (std::memory_order_relaxed) : 0.0f;
    return v;
}

crucible::Params CrucibleProcessor::buildParams (const Values& v) const
{
    MotionData md[3];
    for (int i = 0; i < 3; ++i)
    {
        md[i].kind = mdKind[i].load (std::memory_order_relaxed); md[i].n = mdN[i].load (std::memory_order_relaxed);
        for (int k = 0; k < 16; ++k) { md[i].steps[k] = mdSteps[i][k].load (std::memory_order_relaxed); md[i].slide[k] = mdSlide[i][k].load (std::memory_order_relaxed); }
        for (int k = 0; k < 8; ++k) md[i].pts[k] = mdPts[i][k].load (std::memory_order_relaxed);
        md[i].np = mdNp[i].load (std::memory_order_relaxed);
        for (int k = 0; k < crucible::kMaxPoints; ++k) { md[i].px[k] = mdPx[i][k].load (std::memory_order_relaxed); md[i].py[k] = mdPy[i][k].load (std::memory_order_relaxed); md[i].pc[k] = mdPc[i][k].load (std::memory_order_relaxed); }
    }
    return paramsFromValues (v.data(), md);
}

crucible::FxParams CrucibleProcessor::buildFx (const Values& v) const
{
    int order[crucible::kNumFx];
    for (int i = 0; i < crucible::kNumFx; ++i) order[i] = fxOrder[i].load (std::memory_order_relaxed);
    return fxFromValues (v.data(), order);
}

void CrucibleProcessor::setFxOrder (const int* order)
{
    bool seen[crucible::kNumFx] = {}; int clean[crucible::kNumFx]; int count = 0;
    for (int i = 0; i < crucible::kNumFx; ++i) { const int e = order[i]; if (e >= 0 && e < crucible::kNumFx && ! seen[e]) { seen[e] = true; clean[count++] = e; } }
    for (int e = 0; e < crucible::kNumFx; ++e) if (! seen[e]) clean[count++] = e;   // un ordine incompleto viene completato
    for (int i = 0; i < crucible::kNumFx; ++i) fxOrder[i].store (clean[i]);
    fxVersion.fetch_add (1);
}

void CrucibleProcessor::getFxOrder (int* order) const
{
    for (int i = 0; i < crucible::kNumFx; ++i) order[i] = fxOrder[i].load();
}

void CrucibleProcessor::prepareToPlay (double sampleRate, int)
{
    fx.prepare (sampleRate); volNow = std::pow (10.0f, raws[(size_t) pid::vol]->load() / 20.0f);
    engine.setParams (buildParams (currentValues()));
    engine.prepare (sampleRate, isNonRealtime() ? 1 : (int) std::lround (raws[(size_t) pid::quality]->load()));
}

void CrucibleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || n == 0) { midi.clear(); return; }
    const auto vals = currentValues();
    {
        // cambio di qualita (o export offline): il motore riparte alla nuova frequenza interna; le note in corso si interrompono
        const int wantQ = isNonRealtime() ? 1 : (int) std::lround (vals[(size_t) pid::quality]);
        if (wantQ != engine.quality()) engine.prepare (getSampleRate(), wantQ);
    }
    engine.setParams (buildParams (vals));
    const bool mpeOn = vals[(size_t) pid::mpe] > 0.5f;
    double hostBeats = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos2 = ph->getPosition())
        {
            if (auto bpm = pos2->getBpm()) { engine.setTempo (*bpm); currentBpm.store (*bpm); }
            if (pos2->getIsPlaying()) if (auto ppq = pos2->getPpqPosition()) hostBeats = std::max (0.0, *ppq);
        }
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    // destinazioni "qualsiasi controllo" (dalla kDestGen0) usate da MOTION, matrice, Pressure o Slide
    int gen[kNumGenDests]; int ng = 0; bool perChunk = false;
    {
        bool used[kNumGenDests] = {};
        auto mark = [&used, &perChunk] (float dv) { const int dst = (int) std::lround (dv); if (dst >= crucible::kDestEchoMix && dst <= crucible::kDestShift) perChunk = true; const int k = dst - crucible::kDestGen0; if (k >= 0 && k < kNumGenDests) used[k] = true; };
        for (pid::Id d : { pid::m1Dest, pid::m2Dest, pid::m3Dest, pid::pressDest, pid::slideDest }) mark (vals[(size_t) d]);
        for (int k = 0; k < crucible::kNumMatrix; ++k) mark (vals[(size_t) ((int) pid::mx1Dest + 3 * k)]);
        for (int k = 0; k < kNumGenDests; ++k) if (used[k]) gen[ng++] = k;
        perChunk = perChunk || ng > 0;   // anche ECHO/REVERB/SQUASH/SHIFT: prima cambiavano una volta per blocco dell'host, a scatti
    }
    // con destinazioni di quel tipo si va a tratti di 32 campioni: prima di ogni tratto i controlli mossi si ricalcolano
    // (valore 0..1 del controllo + modulazione), e gli effetti lavorano tratto per tratto. Senza, tutto resta come prima.
    const double bpmNow = currentBpm.load (std::memory_order_relaxed);
    auto modValues = [&] (Values& v2)
    {
        for (int q = 0; q < ng; ++q)
        {
            const int k = gen[q]; const double m = engine.genMod (k); if (m == 0.0) continue;
            auto* r = params[(size_t) kGenDestIds[k]];
            v2[(size_t) kGenDestIds[k]] = r->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, r->convertTo0to1 (vals[(size_t) kGenDestIds[k]]) + (float) m));
        }
    };
    auto fxFor = [&] (const Values& v2)
    {
        auto f = buildFx (v2); f.bpm = bpmNow;
        f.ecMix = juce::jlimit (0.0, 1.0, f.ecMix + engine.fxMod (0)); f.rvMix = juce::jlimit (0.0, 1.0, f.rvMix + engine.fxMod (1));
        f.sqAmt = juce::jlimit (0.0, 1.0, f.sqAmt + engine.fxMod (2)); f.shHz += 500.0 * engine.fxMod (3); f.rsHz = engine.leadHz();
        return f;
    };
    auto renderSeg = [&] (int a, int b)
    {
        if (! perChunk) { engine.render (L + a, R + a, b - a); return; }
        for (int x = a; x < b; )
        {
            const int c = juce::jmin (32, b - x);
            Values v2 = vals; modValues (v2);
            if (ng > 0) engine.setParams (buildParams (v2));
            engine.render (L + x, R + x, c);
            fx.setParams (fxFor (v2));
            const double hb = hostBeats < 0 ? -1.0 : hostBeats + x / getSampleRate() * bpmNow / 60.0;
            fx.process (L + x, R + x, c, hb);
            x += c;
        }
    };
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { renderSeg (pos, at); pos = at; }
        const auto m = meta.getMessage();
        // MPE: il canale 1 e quello globale, gli altri portano l'espressione della singola nota
        const int ch = (mpeOn && m.getChannel() > 1) ? m.getChannel() : 0;
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), (double) m.getFloatVelocity(), ch);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.setPitchBend ((m.getPitchWheelValue() - 8192) / 8192.0, ch);
        else if (m.isChannelPressure()) engine.setPressure (m.getChannelPressureValue() / 127.0, ch);
        else if (m.isController() && m.getControllerNumber() == 74) engine.setSlide (m.getControllerValue() / 127.0, ch);
        else if (m.isController() && m.getControllerNumber() == 1) engine.setModWheel (m.getControllerValue() / 127.0);
        else if (m.isController() && m.getControllerNumber() == 64) engine.setSustain (m.getControllerValue() >= 64);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    if (pos < n) renderSeg (pos, n);
    midi.clear();
    if (! perChunk)
    {
        fx.setParams (fxFor (vals));
        fx.process (L, R, n, hostBeats);
    }
    {
        const float to = std::pow (10.0f, vals[(size_t) pid::vol] / 20.0f), from = volNow; volNow = to;
        if (from != 1.0f || to != 1.0f) for (int i = 0; i < n; ++i) { const float g = from + (to - from) * (float) (i + 1) / (float) n; L[i] *= g; R[i] *= g; }
    }
    for (int i = 0; i < n; ++i) { L[i] = crucible::Fx::safety (L[i]); R[i] = crucible::Fx::safety (R[i]); }
    int w = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) { scope[(size_t) w].store (0.5f * (L[i] + R[i]), std::memory_order_relaxed); w = (w + 1) & (kScope - 1); }
    scopePos.store (w, std::memory_order_release);
    for (int k = 0; k < 3; ++k) for (int j = 0; j < 16; ++j) leadVar[k][j].store ((float) engine.leadVariation (k, j), std::memory_order_relaxed);
    leadVarOk.store (engine.leadVariationOk(), std::memory_order_relaxed);
    voiceCount.store (engine.activeVoices(), std::memory_order_relaxed); strandCount.store (engine.activeStrands(), std::memory_order_relaxed);
}

juce::AudioProcessorEditor* CrucibleProcessor::createEditor()
{
   #if CRUCIBLE_NO_WEBVIEW
    return new juce::GenericAudioProcessorEditor (*this);
   #else
    return new WebEditor (*this);
   #endif
}

// ---------------- MOTION disegnati ----------------
void CrucibleProcessor::setMotionData (int slot, const MotionData& d)
{
    if (slot < 0 || slot > 2) return;
    mdKind[slot].store (juce::jlimit (0, 2, d.kind)); mdN[slot].store (juce::jlimit (1, 16, d.n));
    mdNp[slot].store (juce::jlimit (0, (int) crucible::kMaxPoints, d.np));
    for (int k = 0; k < crucible::kMaxPoints; ++k) { mdPx[slot][k].store (juce::jlimit (0.0f, 1.0f, d.px[k])); mdPy[slot][k].store (juce::jlimit (-1.0f, 1.0f, d.py[k])); mdPc[slot][k].store (juce::jlimit (-1.0f, 1.0f, d.pc[k])); }
    for (int k = 0; k < 16; ++k) { mdSteps[slot][k].store (juce::jlimit (-1.0f, 1.0f, d.steps[k])); mdSlide[slot][k].store (juce::jlimit (0.0f, 1.0f, d.slide[k])); }
    for (int k = 0; k < 8; ++k) mdPts[slot][k].store (juce::jlimit (-1.0f, 1.0f, d.pts[k]));
}

MotionData CrucibleProcessor::getMotionData (int slot) const
{
    MotionData d; if (slot < 0 || slot > 2) return d;
    d.kind = mdKind[slot].load(); d.n = mdN[slot].load();
    for (int k = 0; k < 16; ++k) { d.steps[k] = mdSteps[slot][k].load(); d.slide[k] = mdSlide[slot][k].load(); }
    for (int k = 0; k < 8; ++k) d.pts[k] = mdPts[slot][k].load();
    d.np = mdNp[slot].load();
    for (int k = 0; k < crucible::kMaxPoints; ++k) { d.px[k] = mdPx[slot][k].load(); d.py[k] = mdPy[slot][k].load(); d.pc[k] = mdPc[slot][k].load(); }
    return d;
}

// ---------------- stato ----------------
std::unique_ptr<juce::XmlElement> CrucibleProcessor::stateXml()
{
    auto state = apvts.copyState();
    for (int s = 0; s < 3; ++s)
    {
        const auto d = getMotionData (s); juce::String txt;
        txt << d.kind << " " << d.n;
        for (float x : d.steps) txt << " " << x;
        for (float x : d.slide) txt << " " << x;
        for (float x : d.pts) txt << " " << x;
        txt << " " << d.np;   // dal 0.6: punti liberi dopo i 42 valori vecchi
        for (int k = 0; k < crucible::kMaxPoints; ++k) txt << " " << d.px[k] << " " << d.py[k] << " " << d.pc[k];
        state.setProperty ("motion" + juce::String (s + 1), txt, nullptr);
    }
    { juce::String o; for (int i = 0; i < crucible::kNumFx; ++i) o << fxOrder[i].load() << " "; state.setProperty ("fxOrder", o.trim(), nullptr); }
    return state.createXml();
}

void CrucibleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = stateXml())
    {
        // solo nel progetto: le scelte della pagina e il nome del preset scelto, per ritrovarli quando si riapre
        const auto u = getUiState(); if (u.isNotEmpty()) xml->setAttribute ("ui", u);
        const int cp = currentPreset.load();
        if (cp >= 0 && cp < (int) presets.size()) { xml->setAttribute ("presetName", presets[(size_t) cp].name); xml->setAttribute ("presetUser", presets[(size_t) cp].user ? 1 : 0); }
        copyXmlToBinary (*xml, destData);
    }
}

void CrucibleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        restoreFromXml (*xml);
        if (xml->hasAttribute ("ui")) setUiState (xml->getStringAttribute ("ui"));
        int found = -1;
        if (xml->hasAttribute ("presetName"))
        {
            const auto nm = xml->getStringAttribute ("presetName"); const bool user = xml->getIntAttribute ("presetUser") != 0;
            for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].name == nm && presets[(size_t) i].user == user) { found = i; break; }
        }
        currentPreset.store (found);
    }
}

void CrucibleProcessor::restoreFromXml (const juce::XmlElement& xmlRef)
{
    const auto* xml = &xmlRef;
    if (! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    for (int s = 0; s < 3; ++s)
    {
        juce::StringArray tok; tok.addTokens (state.getProperty ("motion" + juce::String (s + 1), "").toString(), " ", "");
        if (tok.size() < 42) continue;
        MotionData d; d.kind = tok[0].getIntValue(); d.n = tok[1].getIntValue();
        for (int k = 0; k < 16; ++k) { d.steps[k] = tok[2 + k].getFloatValue(); d.slide[k] = tok[18 + k].getFloatValue(); }
        for (int k = 0; k < 8; ++k) d.pts[k] = tok[34 + k].getFloatValue();
        if (tok.size() >= 43 + 3 * crucible::kMaxPoints)
        {
            d.np = tok[42].getIntValue();
            for (int k = 0; k < crucible::kMaxPoints; ++k) { d.px[k] = tok[43 + 3 * k].getFloatValue(); d.py[k] = tok[44 + 3 * k].getFloatValue(); d.pc[k] = tok[45 + 3 * k].getFloatValue(); }
        }
        setMotionData (s, d);
    }
    {
        juce::StringArray tok; tok.addTokens (state.getProperty ("fxOrder", "").toString(), " ", "");
        if (tok.size() == crucible::kNumFx) { int o[crucible::kNumFx]; for (int i = 0; i < crucible::kNumFx; ++i) o[i] = tok[i].getIntValue(); setFxOrder (o); }
    }
    // una destinazione che non c'e piu (quelle di KICK LOCK, tolto nella 0.9.13) diventa Off, non quella vicina
    for (auto ch : state)
        if (ch.getProperty ("id").toString().endsWith ("Dest") && (int) std::lround ((double) ch.getProperty ("value", 0.0)) >= crucible::kDestGen0 + kNumGenDests) ch.setProperty ("value", 0.0f, nullptr);
    apvts.replaceState (state);
    motionVersion.fetch_add (1);
}

// ---------------- SEED ----------------
void CrucibleProcessor::requestMutate()
{
    if (seedBusy.exchange (true)) return;
    pendingCategory.store (kMutate);
    seedThread->notify();
}

void CrucibleProcessor::requestSeed (int category)
{
    if (seedBusy.exchange (true)) return;
    pendingCategory.store (juce::jlimit (0, (int) seed::kNumCategories - 1, category));
    seedThread->notify();
}

std::vector<float> CrucibleProcessor::normalised (const Values& v) const
{
    std::vector<float> out ((size_t) pid::count);
    for (int i = 0; i < pid::count; ++i) out[(size_t) i] = params[(size_t) i] != nullptr ? params[(size_t) i]->convertTo0to1 (v[(size_t) i]) : 0.0f;
    out[(size_t) pid::out] = 0; out[(size_t) pid::bendRange] = 0; out[(size_t) pid::mpe] = 0; out[(size_t) pid::quality] = 0;   // non fanno parte del suono
    for (int i = (int) pid::sqOn; i < pid::count; ++i) out[(size_t) i] = 0;
    for (int i = (int) pid::mx1Src; i <= (int) pid::mx8Amt; ++i) out[(size_t) i] = 0;   // la matrice non fa parte dei gusti                        // gli effetti restano fuori dai gusti
    return out;
}

void CrucibleProcessor::applyValues (const Values& v)
{
    for (int i = 0; i < pid::count; ++i)
    {
        if (i == pid::out || i == pid::bendRange || i == pid::mpe || i == pid::quality || i == pid::pressDest || i == pid::pressAmt || i == pid::slideDest || i == pid::slideAmt || (i >= (int) pid::mx1Src && i <= (int) pid::mx8Amt)) continue;   // SEED non tocca volume, espressione e matrice (dal 0.9.4 cambia anche gli effetti)
        auto* r = params[(size_t) i]; if (r == nullptr) continue;
        const float nv = r->convertTo0to1 (v[(size_t) i]);
        if (std::abs (nv - r->getValue()) > 1.0e-6f) { r->beginChangeGesture(); r->setValueNotifyingHost (nv); r->endChangeGesture(); }
    }
}

CrucibleProcessor::Values CrucibleProcessor::generate (int cat, juce::Random& rng) const
{
    Values v;
    for (int i = 0; i < pid::count; ++i) v[(size_t) i] = params[(size_t) i]->convertFrom0to1 (params[(size_t) i]->getDefaultValue());
    auto U = [&v, &rng] (pid::Id id, double lo, double hi) { v[(size_t) id] = (float) (lo + (hi - lo) * rng.nextDouble()); };
    auto LG = [&v, &rng] (pid::Id id, double lo, double hi) { v[(size_t) id] = (float) std::exp (std::log (lo) + (std::log (hi) - std::log (lo)) * rng.nextDouble()); };
    auto PK = [&v, &rng] (pid::Id id, std::initializer_list<double> items) { v[(size_t) id] = (float) *(items.begin() + rng.nextInt ((int) items.size())); };
    auto S = [&v] (pid::Id id, double x) { v[(size_t) id] = (float) x; };
    using namespace pid;
    const bool screech = cat == seed::kScreech, lead = cat == seed::kLead;
    if (screech || lead || cat == seed::kFx)
    {
        U (heat, screech ? 0.4 : 0.35, screech ? 0.85 : 0.7); PK (waveA, { 0, 1, 2, 2 }); PK (waveB, { 0, 0, 2 }); PK (ratioB, { 0.5, 1, 2, 3, 4, 5, 7 });
        U (levelA, 0.6, 0.9); U (levelB, 0, 0.5); U (xA, 0, 0.8); U (yA, 0, 0.7); U (xB, 0, 0.5); U (fbA, 0, 0.5); U (fmBA, 0.5, 2.0);
        PK (forgeType, { 0, 0, 1, 4, 7, 8 }); U (forgeSend, 0.3, 0.7); U (forgeDrive, 1.5, 2.8); U (forgeParam, 0, 0.8); U (forgeToA, 0, 0.7); U (forgeLevel, 0.2, 0.7);
        PK (fTypeA, { 0, 2, 3, 6, 8, 10, 10 }); PK (fPosA, { 0, 0, 1 }); LG (fCutA, 300, 3000); U (fResA, 0.3, 0.9); U (fMixA, 0.4, 1.0); S (fKeyA, 0.3);
        PK (driveType, { 0, 1, 2, 3, 4, 6, 8 }); U (drive, 1.0, 3.0); U (driveMix, 0.4, 1.0); U (driveParam, 0, 1); U (core, lead ? 0.2 : 0.0, 0.5);
        PK (unison, { 1, 2, 3, 4 }); U (detune, 6, 18); U (bite, 0, 0.6); S (dec, lead ? 0.5 : 0.3); S (sus, 0.75); S (rel, lead ? 0.08 : 0.05);
        if (screech) { PK (pEnvAmt, { -19, -16, -14, -12, -12, 12, 16 }); LG (pEnvTime, 0.12, 0.5); U (pEnvCurve, 0.45, 0.8); }   // lo screech ha sempre un inviluppo sul pitch
        PK (m1Dest, { 3, 3, 3, 5, 9, 4 });
        if ((int) v[(size_t) m1Dest] == 3) { PK (m1Form, { 0, 1, 1, 2, 4 }); if ((int) v[(size_t) m1Form] == 0) PK (ratioB, { 1, 2, 4 }); U (m1Depth, 0.5, 1.0); PK (m1Rate, { 1, 1, 2 }); }
        else { PK (m1Form, { 2, 4, 5 }); U (m1Depth, 0.4, 1.0); PK (m1Rate, { 2, 3, 5 }); }
        U (m1Var, 0, 0.5);
        if (cat == seed::kFx)
        {
            U (temper, 0.3, 1.0); PK (fTypeA, { 6, 7, 8, 9, 10 }); PK (m2Dest, { 1 }); PK (m2Form, { 2, 3, 5 }); U (m2Depth, -1.0, 1.0); PK (m2Rate, { 5, 6, 7 }); U (m2Accel, 0, 3);
            PK (unison, { 3, 4, 5 }); U (horde, 0.3, 1.0); U (forgeFeedback, 0, 0.6); S (att, 0.05); S (rel, 0.4);
        }
    }
    else if (cat == seed::kDrums)   // un colpo: cassa, rullante, charleston, clap, percussione metallica o zap
    {
        const int t = rng.nextInt (8);
        S (forgeSend, 0); S (forgeLevel, 0); S (forgeToA, 0); S (levelB, 0); S (fmBA, 0); S (fbA, 0); S (unison, 1); S (sub, 0); S (core, 0); S (waveA, 0);
        S (att, 0.001); S (sus, 0); S (rel, 0.04); U (heat, 0.2, 0.6);
        if (t <= 1)      { S (ratioA, 0.5); S (levelA, 1); U (pEnvAmt, 28, 46); LG (pEnvTime, 0.05, 0.2); U (pEnvCurve, 0.7, 0.95); U (dec, 0.2, 0.9); PK (driveType, { 0, 1, 2, 3 }); U (drive, 1.0, 2.8); S (driveMix, 1); U (bite, 0, 0.7); U (sub, 0, 0.5); U (noise, 0, 0.12); S (noiseDec, 0.02); }
        else if (t == 2) { S (ratioA, 1); U (levelA, 0.3, 0.8); U (pEnvAmt, 6, 14); S (pEnvTime, 0.05); U (noise, 0.6, 1.0); LG (noiseDec, 0.08, 0.25); U (dec, 0.2, 0.35); S (fTypeB, 4); S (fPosB, 2); LG (fCutB, 150, 600); S (fResB, 0.2); U (drive, 1, 2); S (driveType, 2); S (driveMix, 0.7); U (bite, 0.2, 0.8); }
        else if (t == 3) { U (ratioA, 6, 12); U (levelA, 0, 0.2); U (fbA, 0.6, 1.0); S (noise, 1); LG (noiseDec, 0.02, 0.4); U (dec, 0.2, 0.6); S (fTypeB, 4); S (fPosB, 2); LG (fCutB, 5000, 9000); U (fResB, 0.2, 0.4); U (bite, 0.2, 0.6); }
        else if (t == 4) { S (levelA, 0); S (noise, 1); LG (noiseDec, 0.1, 0.25); S (dec, 0.3); S (fTypeA, 3); S (fPosA, 2); LG (fCutA, 900, 2000); U (fResA, 0.3, 0.6); S (driveType, 2); U (drive, 1.8, 2.8); S (driveMix, 1); S (bite, 0.6); }
        else if (t <= 6) { U (ratioA, 1, 4); S (levelA, 1); U (levelB, 0.5, 0.8); PK (ratioB, { 2.41, 3.17, 5.43, 7.83, 11.2 }); U (fmBA, 1, 4); LG (fmDecay, 0.02, 0.3); LG (dec, 0.05, 0.6); U (bite, 0, 1); PK (pEnvAmt, { 0, 0, 7, 12 }); S (pEnvTime, 0.03); U (noise, 0, 0.4); S (noiseDec, 0.03); }
        else             { S (levelA, 1); U (pEnvAmt, 30, 48); LG (pEnvTime, 0.05, 0.15); S (pEnvCurve, 0.9); U (dec, 0.08, 0.2); U (levelB, 0.3, 0.6); PK (ratioB, { 1, 2, 3 }); U (fmBA, 1, 3); S (fmDecay, 0.06); S (driveType, 1); U (drive, 1.5, 2.5); S (driveMix, 1); }
    }
    else if (cat == seed::kSequence)   // tieni una nota: MOTION a sedicesimi sul filtro e/o sul timbro, piu un movimento lento
    {
        U (heat, 0.3, 0.7); PK (waveA, { 0, 1, 2 }); PK (ratioB, { 1, 2, 3, 4 }); U (levelA, 0.6, 0.9); U (levelB, 0, 0.4); U (fmBA, 0.5, 2.0); U (fbA, 0, 0.4); U (xA, 0, 0.6);
        PK (forgeType, { 0, 1, 4, 7 }); U (forgeSend, 0.2, 0.6); U (forgeDrive, 1.5, 2.5); U (forgeLevel, 0.2, 0.6); U (forgeToA, 0, 0.5);
        PK (fTypeA, { 1, 2, 2, 10 }); PK (fPosA, { 0, 2 }); LG (fCutA, 400, 2500); U (fResA, 0.3, 0.85); S (fMixA, 1); S (fKeyA, 0.4);
        PK (driveType, { 0, 2, 3, 6 }); U (drive, 1.0, 2.5); U (driveMix, 0.4, 1.0); PK (unison, { 1, 1, 2, 3 }); U (detune, 6, 14); S (dec, 0.5); S (sus, 0.8); S (rel, 0.08);
        const int k = rng.nextInt (4);   // 0-1 filtro, 2 timbro, 3 entrambi
        if (k != 2) { PK (m1Form, { 12, 11, 11 }); S (m1Dest, 9); v[(size_t) m1Depth] = (float) ((rng.nextBool() ? -1 : 1) * (0.5 + 0.4 * rng.nextDouble())); PK (m1Rate, { 1, 1, 2 }); S (m1Retrig, 1); U (m1Shape, 0.3, 0.7); }
        if (k >= 2) { PK (m2Form, { 0, 13, 1 }); PK (m2Dest, { 3, 4 }); U (m2Depth, 0.5, 1.0); S (m2Rate, 1); S (m2Retrig, 0); }
        if (k == 2) { S (m1Form, 12); S (m1Dest, 11); U (m1Depth, 0.3, 0.6); S (m1Rate, 1); }
        PK (m3Form, { 9, 10, 8 }); PK (m3Dest, { 11, 9, 5 }); U (m3Depth, 0.2, 0.4); PK (m3Rate, { 5, 6 });
    }
    else if (cat == seed::kBass)
    {
        U (heat, 0.3, 0.75); PK (waveA, { 0, 1 }); PK (ratioB, { 0.5, 1, 2 }); U (fmBA, 0.3, 1.5); U (fbA, 0, 0.5); S (levelB, 0);
        PK (ratioC, { 1, 2 }); U (amtC, 0, 0.8); U (forgeSend, 0.3, 0.7); U (forgeDrive, 1.5, 2.6); U (forgeToA, 0, 0.5); U (forgeLevel, 0.2, 0.6); U (forgeParam, 0, 0.5);
        PK (fTypeA, { 2, 2, 1, 6 }); S (fPosA, 0); LG (fCutA, 150, 800); U (fResA, 0.3, 0.85); U (fEnvA, 1, 4); U (fDecayA, 0.04, 0.15); S (fKeyA, 0.5); S (fDriveA, 1.4);
        PK (driveType, { 0, 2, 3, 4, 6 }); U (drive, 1.2, 2.8); U (driveMix, 0.5, 1.0); U (driveParam, 0, 1); U (core, 0.3, 0.9); U (sub, 0.3, 0.6); S (unison, 1);
        U (fmDecay, 0.04, 0.12); U (dec, 0.08, 0.2); U (sus, 0.2, 0.5); S (rel, 0.03);
    }
    else if (cat == seed::kPad)
    {
        U (heat, 0.1, 0.5); PK (waveA, { 0, 2 }); PK (waveB, { 0, 2 }); U (xA, 0, 0.5); U (yA, 0, 0.4); PK (ratioB, { 1, 2, 3 }); U (fmBA, 0.3, 1.2); U (fbA, 0, 0.3);
        U (amtC, 0, 0.5); U (forgeSend, 0.2, 0.4); U (forgeLevel, 0.1, 0.3); U (forgeToA, 0, 0.3); PK (fTypeA, { 1, 2 }); LG (fCutA, 400, 2500); U (fResA, 0.2, 0.5); S (fKeyA, 0.3);
        U (drive, 0.5, 1.5); U (driveMix, 0.3, 0.7); U (core, 0.2, 0.5); PK (unison, { 4, 5 }); U (detune, 12, 25); U (width, 0.8, 1.0); U (temper, 0, 0.3);
        U (att, 0.3, 1.2); S (dec, 2.0); S (sus, 0.9); U (rel, 0.8, 2.0); PK (m1Dest, { 11, 9, 5 }); PK (m1Form, { 2, 4 }); PK (m1Rate, { 6, 7 }); U (m1Depth, 0.2, 0.5);
    }
    else // pluck
    {
        U (heat, 0.0, 0.3); PK (ratioB, { 1, 2, 3, 4, 7 }); U (fmBA, 2.0, 5.0); S (fbA, 0); U (fmDecay, 0.1, 0.3); PK (ratioC, { 3, 7, 14 }); U (amtC, 0, 1.5);
        S (forgeSend, 0); S (forgeLevel, 0); S (forgeToA, 0); U (drive, 0, 0.8); PK (fTypeB, { 0, 2 }); S (fPosB, 2); LG (fCutB, 1500, 5000); U (fEnvB, 0, 2); U (fResB, 0.2, 0.4);
        S (att, 0.001); U (dec, 0.3, 0.6); S (sus, 0); S (rel, 0.3); PK (unison, { 1, 2 }); S (detune, 5);
    }
    // restano come sono: volume, bend ed espressione
    const auto cur = currentValues();
    for (pid::Id keep : { out, bendRange, mpe, pressDest, pressAmt, slideDest, slideAmt, quality }) v[(size_t) keep] = cur[(size_t) keep];
    for (int i = (int) mx1Src; i <= (int) mx8Amt; ++i) v[(size_t) i] = cur[(size_t) i];   // la matrice resta: sono le tue mappature (mod wheel, pressione...)
    // EFFETTI: anche loro nuovi a ogni SEED (chiesto da Matteo, 15 dic). Probabilita' per tipo di suono:
    // ordine: Screech Lead Bass Pad Pluck FX Drums Sequence. MONO e GLIDE restano come li hai messi (sono un modo di suonare).
    for (int i = (int) sqOn; i < count; ++i) v[(size_t) i] = params[(size_t) i]->convertFrom0to1 (params[(size_t) i]->getDefaultValue());
    for (pid::Id keep : { quality, mono, glide }) v[(size_t) keep] = cur[(size_t) keep];
    {
        const int c = juce::jlimit (0, (int) seed::kNumCategories - 1, cat);
        auto chance = [&] (std::initializer_list<double> pr) { return rng.nextDouble() < *(pr.begin() + c); };
        if (chance ({ .8, .9, 0, 1, .9, 1, .3, .6 }))   // riverbero: quasi sempre su lead, pluck, pad, FX; mai sul basso
        {
            S (rvOn, 1); PK (rvType, { 0, 1, 2, 3, 4, 5, 6 }); U (rvSize, .3, .9); U (rvDecay, .3, .8); U (rvTone, .3, .8); LG (rvLowCut, 150, 400);
            if (c == seed::kPad || c == seed::kFx) U (rvMix, .3, .5); else if (c == seed::kDrums) { U (rvMix, .08, .18); U (rvSize, .15, .4); U (rvDecay, .15, .4); } else U (rvMix, .12, .3);
            if (rng.nextDouble() < .5) { U (rvDuck, .3, .8); U (rvDuckRel, .15, .5); }
        }
        if (chance ({ .5, .75, 0, .4, .8, .7, .1, .6 }))   // delay: spesso su lead, pluck, FX; mai sul basso
        {
            S (ecOn, 1); PK (ecRate, { 1, 2, 3 }); U (ecMix, .15, .35); U (ecFeedback, .3, .6); U (ecBurn, 0, .5); U (ecTone, .3, .8); PK (ecPing, { 0, 1 });
            if (rng.nextDouble() < .6) { U (ecDuck, .4, .8); U (ecDuckRel, .1, .4); }
        }
        if (chance ({ .25, .25, .5, .15, .2, .25, .4, .25 })) { S (sqOn, 1); U (sqAmt, .3, .7); U (sqSpeed, .3, .7); U (sqBright, -.3, .3); }
        if (chance ({ .25, .15, 0, .15, .1, .4, .1, .15 })) { S (shOn, 1); v[(size_t) shHz] = (float) ((rng.nextBool() ? -1 : 1) * std::exp (std::log (30.0) + rng.nextDouble() * (std::log (400.0) - std::log (30.0)))); U (shMix, .3, .6); U (shSpread, 0, 1); }
        if (chance ({ .08, .08, .1, .05, .05, .2, .1, .5 })) { S (chOn, 1); PK (chPattern, { 0xB6DB, 0xEEEE, 0xAAAA, 0xDB6D, 0xEFEF, 0x5555, 0xD6B5 }); S (chRate, 1); U (chDepth, .7, 1); U (chSmooth, .05, .3); }
        if (chance ({ .2, .4, 0, .5, .3, .3, .1, .4 })) { S (wdOn, 1); U (wdAmt, .3, .8); U (wdRate, .2, .6); }
        if (chance ({ .15, .1, 0, .2, .2, .3, .3, .15 })) { S (rsOn, 1); PK (rsMat, { 0, 1, 2, 3 }); PK (rsTune, { 0, 0, 7, 12, -12 }); U (rsDecay, .3, .7); U (rsBright, .3, .8); U (rsMix, .2, .45); }
        if (chance ({ .25, .2, .5, .05, .1, .25, .5, .25 })) { S (clOn, 1); U (clDrive, 3, 8); U (clHard, .2, .6); S (vol, -6); }
    }
    return v;
}

// ---------------- preset ----------------
juce::File CrucibleProcessor::userPresetFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("INFEED").getChildFile ("CRUCIBLE").getChildFile ("Presets");
}

void CrucibleProcessor::loadFactoryPresets()
{
    juce::StringArray lines; lines.addLines (juce::String::fromUTF8 (BinaryData::factory_txt, BinaryData::factory_txtSize));
    Values defaults; for (int i = 0; i < pid::count; ++i) defaults[(size_t) i] = params[(size_t) i]->convertFrom0to1 (params[(size_t) i]->getDefaultValue());
    for (auto& line : lines)
    {
        juce::StringArray part; part.addTokens (line, "|", "");
        if (part.size() < 3) continue;
        Preset p; p.category = part[0].trim(); p.name = part[1].trim(); p.values = defaults;
        juce::StringArray kv; kv.addTokens (part[2], " ", "");
        for (auto& t : kv)
        {
            const auto id = t.upToFirstOccurrenceOf ("=", false, false);
            if (id == "fxo") { const auto d = t.fromFirstOccurrenceOf ("=", false, false); if (d.length() == crucible::kNumFx) for (int i = 0; i < crucible::kNumFx; ++i) p.order[(size_t) i] = juce::jlimit (0, (int) crucible::kNumFx - 1, (int) (d[i] - '0')); continue; }
            for (int i = 0; i < pid::count; ++i) if (id == pid::names[i]) { p.values[(size_t) i] = t.fromFirstOccurrenceOf ("=", false, false).getFloatValue(); break; }
        }
        presets.push_back (std::move (p));
    }
}

// categoria di un preset tuo: una di quelle di fabbrica, altrimenti USER
juce::String CrucibleProcessor::validCategory (const juce::String& c)
{
    static const juce::StringArray ok { "SCREECH", "LEAD", "ACID", "BASS", "STAB", "PLUCK", "PAD", "SEQUENCE", "FX", "DRUMS" };
    return ok.contains (c) ? c : juce::String ("USER");
}

void CrucibleProcessor::scanUserPresets()
{
    presets.erase (std::remove_if (presets.begin(), presets.end(), [] (const Preset& p) { return p.user; }), presets.end());
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.crucible");
    files.sort();
    for (auto& f : files) { Preset p; p.user = true; p.category = "USER"; p.name = f.getFileNameWithoutExtension(); p.file = f; if (auto x = juce::parseXML (f)) p.category = validCategory (x->getStringAttribute ("category")); presets.push_back (std::move (p)); }
    presetVersion.fetch_add (1);
}

void CrucibleProcessor::loadPreset (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    const auto& p = presets[(size_t) index];
    if (p.user)
    {
        if (auto xml = juce::parseXML (p.file))
        {
            // come per i preset di fabbrica: qualita, MPE e bend range sono scelte di lavoro, non del suono
            float keep[3]; const pid::Id ids[3] = { pid::quality, pid::mpe, pid::bendRange };
            for (int k = 0; k < 3; ++k) keep[k] = params[(size_t) ids[k]]->getValue();
            restoreFromXml (*xml);
            for (int k = 0; k < 3; ++k) params[(size_t) ids[k]]->setValueNotifyingHost (keep[k]);
        }
    }
    else
    {
        for (int i = 0; i < pid::count; ++i)
        {
            if (i == pid::quality || i == pid::mpe || i == pid::bendRange) continue;   // scelte di lavoro, non del suono
            auto* r = params[(size_t) i];
            const float nv = r->convertTo0to1 (p.values[(size_t) i]);
            if (std::abs (nv - r->getValue()) > 1.0e-6f) { r->beginChangeGesture(); r->setValueNotifyingHost (nv); r->endChangeGesture(); }
        }
        setFxOrder (p.order.data());
    }
    currentPreset.store (index);
}

bool CrucibleProcessor::saveUserPreset (const juce::String& name, const juce::String& category)
{
    const auto clean = juce::File::createLegalFileName (name.trim()).substring (0, 40);
    if (clean.isEmpty()) return false;
    auto xml = stateXml(); if (xml == nullptr) return false;
    { const int old = findUserPreset (clean); xml->setAttribute ("category", validCategory (category.isEmpty() && old >= 0 ? presets[(size_t) old].category : category)); }   // risalvando con lo stesso nome la categoria resta
    const auto folder = userPresetFolder(); folder.createDirectory();
    const auto file = folder.getChildFile (clean + ".crucible");
    if (! file.replaceWithText (xml->toString())) return false;
    scanUserPresets();
    for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].user && presets[(size_t) i].name == clean) currentPreset.store (i);
    return true;
}

int CrucibleProcessor::findUserPreset (const juce::String& name) const
{
    for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].user && presets[(size_t) i].name == name) return i;
    return -1;
}

bool CrucibleProcessor::editUserPreset (int index, const juce::String& name, const juce::String& category)
{
    if (index < 0 || index >= (int) presets.size() || ! presets[(size_t) index].user) return false;
    const auto old = presets[(size_t) index];   // copia: l'elenco si rifa piu sotto
    const auto clean = juce::File::createLegalFileName (name.trim()).substring (0, 40);
    const auto to = old.file.getSiblingFile (clean + ".crucible");
    if (clean.isEmpty()) return false;
    // nome gia usato da un altro preset: non si sovrascrive (cambiare solo maiuscole e minuscole va bene)
    if (to.existsAsFile() && ! clean.equalsIgnoreCase (old.name)) return false;
    const auto cat = validCategory (category);
    if (cat != old.category)
    {
        auto xml = juce::parseXML (old.file); if (xml == nullptr) return false;
        xml->setAttribute ("category", cat);
        if (! old.file.replaceWithText (xml->toString())) return false;
    }
    if (clean != old.name && ! old.file.moveFileTo (to)) return false;
    const int cur = currentPreset.load(); const bool wasCur = cur == index;
    const juce::String curName = cur >= 0 && cur < (int) presets.size() && presets[(size_t) cur].user ? presets[(size_t) cur].name : juce::String();
    scanUserPresets();
    if (wasCur) currentPreset.store (findUserPreset (clean)); else if (curName.isNotEmpty()) currentPreset.store (findUserPreset (curName));
    return true;
}

bool CrucibleProcessor::deleteUserPreset (int index)
{
    if (index < 0 || index >= (int) presets.size() || ! presets[(size_t) index].user) return false;
    if (! presets[(size_t) index].file.moveToTrash()) return false;   // nel cestino, non cancellato: si puo riprendere
    const int cur = currentPreset.load(); const bool wasCur = cur == index;
    const juce::String curName = cur >= 0 && cur < (int) presets.size() && presets[(size_t) cur].user ? presets[(size_t) cur].name : juce::String();
    scanUserPresets();
    if (wasCur) currentPreset.store (-1); else if (curName.isNotEmpty()) currentPreset.store (findUserPreset (curName));   // il suono resta com'e
    return true;
}

// ---------------- gusti ----------------
juce::File CrucibleProcessor::tasteFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("INFEED").getChildFile ("CRUCIBLE").getChildFile ("taste.json");
}

void CrucibleProcessor::loadTaste()
{
    const auto parsed = juce::JSON::parse (tasteFile());
    auto read = [&parsed, this] (const char* key, std::vector<std::vector<float>>& dst)
    {
        if (auto* arr = parsed.getProperty (key, juce::var()).getArray())
            for (auto& item : *arr)
                if (auto* vec = item.getArray())
                {
                    // i valori sono salvati con l'elenco dei nomi ("ids"): un controllo nuovo prende il suo valore di base, i gusti restano
                    std::vector<float> one ((size_t) pid::count);
                    for (int i = 0; i < pid::count; ++i) one[(size_t) i] = params[(size_t) i]->getDefaultValue();
                    juce::StringArray names;
                    if (auto* ids = parsed.getProperty ("ids", juce::var()).getArray()) for (auto& n : *ids) names.add (n.toString());
                    else
                    {   // file vecchi senza nomi: l'elenco di allora si ricava togliendo i controlli aggiunti dopo
                        for (int i = 0; i < pid::count; ++i) if (i < pid::mono) names.add (pid::names[i]);
                        { int at = names.indexOf ("quality"); for (auto* a : { "klOn", "klDepth", "klRel", "klLows", "klSrc", "klSens" }) names.insert (at++, a); }   // KICK LOCK allora c'era
                        static const char* added[3][2] = { { "lvlLock", "lvlLock" }, { "klSrc", "klSens" }, { "noise", "noiseDec" } };
                        for (int g = 0; g < 3 && names.size() > vec->size(); ++g) for (auto* a : added[g]) names.removeString (a);
                    }
                    if (names.size() != vec->size()) continue;
                    for (int k = 0; k < vec->size(); ++k)
                        for (int i = 0; i < pid::count; ++i) if (names[k] == pid::names[i]) { one[(size_t) i] = (float) (double) vec->getReference (k); break; }
                    dst.push_back (std::move (one));
                }
    };
    const juce::ScopedLock sl (tasteLock);
    likes.clear(); dislikes.clear();
    read ("likes", likes); read ("dislikes", dislikes);
    tasteLikes.store ((int) likes.size()); tasteDislikes.store ((int) dislikes.size());
}

void CrucibleProcessor::saveTaste()
{
    auto* o = new juce::DynamicObject();
    auto write = [o] (const char* key, const std::vector<std::vector<float>>& src)
    {
        juce::Array<juce::var> arr;
        for (auto& one : src) { juce::Array<juce::var> vec; for (float x : one) vec.add (std::round (x * 1000.0f) / 1000.0); arr.add (vec); }
        o->setProperty (key, arr);
    };
    { juce::Array<juce::var> ids; for (int i = 0; i < pid::count; ++i) ids.add (juce::String (pid::names[i])); o->setProperty ("ids", ids); }
    { const juce::ScopedLock sl (tasteLock); write ("likes", likes); write ("dislikes", dislikes); }
    const auto file = tasteFile(); file.getParentDirectory().createDirectory();
    file.replaceWithText (juce::JSON::toString (juce::var (o), true));
}

void CrucibleProcessor::rateCurrent (bool like)
{
    const auto vec = normalised (currentValues());
    {
        const juce::ScopedLock sl (tasteLock);
        auto& dst = like ? likes : dislikes;
        dst.push_back (vec); if (dst.size() > 200) dst.erase (dst.begin());
        tasteLikes.store ((int) likes.size()); tasteDislikes.store ((int) dislikes.size());
    }
    saveTaste();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CrucibleProcessor(); }
