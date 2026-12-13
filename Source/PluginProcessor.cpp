#include "PluginProcessor.h"
#if ! CRUCIBLE_NO_WEBVIEW
 #include "WebEditor.h"
#endif

namespace pid
{
#define X(name) #name,
const char* const names[count] = { CRUCIBLE_PARAM_IDS(X) };
#undef X
}

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using API = juce::AudioParameterInt;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

static NR logRange (float lo, float hi, float centre)
{
    NR r (lo, hi); r.setSkewForCentre (centre); return r;
}

// forme pronte dei MOTION
static const double kEmo[16] = { 5.0, 5.25, 4.4, 4.65, 3.2, 2.87, 3.94, 3.94, 4.3, 1.91, 3.94, 3.94, 1.71, 2.87, 1.91, 1.91 }; // ottave, dallo screech di riferimento
static const double kEmoSlide[16] = { 0.1, 1.0, 0.1, 1.0, 0.3, 0.1, 0.1, 0.1, 0.1, 0.9, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1 };
static const double kOct[8] = { 0.0, 1.0, 0.58, 1.58, 1.0, 2.0, 0.58, 0.0 };
static const double kUp[8] = { 0.0, 0.03, 0.1, 0.2, 0.35, 0.55, 0.78, 1.0 };
static const double kGesture[8] = { 0.0, 0.9, 0.6, -0.3, 0.4, 1.0, 0.7, -0.8 };
static const double kBeats[8] = { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };

juce::AudioProcessorValueTreeState::ParameterLayout CrucibleProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const juce::StringArray waves { "Sine", "Saw", "XY" };
    const juce::StringArray dists { "Tube", "Fold", "Hard Clip", "Diode", "Rectify", "Lo-Fi", "Harmonic", "Bias", "Melt" };
    const juce::StringArray filts { "Off", "LP 12", "Ladder 24", "Band", "High", "Notch", "Comb +", "Comb -", "Phaser", "Ring", "Vox" };
    const juce::StringArray poss { "Pre", "Loop", "Post" };
    const juce::StringArray dests { "Off", "Pitch", "A Ratio", "B Ratio", "FM B > A", "A X", "A Y", "B X", "B Y", "Filter A Cutoff", "Filter B Cutoff", "HEAT", "Drive", "Forge Drive", "B Level" };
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
    f ("sub", "Sub Lock", NR (0.0f, 1.0f), 0.0f);
    f ("drift", "Drift", NR (0.0f, 1.0f), 0.3f);
    l.add (std::make_unique<API> (juce::ParameterID { "bendRange", 1 }, "Bend Range", 0, 24, 12));
    f ("out", "Output", NR (-24.0f, 6.0f), 0.0f);
    f ("horde", "HORDE", NR (0.0f, 1.0f), 0.0f);

    const juce::StringArray forms { "EMO steps", "Octave steps", "Rise", "Dive", "Gesture", "Siren", "Custom" };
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
    b ("frOn", "Freeze Hold", false); f ("frLen", "Freeze Length", NR (0.04f, 0.5f), 0.25f); f ("frLevel", "Freeze Level", unit, 0.8f);
    b ("clOn", "Clip On", false); f ("clDrive", "Clip Drive", NR (0.0f, 24.0f), 6.0f); f ("clHard", "Clip Hardness", unit, 0.3f); f ("clLink", "Clip Heat Link", unit, 0.0f);
    b ("klOn", "Kick Lock On", false); f ("klDepth", "Kick Lock Depth", unit, 0.8f); f ("klRel", "Kick Lock Release", logRange (0.03f, 0.6f, 0.15f), 0.15f); f ("klLows", "Kick Lock Lows Only", unit, 0.0f);
    c ("quality", "Quality", juce::StringArray { "Eco", "High" }, 1);   // Eco: meta sovracampionamento, circa meta CPU; in export si usa sempre High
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

            CrucibleProcessor::Values best {}; double bestScore = -1.0e9;
            static const int notes[seed::kNumCategories][3] = { { 66, -1, -1 }, { 66, -1, -1 }, { 33, -1, -1 }, { 57, 60, 64 }, { 69, -1, -1 }, { 57, -1, -1 } };
            const double sr = 48000.0; const int hold = cat == seed::kPad ? 43200 : 21600, total = hold + 7200;
            std::vector<float> L ((size_t) total), R ((size_t) total);
            for (int k = 0; k < 12 && ! threadShouldExit(); ++k)
            {
                const auto cand = proc.generate (cat, rng);
                eng->setParams (proc.buildParams (cand));
                eng->prepare (sr); eng->setTempo (150.0);
                for (int n : notes[cat]) if (n >= 0) eng->noteOn (n, 1.0);
                eng->render (L.data(), R.data(), hold); eng->allNotesOff(); eng->render (L.data() + hold, R.data() + hold, total - hold);
                for (int i = 0; i < total; ++i) L[(size_t) i] = 0.5f * (L[(size_t) i] + R[(size_t) i]);
                const auto feat = seed::analyze (L.data(), total, sr);
                const double score = seed::ruleScore (feat, cat) + seed::tasteScore (proc.normalised (cand), likes, dislikes) + 0.05 * rng.nextDouble();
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
    }
    for (int i = 0; i < crucible::kNumFx; ++i) fxOrder[i].store (i);
    loadTaste();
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
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

CrucibleProcessor::Values CrucibleProcessor::currentValues() const
{
    Values v;
    for (int i = 0; i < pid::count; ++i) v[(size_t) i] = raws[(size_t) i] != nullptr ? raws[(size_t) i]->load (std::memory_order_relaxed) : 0.0f;
    return v;
}

crucible::Params CrucibleProcessor::buildParams (const Values& v) const
{
    crucible::Params p;
    auto d = [&v] (pid::Id i) { return (double) v[(size_t) i]; };
    auto n = [&v] (pid::Id i) { return (int) std::lround (v[(size_t) i]); };
    p.heat = d (pid::heat); p.temper = d (pid::temper);
    p.waveA = n (pid::waveA); p.ratioA = d (pid::ratioA); p.fineA = d (pid::fineA); p.levelA = d (pid::levelA); p.xA = d (pid::xA); p.yA = d (pid::yA); p.fbA = d (pid::fbA);
    p.waveB = n (pid::waveB); p.ratioB = d (pid::ratioB); p.fineB = d (pid::fineB); p.levelB = d (pid::levelB); p.xB = d (pid::xB); p.yB = d (pid::yB); p.fmBA = d (pid::fmBA);
    p.ratioC = d (pid::ratioC); p.amtC = d (pid::amtC); p.ratioD = d (pid::ratioD); p.amtD = d (pid::amtD); p.fmDecay = d (pid::fmDecay);
    p.forgeType = n (pid::forgeType); p.forgeSend = d (pid::forgeSend); p.forgeDrive = d (pid::forgeDrive); p.forgeParam = d (pid::forgeParam);
    p.forgeFeedback = d (pid::forgeFeedback); p.forgeToA = d (pid::forgeToA); p.forgeLevel = d (pid::forgeLevel);
    p.fA.type = n (pid::fTypeA); p.fA.pos = n (pid::fPosA); p.fA.cutoff = d (pid::fCutA); p.fA.res = d (pid::fResA); p.fA.drive = d (pid::fDriveA);
    p.fA.env = d (pid::fEnvA); p.fA.decay = d (pid::fDecayA); p.fA.key = d (pid::fKeyA); p.fA.fm = d (pid::fFmA); p.fA.mix = d (pid::fMixA);
    p.fB.type = n (pid::fTypeB); p.fB.pos = n (pid::fPosB); p.fB.cutoff = d (pid::fCutB); p.fB.res = d (pid::fResB); p.fB.drive = d (pid::fDriveB);
    p.fB.env = d (pid::fEnvB); p.fB.decay = d (pid::fDecayB); p.fB.key = d (pid::fKeyB); p.fB.fm = d (pid::fFmB); p.fB.mix = d (pid::fMixB);
    p.routing = n (pid::routing);
    p.driveType = n (pid::driveType); p.drive = d (pid::drive); p.driveParam = d (pid::driveParam); p.driveMix = d (pid::driveMix); p.core = d (pid::core);
    p.att = d (pid::att); p.dec = d (pid::dec); p.sus = d (pid::sus); p.rel = d (pid::rel);
    p.unison = n (pid::unison); p.detune = d (pid::detune); p.width = d (pid::width); p.bite = d (pid::bite); p.sub = d (pid::sub); p.drift = d (pid::drift);
    p.bendRange = d (pid::bendRange); p.outGain = std::pow (10.0, d (pid::out) / 20.0); p.horde = d (pid::horde);
    p.pressDest = n (pid::pressDest); p.pressAmt = d (pid::pressAmt); p.slideDest = n (pid::slideDest); p.slideAmt = d (pid::slideAmt);

    static const pid::Id first[3] = { pid::m1Form, pid::m2Form, pid::m3Form };
    for (int i = 0; i < 3; ++i)
    {
        const int base = (int) first[i];
        auto mv = [&v, base] (int off) { return (double) v[(size_t) (base + off)]; };   // ordine: Form Dest Depth Rate Var Shape Accel Retrig Loop
        auto& mo = p.motion[i];
        const int form = (int) std::lround (mv (0));
        mo.dest = (int) std::lround (mv (1)); mo.depth = mv (2);
        mo.beats = kBeats[juce::jlimit (0, 7, (int) std::lround (mv (3)))];
        mo.variation = mv (4); mo.shape = mv (5); mo.accel = mv (6); mo.retrig = mv (7) > 0.5; mo.loop = mv (8) > 0.5;
        switch (form)
        {
            case 0: mo.kind = crucible::kMotionSteps; mo.nSteps = 16; for (int k = 0; k < 16; ++k) { mo.steps[k] = kEmo[k] / 6.0; mo.slide[k] = kEmoSlide[k]; } break;
            case 1: mo.kind = crucible::kMotionSteps; mo.nSteps = 8; for (int k = 0; k < 8; ++k) { mo.steps[k] = kOct[k] / 6.0; mo.slide[k] = 0.15; } break;
            case 2: mo.kind = crucible::kMotionCurve; for (int k = 0; k < 8; ++k) mo.pts[k] = kUp[k]; break;
            case 3: mo.kind = crucible::kMotionCurve; for (int k = 0; k < 8; ++k) mo.pts[k] = -kUp[k]; break;
            case 4: mo.kind = crucible::kMotionCurve; for (int k = 0; k < 8; ++k) mo.pts[k] = kGesture[k]; break;
            case 5: mo.kind = crucible::kMotionSiren; break;
            default: // disegnato a mano
                mo.kind = mdKind[i].load (std::memory_order_relaxed) == 1 ? crucible::kMotionCurve : crucible::kMotionSteps;
                mo.nSteps = juce::jlimit (1, 16, mdN[i].load (std::memory_order_relaxed));
                for (int k = 0; k < 16; ++k) { mo.steps[k] = mdSteps[i][k].load (std::memory_order_relaxed); mo.slide[k] = mdSlide[i][k].load (std::memory_order_relaxed); }
                for (int k = 0; k < 8; ++k) mo.pts[k] = mdPts[i][k].load (std::memory_order_relaxed);
                break;
        }
    }
    return p;
}

crucible::FxParams CrucibleProcessor::buildFx (const Values& v) const
{
    crucible::FxParams q;
    auto d = [&v] (pid::Id i) { return (double) v[(size_t) i]; };
    auto on = [&v] (pid::Id i) { return v[(size_t) i] > 0.5f; };
    auto n = [&v] (pid::Id i) { return (int) std::lround (v[(size_t) i]); };
    for (int i = 0; i < crucible::kNumFx; ++i) q.order[i] = juce::jlimit (0, (int) crucible::kNumFx - 1, fxOrder[i].load (std::memory_order_relaxed));
    q.heat = d (pid::heat);
    q.sqOn = on (pid::sqOn); q.sqAmt = d (pid::sqAmt); q.sqSpeed = d (pid::sqSpeed); q.sqBright = d (pid::sqBright); q.sqLink = d (pid::sqLink);
    q.shOn = on (pid::shOn); q.shHz = d (pid::shHz); q.shMix = d (pid::shMix); q.shSpread = on (pid::shSpread); q.shLink = d (pid::shLink);
    static const double chB[4] = { 0.125, 0.25, 0.5, 1.0 }, ecB[6] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0 };
    q.chOn = on (pid::chOn); q.chPattern = n (pid::chPattern); q.chDepth = d (pid::chDepth); q.chSmooth = d (pid::chSmooth); q.chBeats = chB[juce::jlimit (0, 3, n (pid::chRate))]; q.chLink = d (pid::chLink);
    q.ecOn = on (pid::ecOn); q.ecBeats = ecB[juce::jlimit (0, 5, n (pid::ecRate))]; q.ecFeedback = d (pid::ecFeedback); q.ecBurn = d (pid::ecBurn); q.ecTone = d (pid::ecTone); q.ecMix = d (pid::ecMix);
    q.ecDuck = d (pid::ecDuck); q.ecDuckRel = d (pid::ecDuckRel); q.ecPing = on (pid::ecPing); q.ecLink = d (pid::ecLink);
    q.rvOn = on (pid::rvOn); q.rvType = n (pid::rvType); q.rvSize = d (pid::rvSize); q.rvDecay = d (pid::rvDecay); q.rvPre = d (pid::rvPre); q.rvTone = d (pid::rvTone); q.rvLowCut = d (pid::rvLowCut);
    q.rvMix = d (pid::rvMix); q.rvDuck = d (pid::rvDuck); q.rvDuckRel = d (pid::rvDuckRel); q.rvLink = d (pid::rvLink);
    q.wdOn = on (pid::wdOn); q.wdAmt = d (pid::wdAmt); q.wdRate = d (pid::wdRate); q.wdLink = d (pid::wdLink);
    q.frOn = on (pid::frOn); q.frLen = d (pid::frLen); q.frLevel = d (pid::frLevel);
    q.clOn = on (pid::clOn); q.clDrive = d (pid::clDrive); q.clHard = d (pid::clHard); q.clLink = d (pid::clLink);
    q.klOn = on (pid::klOn); q.klDepth = d (pid::klDepth); q.klRel = d (pid::klRel); q.klLows = d (pid::klLows);
    return q;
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
    fx.prepare (sampleRate);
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
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L + pos, R + pos, at - pos); pos = at; }
        const auto m = meta.getMessage();
        // MPE: il canale 1 e quello globale, gli altri portano l'espressione della singola nota
        const int ch = (mpeOn && m.getChannel() > 1) ? m.getChannel() : 0;
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), (double) m.getFloatVelocity(), ch);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.setPitchBend ((m.getPitchWheelValue() - 8192) / 8192.0, ch);
        else if (m.isChannelPressure()) engine.setPressure (m.getChannelPressureValue() / 127.0, ch);
        else if (m.isController() && m.getControllerNumber() == 74) engine.setSlide (m.getControllerValue() / 127.0, ch);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    if (pos < n) engine.render (L + pos, R + pos, n - pos);
    midi.clear();
    auto fxp = buildFx (vals); fxp.bpm = currentBpm.load (std::memory_order_relaxed);
    fx.setParams (fxp);
    fx.process (L, R, n, hostBeats);
    int w = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) { scope[(size_t) w].store (0.5f * (L[i] + R[i]), std::memory_order_relaxed); w = (w + 1) & (kScope - 1); }
    scopePos.store (w, std::memory_order_release);
    voiceCount.store (engine.activeVoices(), std::memory_order_relaxed);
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
    mdKind[slot].store (d.kind == 1 ? 1 : 0); mdN[slot].store (juce::jlimit (1, 16, d.n));
    for (int k = 0; k < 16; ++k) { mdSteps[slot][k].store (juce::jlimit (-1.0f, 1.0f, d.steps[k])); mdSlide[slot][k].store (juce::jlimit (0.0f, 1.0f, d.slide[k])); }
    for (int k = 0; k < 8; ++k) mdPts[slot][k].store (juce::jlimit (-1.0f, 1.0f, d.pts[k]));
}

MotionData CrucibleProcessor::getMotionData (int slot) const
{
    MotionData d; if (slot < 0 || slot > 2) return d;
    d.kind = mdKind[slot].load(); d.n = mdN[slot].load();
    for (int k = 0; k < 16; ++k) { d.steps[k] = mdSteps[slot][k].load(); d.slide[k] = mdSlide[slot][k].load(); }
    for (int k = 0; k < 8; ++k) d.pts[k] = mdPts[slot][k].load();
    return d;
}

// ---------------- stato ----------------
void CrucibleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    for (int s = 0; s < 3; ++s)
    {
        const auto d = getMotionData (s); juce::String txt;
        txt << d.kind << " " << d.n;
        for (float x : d.steps) txt << " " << x;
        for (float x : d.slide) txt << " " << x;
        for (float x : d.pts) txt << " " << x;
        state.setProperty ("motion" + juce::String (s + 1), txt, nullptr);
    }
    { juce::String o; for (int i = 0; i < crucible::kNumFx; ++i) o << fxOrder[i].load() << " "; state.setProperty ("fxOrder", o.trim(), nullptr); }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void CrucibleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    for (int s = 0; s < 3; ++s)
    {
        juce::StringArray tok; tok.addTokens (state.getProperty ("motion" + juce::String (s + 1), "").toString(), " ", "");
        if (tok.size() < 42) continue;
        MotionData d; d.kind = tok[0].getIntValue(); d.n = tok[1].getIntValue();
        for (int k = 0; k < 16; ++k) { d.steps[k] = tok[2 + k].getFloatValue(); d.slide[k] = tok[18 + k].getFloatValue(); }
        for (int k = 0; k < 8; ++k) d.pts[k] = tok[34 + k].getFloatValue();
        setMotionData (s, d);
    }
    {
        juce::StringArray tok; tok.addTokens (state.getProperty ("fxOrder", "").toString(), " ", "");
        if (tok.size() == crucible::kNumFx) { int o[crucible::kNumFx]; for (int i = 0; i < crucible::kNumFx; ++i) o[i] = tok[i].getIntValue(); setFxOrder (o); }
    }
    apvts.replaceState (state);
    motionVersion.fetch_add (1);
}

// ---------------- SEED ----------------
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
    for (int i = (int) pid::sqOn; i < pid::count; ++i) out[(size_t) i] = 0;                        // gli effetti restano fuori dai gusti
    return out;
}

void CrucibleProcessor::applyValues (const Values& v)
{
    for (int i = 0; i < pid::count; ++i)
    {
        if (i == pid::out || i == pid::bendRange || i == pid::mpe || i == pid::quality || i == pid::pressDest || i == pid::pressAmt || i == pid::slideDest || i == pid::slideAmt || i >= (int) pid::sqOn) continue;   // SEED non tocca volume, espressione ed effetti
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
    for (int i = (int) sqOn; i < count; ++i) v[(size_t) i] = cur[(size_t) i];
    return v;
}

// ---------------- gusti ----------------
juce::File CrucibleProcessor::tasteFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("INFEED").getChildFile ("CRUCIBLE").getChildFile ("taste.json");
}

void CrucibleProcessor::loadTaste()
{
    const auto parsed = juce::JSON::parse (tasteFile());
    auto read = [&parsed] (const char* key, std::vector<std::vector<float>>& dst)
    {
        if (auto* arr = parsed.getProperty (key, juce::var()).getArray())
            for (auto& item : *arr)
                if (auto* vec = item.getArray())
                    if (vec->size() == pid::count) { std::vector<float> one; for (auto& x : *vec) one.push_back ((float) (double) x); dst.push_back (std::move (one)); }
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
