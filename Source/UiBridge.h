#pragma once
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

// Ponte tra il processore e l'interfaccia web (come RUST, BOUNCE e FORGE KICK): messaggi "init" e "tick"
// verso la pagina, messaggi "ui" dalla pagina.
class UiBridge
{
public:
    explicit UiBridge (CrucibleProcessor& p) : proc (p)
    {
        for (auto* prm : proc.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm)) params.push_back (r);
        lastSent.assign (params.size(), -1.0f);
    }
    ~UiBridge()
    {
        for (auto& id : open) if (auto* r = proc.apvts.getParameter (id)) r->endChangeGesture();
    }

    juce::var makeInit()
    {
        auto* o = new juce::DynamicObject();
        juce::Array<juce::var> list;
        for (size_t i = 0; i < params.size(); ++i)
        {
            auto& r = *params[i];
            auto* p = new juce::DynamicObject();
            const auto& rg = r.getNormalisableRange();
            p->setProperty ("id", r.getParameterID());
            p->setProperty ("name", r.getName (64));
            p->setProperty ("min", rg.start);
            p->setProperty ("max", rg.end);
            p->setProperty ("def", r.getDefaultValue());
            p->setProperty ("n", r.getValue());
            p->setProperty ("v", r.convertFrom0to1 (r.getValue()));
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&r))
            {
                p->setProperty ("type", "choice");
                juce::Array<juce::var> ch;
                for (auto& s : c->choices) ch.add (s);
                p->setProperty ("choices", ch);
            }
            else if (dynamic_cast<juce::AudioParameterBool*> (&r) != nullptr) p->setProperty ("type", "bool");
            else p->setProperty ("type", "float");
            list.add (juce::var (p));
            lastSent[i] = r.getValue();
        }
        o->setProperty ("params", list);
        o->setProperty ("uis", proc.getUiState());
        o->setProperty ("version", JucePlugin_VersionString);
        o->setProperty ("md", motionData());
        o->setProperty ("presets", presetList());
        o->setProperty ("preset", proc.currentPreset.load());
        lastPresetVersion = proc.presetVersion.load();
        o->setProperty ("fxo", fxOrder()); lastFxVersion = proc.fxVersion.load();
        lastMotionVersion = proc.motionVersion.load();
        lastSeedDone = proc.seedDone.load();
        return juce::var (o);
    }

    juce::var makeTick()
    {
        auto* o = new juce::DynamicObject();
        auto* changed = new juce::DynamicObject();
        bool any = false;
        for (size_t i = 0; i < params.size(); ++i)
        {
            auto& r = *params[i];
            const float n = r.getValue();
            if (std::abs (n - lastSent[i]) > 1.0e-6f)
            {
                lastSent[i] = n;
                changed->setProperty (r.getParameterID(), juce::Array<juce::var> { n, r.convertFrom0to1 (n) });
                any = true;
            }
        }
        if (any) o->setProperty ("p", juce::var (changed)); else delete changed;
        o->setProperty ("bpm", std::round (proc.currentBpm.load() * 100.0) / 100.0);
        if (varReq >= 0)
        {   // CAPTURE: la variazione della nota piu recente per quel MOTION
            juce::DynamicObject::Ptr v = new juce::DynamicObject(); juce::Array<juce::var> mv;
            for (int j = 0; j < 16; ++j) mv.add (proc.leadVar[varReq][j].load());
            v->setProperty ("slot", varReq); v->setProperty ("mv", mv); v->setProperty ("ok", proc.leadVarOk.load());
            o->setProperty ("vc", juce::var (v.get())); varReq = -1;
        }
        o->setProperty ("voices", proc.voiceCount.load()); o->setProperty ("strands", proc.strandCount.load());
        o->setProperty ("seedBusy", proc.seedBusy.load());
        o->setProperty ("preset", proc.currentPreset.load());
        if (const int pv = proc.presetVersion.load(); pv != lastPresetVersion) { lastPresetVersion = pv; o->setProperty ("presets", presetList()); }
        if (presetMsg.isNotEmpty()) { o->setProperty ("msg", presetMsg); presetMsg.clear(); }
        o->setProperty ("likes", proc.tasteLikes.load());
        o->setProperty ("dislikes", proc.tasteDislikes.load());
        if (const int sd = proc.seedDone.load(); sd != lastSeedDone) { lastSeedDone = sd; o->setProperty ("seedDone", true); }
        if (const int fv = proc.fxVersion.load(); fv != lastFxVersion) { lastFxVersion = fv; o->setProperty ("fxo", fxOrder()); }
        if (const int mv = proc.motionVersion.load(); mv != lastMotionVersion) { lastMotionVersion = mv; o->setProperty ("md", motionData()); }

        // spettro del suono vero, per il crogiolo: 32 bande logaritmiche sugli ultimi 1024 campioni
        float buf[CrucibleProcessor::kScope];
        const int w = proc.scopePos.load (std::memory_order_acquire);
        for (int i = 0; i < CrucibleProcessor::kScope; ++i)
        {
            const double win = 0.5 - 0.5 * std::cos (6.283185307179586 * i / (CrucibleProcessor::kScope - 1));
            buf[i] = (float) (win * proc.scope[(size_t) ((w + i) & (CrucibleProcessor::kScope - 1))].load (std::memory_order_relaxed));
        }
        juce::Array<juce::var> sp;
        const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
        for (int b = 0; b < 32; ++b)
        {
            const double f = 60.0 * std::pow (200.0, b / 31.0);   // da 60 Hz a 12 kHz
            const double c = 2.0 * std::cos (6.283185307179586 * f / sr);
            double s0 = 0, s1 = 0, s2 = 0;
            for (int i = 0; i < CrucibleProcessor::kScope; ++i) { s0 = buf[i] + c * s1 - s2; s2 = s1; s1 = s0; }
            const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
            const double db = 10.0 * std::log10 (power / (CrucibleProcessor::kScope * CrucibleProcessor::kScope / 16.0) + 1.0e-12);
            sp.add (std::round (juce::jlimit (0.0, 1.0, (db + 60.0) / 60.0) * 1000.0) / 1000.0);
        }
        o->setProperty ("sp", sp);
        return juce::var (o);
    }

    void handle (const juce::var& msg)
    {
        const auto t = msg.getProperty ("t", "").toString();
        if (t == "varcap") { varReq = juce::jlimit (0, 2, (int) msg.getProperty ("slot", 0)); return; }
        if (t == "mutate") { proc.requestMutate(); return; }
        if (t == "uistate") { proc.setUiState (msg.getProperty ("s", "").toString()); return; }
        if (t == "preset") { proc.loadPreset ((int) msg.getProperty ("i", -1)); return; }
        if (t == "savePreset") { proc.saveUserPreset (msg.getProperty ("name", "").toString(), msg.getProperty ("cat", "").toString()); return; }
        if (t == "renPreset") { presetMsg = proc.editUserPreset ((int) msg.getProperty ("i", -1), msg.getProperty ("name", "").toString(), msg.getProperty ("cat", "").toString()) ? "Preset updated." : "Not changed: that name is empty or already used."; return; }
        if (t == "delPreset") { presetMsg = proc.deleteUserPreset ((int) msg.getProperty ("i", -1)) ? "Preset moved to the Trash. The sound stays loaded." : "This preset could not be deleted."; return; }
        if (t == "seed") { proc.requestSeed ((int) msg.getProperty ("cat", 0)); return; }
        if (t == "rate") { proc.rateCurrent ((bool) msg.getProperty ("like", false)); return; }
        if (t == "fxorder")
        {
            int o[crucible::kNumFx]; for (int i = 0; i < crucible::kNumFx; ++i) o[i] = -1;
            if (auto* arr = msg.getProperty ("order", juce::var()).getArray())
                for (int i = 0; i < crucible::kNumFx && i < arr->size(); ++i) o[i] = (int) arr->getReference (i);
            proc.setFxOrder (o);
            return;
        }
        if (t == "mdata")
        {
            MotionData d; d.kind = (int) msg.getProperty ("kind", 0); d.n = (int) msg.getProperty ("n", 16);
            auto fill = [&msg] (const char* key, float* dst, int count)
            {
                if (auto* arr = msg.getProperty (key, juce::var()).getArray())
                    for (int i = 0; i < count && i < arr->size(); ++i) { const double x = (double) arr->getReference (i); dst[i] = std::isfinite (x) ? (float) x : 0.0f; }
            };
            fill ("steps", d.steps, 16); fill ("slide", d.slide, 16); fill ("pts", d.pts, 8);
            d.np = (int) msg.getProperty ("np", 0); fill ("px", d.px, crucible::kMaxPoints); fill ("py", d.py, crucible::kMaxPoints); fill ("pc", d.pc, crucible::kMaxPoints);
            proc.setMotionData ((int) msg.getProperty ("slot", 0), d);
            return;
        }
        const auto id = msg.getProperty ("id", "").toString();
        auto* r = id.isNotEmpty() ? proc.apvts.getParameter (id) : nullptr;
        if (r == nullptr) return;
        if (t == "begin") { if (! open.contains (id)) { open.add (id); r->beginChangeGesture(); } }
        else if (t == "end") { if (open.contains (id)) { open.removeString (id); r->endChangeGesture(); } }
        else if (t == "set")
        {
            const auto nv = msg.getProperty ("n", juce::var());
            if (! (nv.isDouble() || nv.isInt() || nv.isInt64()) || ! std::isfinite ((double) nv)) return;   // messaggio malformato: ignorato
            const float n = juce::jlimit (0.0f, 1.0f, (float) (double) nv);
            if (! open.contains (id)) { r->beginChangeGesture(); r->setValueNotifyingHost (n); r->endChangeGesture(); }
            else r->setValueNotifyingHost (n);
        }
    }

private:
    juce::var presetList() const
    {
        juce::Array<juce::var> all;
        for (int i = 0; i < proc.getNumPresets(); ++i)
        {
            const auto& p = proc.getPreset (i);
            auto* o = new juce::DynamicObject();
            o->setProperty ("n", p.name); o->setProperty ("c", p.category); o->setProperty ("u", p.user);
            all.add (juce::var (o));
        }
        return all;
    }

    juce::var motionData() const
    {
        juce::Array<juce::var> all;
        for (int s = 0; s < 3; ++s)
        {
            const auto d = proc.getMotionData (s);
            auto* o = new juce::DynamicObject();
            juce::Array<juce::var> st, sl, pt;
            for (float x : d.steps) st.add (x);
            for (float x : d.slide) sl.add (x);
            for (float x : d.pts) pt.add (x);
            o->setProperty ("kind", d.kind); o->setProperty ("n", d.n);
            o->setProperty ("steps", st); o->setProperty ("slide", sl); o->setProperty ("pts", pt);
            juce::Array<juce::var> ax, ay, ac;
            for (int k = 0; k < crucible::kMaxPoints; ++k) { ax.add (d.px[k]); ay.add (d.py[k]); ac.add (d.pc[k]); }
            o->setProperty ("np", d.np); o->setProperty ("px", ax); o->setProperty ("py", ay); o->setProperty ("pc", ac);
            all.add (juce::var (o));
        }
        return all;
    }

    juce::var fxOrder() const
    {
        int o[crucible::kNumFx]; proc.getFxOrder (o);
        juce::Array<juce::var> a; for (int v : o) a.add (v);
        return a;
    }

    int lastPresetVersion = 0;
    int lastMotionVersion = 0, lastSeedDone = 0, lastFxVersion = 0;
    CrucibleProcessor& proc;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<float> lastSent;
    juce::StringArray open;
    juce::String presetMsg;   // esito di rinomina o cancellazione, mostrato nella pagina
    int varReq = -1;   // CAPTURE chiesto dall'interfaccia (slot MOTION), si risponde nel tick
};
