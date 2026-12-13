#include "PluginProcessor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using API = juce::AudioParameterInt;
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
    auto f = [&l] (const char* id, const char* name, NR range, float def) { l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, range, def)); };
    auto c = [&l] (const char* id, const char* name, const juce::StringArray& items, int def) { l.add (std::make_unique<APC> (juce::ParameterID { id, 1 }, name, items, def)); };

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
        auto id = [&s] (const char* base) { return juce::String (base) + s; };
        l.add (std::make_unique<APC> (juce::ParameterID { id ("fType"), 1 }, n + "Type", filts, 0));
        l.add (std::make_unique<APC> (juce::ParameterID { id ("fPos"), 1 }, n + "Position", poss, i == 0 ? 0 : 2));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fCut"), 1 }, n + "Cutoff", logRange (20.0f, 18000.0f, 1000.0f), i == 0 ? 1000.0f : 4000.0f));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fRes"), 1 }, n + "Resonance", NR (0.0f, 0.97f), 0.4f));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fDrive"), 1 }, n + "Drive", NR (1.0f, 4.0f), 1.0f));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fEnv"), 1 }, n + "Env", NR (0.0f, 6.0f), 0.0f));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fDecay"), 1 }, n + "Env Decay", logRange (0.01f, 2.0f, 0.2f), 0.15f));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fKey"), 1 }, n + "Key Track", NR (0.0f, 1.0f), 0.5f));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fFm"), 1 }, n + "FM", NR (0.0f, 4.0f), 0.0f));
        l.add (std::make_unique<APF> (juce::ParameterID { id ("fMix"), 1 }, n + "Mix", NR (0.0f, 1.0f), 1.0f));
    }
    c ("routing", "Filter Routing", juce::StringArray { "Serie", "Parallelo" }, 0);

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
    return l;
}

CrucibleProcessor::CrucibleProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CRUCIBLE", createLayout())
{
}

bool CrucibleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

crucible::Params CrucibleProcessor::readParams() const
{
    crucible::Params p;
    auto v = [this] (const char* id) { return (double) raw (id)->load(); };
    auto iv = [this] (const char* id) { return (int) std::lround (raw (id)->load()); };
    p.heat = v ("heat"); p.temper = v ("temper");
    p.waveA = iv ("waveA"); p.ratioA = v ("ratioA"); p.fineA = v ("fineA"); p.levelA = v ("levelA"); p.xA = v ("xA"); p.yA = v ("yA"); p.fbA = v ("fbA");
    p.waveB = iv ("waveB"); p.ratioB = v ("ratioB"); p.fineB = v ("fineB"); p.levelB = v ("levelB"); p.xB = v ("xB"); p.yB = v ("yB"); p.fmBA = v ("fmBA");
    p.ratioC = v ("ratioC"); p.amtC = v ("amtC"); p.ratioD = v ("ratioD"); p.amtD = v ("amtD"); p.fmDecay = v ("fmDecay");
    p.forgeType = iv ("forgeType"); p.forgeSend = v ("forgeSend"); p.forgeDrive = v ("forgeDrive"); p.forgeParam = v ("forgeParam");
    p.forgeFeedback = v ("forgeFeedback"); p.forgeToA = v ("forgeToA"); p.forgeLevel = v ("forgeLevel");
    p.fA.type = iv ("fTypeA"); p.fA.pos = iv ("fPosA"); p.fA.cutoff = v ("fCutA"); p.fA.res = v ("fResA"); p.fA.drive = v ("fDriveA");
    p.fA.env = v ("fEnvA"); p.fA.decay = v ("fDecayA"); p.fA.key = v ("fKeyA"); p.fA.fm = v ("fFmA"); p.fA.mix = v ("fMixA");
    p.fB.type = iv ("fTypeB"); p.fB.pos = iv ("fPosB"); p.fB.cutoff = v ("fCutB"); p.fB.res = v ("fResB"); p.fB.drive = v ("fDriveB");
    p.fB.env = v ("fEnvB"); p.fB.decay = v ("fDecayB"); p.fB.key = v ("fKeyB"); p.fB.fm = v ("fFmB"); p.fB.mix = v ("fMixB");
    p.routing = iv ("routing");
    p.driveType = iv ("driveType"); p.drive = v ("drive"); p.driveParam = v ("driveParam"); p.driveMix = v ("driveMix"); p.core = v ("core");
    p.att = v ("att"); p.dec = v ("dec"); p.sus = v ("sus"); p.rel = v ("rel");
    p.unison = iv ("unison"); p.detune = v ("detune"); p.width = v ("width"); p.bite = v ("bite"); p.sub = v ("sub"); p.drift = v ("drift");
    p.bendRange = v ("bendRange"); p.outGain = std::pow (10.0, v ("out") / 20.0);
    return p;
}

void CrucibleProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate);
}

void CrucibleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || n == 0) { midi.clear(); return; }
    engine.setParams (readParams());
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L + pos, R + pos, at - pos); pos = at; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), (double) m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.setPitchBend ((m.getPitchWheelValue() - 8192) / 8192.0);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    if (pos < n) engine.render (L + pos, R + pos, n - pos);
    midi.clear();
}

juce::AudioProcessorEditor* CrucibleProcessor::createEditor()
{
    // interfaccia provvisoria della fase 1: tutte le manopole in elenco. La grafica "acciaio fuso" arriva nella fase 2.
    auto* ed = new juce::GenericAudioProcessorEditor (*this);
    ed->setSize (520, 720);
    return ed;
}

void CrucibleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void CrucibleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CrucibleProcessor(); }
