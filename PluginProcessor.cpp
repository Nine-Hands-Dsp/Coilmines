#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "NineHandsFolder.h"

using namespace juce;

//==============================================================================
// Presets d'usine : jeux A / B (chevalet, manche) ; le jeu C est vide (None : guitare brute) pour comparer
//==============================================================================
// plus de presets d'usine (demande de l'utilisateur, 1.9.0) : seul « Default » reste, l'etat de depart sans micro cible ;
// les presets se font en presets utilisateur (Save / Delete)
static const CoilPreset factoryPresets[] =
{
    //  nom         A chevalet  A manche   B chevalet  B manche   voix morph magnet body chime out  match
    { "Default",    "NONE",     "NONE",    "NONE",     "NONE",    0, 100,  0,  0,  0, 0, false },
};

int CoilminesProcessor::getNumFactoryPresets() { return (int) std::size (factoryPresets); }
const CoilPreset& CoilminesProcessor::getFactoryPreset (int i) { return factoryPresets[(size_t) jlimit (0, getNumFactoryPresets() - 1, i)]; }

//==============================================================================
// Catalogue : cibles = tous les micros sauf ceux d'origine et les configurations combinees.
// L'ordre suit PickupCatalog.h (ajouter les nouveaux micros a la fin : les projets gardent leurs choix).
//==============================================================================
const Array<int>& CoilminesProcessor::targetList()
{
    static const Array<int> list = []
    {
        Array<int> l;
        for (int i = coil::numSources; i < coil::numPickups; ++i) if (coil::pickups[i].kind != 3) l.add (i);
        return l;
    }();
    return list;
}

String CoilminesProcessor::pickupLabel (int c, bool withPos)
{
    const auto& d = coil::pickups[jlimit (0, coil::numPickups - 1, c)];
    String s = String (d.brand) + " " + String (d.model);
    if (withPos) s << (d.pos == 2 ? "  (B)" : d.pos == 0 ? "  (N)" : "");
    return s;
}

int CoilminesProcessor::migrateTargetIndex (int idx, int oldSize)
{
    return (oldSize != targetList().size() && idx >= oldSize) ? noneIndex() : idx;
}

int CoilminesProcessor::targetIndexOf (const char* id)
{
    const auto& l = targetList();
    if (id == nullptr || String (id) == "NONE") return noneIndex();
    for (int i = 0; i < l.size(); ++i) if (String (coil::pickups[l[i]].id) == id) return i;
    return 0;
}

//==============================================================================
// MIDI Learn
//==============================================================================
const CoilminesProcessor::LearnDef& CoilminesProcessor::learnDef (int i)
{
    static const LearnDef defs[numLearn] =
    {
        { "morph",      "Morph",          learnContinuous },
        { "magnet",     "Magnet",         learnContinuous },
        { "body",       "Body",           learnContinuous },
        { "chime",      "Chime",          learnContinuous },
        { "output",     "Output",         learnContinuous },
        { "position",   "Position",       learnSelector },
        { "voice",      "Voice",          learnSelector },
        { "match",      "Match Level",    learnToggle },
        { "peak",       "Peak Protect",   learnToggle },
        { "abc",        "A / B / C",      learnFootswitch },
        { "footswitch", "Bypass",         learnFootswitch },
        { "aBridge",    "Target A Bridge",learnSelector },
    };
    return defs[jlimit (0, numLearn - 1, i)];
}

int CoilminesProcessor::learnIndexOf (const String& id)
{
    for (int i = 0; i < numLearn; ++i) if (id == learnDef (i).id) return i;
    return -1;
}

//==============================================================================
static String pct (float v, int) { return String (roundToInt (v)) + " %"; }
static String spct (float v, int) { return (v > 0.5f ? "+" : "") + String (roundToInt (v)) + " %"; }
static String dbTxt (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }

AudioProcessorValueTreeState::ParameterLayout CoilminesProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    const auto& d = factoryPresets[0];
    auto fl = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, std::function<String (float, int)> txt)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (txt)));
    };
    auto bl = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto ch = [&] (const char* id, const char* name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    StringArray targets;
    for (int c : targetList()) targets.add (pickupLabel (c));
    targets.add ("None (source)");                       // en dernier : les projets existants gardent leurs index
    ch ("position", "Position", { "Neck", "Both", "Bridge" }, 2);
    ch ("aBridge", "Target A Bridge", targets, targetIndexOf (d.aBridge));
    ch ("aNeck",   "Target A Neck",   targets, targetIndexOf (d.aNeck));
    ch ("bBridge", "Target B Bridge", targets, targetIndexOf (d.bBridge));
    ch ("bNeck",   "Target B Neck",   targets, targetIndexOf (d.bNeck));
    ch ("cBridge", "Target C Bridge", targets, noneIndex());
    ch ("cNeck",   "Target C Neck",   targets, noneIndex());
    ch ("abc", "A / B / C", { "A", "B", "C" }, 0);
    // selecteurs de la facade qui filtrent la liste des micros dans l'ecran de choix
    ch ("fStrings", "Filter Strings", { "6 strings", "7 strings" }, 1);
    ch ("fCoil",    "Filter Coil",    { "Single coil", "Humbucker" }, 1);
    ch ("fActive",  "Filter Electronics", { "Passive", "Active" }, 0);
    bl ("fOn", "Filter On", false);                      // filtres actifs des qu'on bouge un selecteur ; ALL dans l'ecran les coupe
    ch ("voice", "Voice", { "1", "2", "3" }, d.voice);
    fl ("morph",  "Morph",  { 0.0f, 200.0f, 0.01f }, d.morph, pct);     // > 100 % : caractere du micro cible intensifie
    fl ("magnet", "Magnet", { -100.0f, 100.0f, 0.01f }, d.magnet, spct);
    fl ("body",   "Body",   { -100.0f, 100.0f, 0.01f }, d.body, spct);
    fl ("chime",  "Chime",  { -100.0f, 100.0f, 0.01f }, d.chime, spct);
    fl ("output", "Output", { -12.0f, 12.0f, 0.01f }, d.output, dbTxt);
    bl ("match", "Match Level", d.match);
    bl ("peak", "Peak Protect", true);
    bl ("footswitch", "Footswitch", true);
    ch ("midiFsMode", "MIDI Footswitch Mode", { "Latching (127 / 0)", "Momentary (toggle)" }, 0);
    ch ("engine", "Engine", { "2.0", "1.9" }, 0);        // 1.9 : ancien moteur, pour comparer ou retrouver un ancien mix
    return { p.begin(), p.end() };
}

static const char* const rawIds[] = { "position", "aBridge", "aNeck", "bBridge", "bNeck", "cBridge", "cNeck", "abc", "voice", "morph", "magnet", "body", "chime", "output",
                                      "match", "peak", "footswitch", "midiFsMode", "engine" };
enum { rPos, rAB, rAN, rBB, rBN, rCB, rCN, rSet, rVoice, rMorph, rMagnet, rBody, rChime, rOut, rMatch, rPeak, rFs, rMidiFs, rEngine, numRaw };

CoilminesProcessor::CoilminesProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "COILMINES", createLayout())
{
    for (int i = 0; i < numRaw; ++i) raw[i] = apvts.getRawParameterValue (rawIds[i]);
    for (int i = 0; i < numLearn; ++i) { pendingValue[i] = 0.0f; pendingSet[i] = false; learnParam[i] = apvts.getParameter (learnDef (i).id); }
    resetMidiMap();
    loadCalibrationFile();          // calibrage de la guitare, commun a tous les projets
    updateModel (true);
    startTimerHz (60);
}

CoilminesProcessor::~CoilminesProcessor()
{
    stopTimer();
    if (analyser != nullptr) analyser->stopThread (4000);
}

bool CoilminesProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
}

void CoilminesProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; maxBlock = jmax (16, samplesPerBlock);
    conv.prepare ({ sampleRate, (uint32) maxBlock, 1 });
    dryBuf.setSize (1, maxBlock * 2, false, true, true);
    if (calState.load() == calListening || calState.load() == calSweeping) calState = calIdle;
    profiler.prepare (sampleRate);
    sweepLen = sweepSpec.totalSamples (sr);
    sweepRec.assign ((size_t) sweepLen, 0.0f);
    for (auto& r : ramps) { r.active = false; r.left = 0; }
    dcX = dcY = 0; disp1 = lastDelta = 0; coilLp.reset(); coilLpNow = 0; hfEnv = hfSlow = outLp = 0;
    hfHp[0].coefficients = dsp::IIR::Coefficients<float>::makeHighPass (sr, 4000.0f, 0.541f); hfHp[1].coefficients = dsp::IIR::Coefficients<float>::makeHighPass (sr, 4000.0f, 1.307f);
    hfHp[0].reset(); hfHp[1].reset(); hfFloor = 1.0e-12f; hfGain = 1.0f; hfCur = 1.0f; hfCount = hfSlot = 0; std::fill (std::begin (hfMin), std::end (hfMin), 0.0f);
    modelKey.clear();
    updateModel (true);
}

void CoilminesProcessor::setParamValue (const String& id, float v)
{
    if (auto* prm = apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
}

void CoilminesProcessor::queueParam (int i, float norm01)
{
    pendingValue[i].store (norm01, std::memory_order_relaxed);
    pendingSet[i].store (true, std::memory_order_release);
}

//==============================================================================
// Modele : micro d'origine (estime ou mesure) et micros cibles a la position du selecteur
//==============================================================================
coil::GuitarSetup CoilminesProcessor::guitarSetup (int position) const
{
    coil::GuitarSetup g;
    const auto c = calibration();
    g.classic = raw[rEngine]->load() > 0.5f;
    g.potVol = g.potTone = c.potK * 1e3; g.inputZ = c.inputK * 1e3; g.cableC = c.cableM * 100e-12;
    // plafond de remontee mesure par le profil (position du selecteur : 0 manche, 1 les deux, 2 chevalet)
    auto ceilOf = [&] (int p) { return c.measured[p] ? c.ceilHz[p] : 20000.0; };
    if (position == 0) g.boostCeilHz = ceilOf (0);
    else if (position == 2) g.boostCeilHz = ceilOf (1);
    else if (position == 1) g.boostCeilHz = std::min (ceilOf (0), ceilOf (1));
    return g;
}

coil::Slot CoilminesProcessor::sourceSlot (int position) const
{
    const auto c = calibration();
    coil::Slot s;
    auto coilFor = [&] (int p)       // p : 0 manche, 1 chevalet
    {
        const auto& def = coil::pickups[p == 1 ? 0 : 1];
        coil::PassiveCoil k = coil::fromDef (def);
        k.R = (p == 1 ? c.dcrBridge : c.dcrNeck) * 1e3;
        if (c.measured[p]) { k.L = c.L[p]; k.C = jmax (40e-12, c.C[p] - c.cableM * 100e-12); k.Rp = c.Rp[p]; k.k = 0; }      // profil : L, C et R_p mesures tels quels
        else k.L = 0.8351 * std::pow (k.R / 1e3, 0.8371);       // loi de calage L(R) des humbuckers (tools/catalog)
        return k;
    };
    if (position == 1) { s.n = 2; s.coils[0] = coilFor (0); s.coils[1] = coilFor (1); s.defs[0] = &coil::pickups[1]; s.defs[1] = &coil::pickups[0]; }
    else { s.n = 1; const int p = position == 2 ? 1 : 0; s.coils[0] = coilFor (p); s.defs[0] = &coil::pickups[p == 1 ? 0 : 1]; }
    return s;
}

coil::Slot CoilminesProcessor::targetSlot (int position, int set) const
{
    const auto& l = targetList();
    // -1 : aucun micro cible (None) -> le micro d'origine reste a sa place
    auto pick = [&] (int rawIdx) { const int i = roundToInt (raw[rawIdx]->load()); return i >= l.size() ? -1 : l[jlimit (0, l.size() - 1, i)]; };
    set = jlimit (0, 2, set);
    const int bridge = pick (set == 2 ? rCB : set == 1 ? rBB : rAB), neck = pick (set == 2 ? rCN : set == 1 ? rBN : rAN);
    const auto src = sourceSlot (position);
    coil::Slot s; s.voice = roundToInt (raw[rVoice]->load());
    auto put = [&] (int i, int c)
    {
        if (c < 0) { s.defs[i] = src.defs[i]; s.coils[i] = src.coils[i]; }
        else { s.defs[i] = &coil::pickups[c]; s.coils[i] = coil::fromDef (coil::pickups[c]); }
    };
    if (position == 1) { s.n = 2; put (0, neck); put (1, bridge); }
    else { s.n = 1; put (0, position == 2 ? bridge : neck); }
    return s;
}

void CoilminesProcessor::updateModel (bool force)
{
    const int position = jlimit (0, 2, roundToInt (raw[rPos]->load()));
    const int set = jlimit (0, 2, roundToInt (raw[rSet]->load()));
    coil::Shape sh;
    sh.morph = raw[rMorph]->load() * 0.01f;
    sh.bodyDb = raw[rBody]->load() * 0.06f;           // +/- 6 dB
    sh.chimeDb = raw[rChime]->load() * 0.06f;
    const bool classic = raw[rEngine]->load() > 0.5f;
    const float magnet = raw[rMagnet]->load() * 0.01f;
    sh.magnetDb = classic ? magnet * 2.5f : (float) coil::gapLevelDb (targetSlot (position, set), magnet);   // 2.0 : micro plus pres = plus fort
    sh.outputDb = raw[rOut]->load();
    sh.matchLevel = raw[rMatch]->load() > 0.5f;
    nlTarget = classic ? jmax (0.0f, magnet * 0.25f) : 0.0f;

    String key;
    key << position << "|" << set;
    for (int i : { rAB, rAN, rBB, rBN, rCB, rCN, rVoice }) key << "|" << roundToInt (raw[i]->load());
    key << "|" << String (sh.morph, 3) << "|" << String (sh.bodyDb, 2) << "|" << String (sh.chimeDb, 2) << "|" << String (sh.magnetDb, 2)
        << "|" << String (sh.outputDb, 2) << "|" << (int) sh.matchLevel << "|" << (int) classic << "|" << calRevision << "|" << sr;
    const double now = Time::getMillisecondCounterHiRes();
    if (! force && (key == modelKey || now - lastModelMs < 30.0)) return;
    modelKey = key; lastModelMs = now;

    const auto g = guitarSetup (position);
    const auto src = sourceSlot (position), dst = targetSlot (position, set), dstOther = targetSlot (position, (set + 1) % 3), dstOther2 = targetSlot (position, (set + 2) % 3);
    {   // aimant : nouvelle table dans le tampon que le thread audio ne lit pas
        const int next = (fluxIdx.load() + 1) % 3;
        if (classic) flux[next].active = false; else flux[next].build (src, dst, magnet, sh.morph);
        fluxIdx.store (next, std::memory_order_release);
        double best = -1e9, at = 2300; for (double f = 500; f < 9000; f *= 1.02) { const double m = std::abs (src.H (g, f)); if (m > best) { best = m; at = f; } }
        coilLpFreq = (float) at;
        double b = 0; for (double f : { 3000.0, 4000.0, 5000.0, 6500.0, 8000.0 }) b += coil::morphDb (coil::correctionDb (src, dst, g, f), sh.morph) / 5.0;
        hfBoostDb = classic ? 0.0f : (float) jlimit (0.0, 24.0, b + jmax (0.0f, sh.chimeDb));
    }
    auto ir = designer.design ([&] (double f)
    {
        double db = coil::morphDb (coil::correctionDb (src, dst, g, f), sh.morph);
        return db + coil::shelfDb (f, 160.0, sh.bodyDb, false) + coil::shelfDb (f, 4200.0, sh.chimeDb, true);
    }, sr);
    // niveau (Match Level ou ecart reel), calcule sur la grille d'affichage
    std::vector<double> freqs;
    for (int i = 0; i < 160; ++i) freqs.push_back (40.0 * std::pow (20000.0 / 40.0, i / 159.0));
    const auto cur = coil::fullCurve (src, dst, g, sh, freqs);
    ir.applyGain ((float) Decibels::decibelsToGain (cur.levelDb));
    conv.loadImpulseResponse (std::move (ir), sr, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::no, dsp::Convolution::Normalise::no);

    const auto other = coil::fullCurve (src, dstOther, g, sh, freqs);
    const auto other2 = coil::fullCurve (src, dstOther2, g, sh, freqs);
    disp.freqs = freqs; disp.db = cur.db; disp.dbOther = other.db; disp.dbOther2 = other2.db;
    disp.set = set;
    const auto c = calibration();
    const int p = position == 2 ? 1 : 0;
    disp.source = c.name + String::fromUTF8 (position == 1 ? "  \xc2\xb7  BOTH" : (position == 2 ? "  \xc2\xb7  BRIDGE" : "  \xc2\xb7  NECK"));
    disp.calibrated = position == 1 ? (c.measured[0] && c.measured[1]) : c.measured[p];
    disp.sourceState = disp.calibrated ? "PROFILED" : "ESTIMATED";
    auto name = [&] (const coil::Slot& s)
    {
        bool allSrc = true;
        for (int i = 0; i < s.n; ++i) if (s.defs[i] != nullptr && s.defs[i] - coil::pickups >= coil::numSources) allSrc = false;
        if (allSrc) return String ("NO TARGET  (SOURCE)");
        if (s.n == 2) return String (s.defs[1]->model) + " + " + String (s.defs[0]->model);
        return String (s.defs[0]->brand) + " " + String (s.defs[0]->model);
    };
    disp.target = name (dst); disp.other = name (dstOther); disp.other2 = name (dstOther2);
    disp.position = position == 2 ? "BRIDGE" : position == 1 ? "BOTH" : "NECK";
    disp.voiceUsed = false;
    for (int i = 0; i < dst.n; ++i) if (dst.defs[i] != nullptr && dst.defs[i]->kind == 2) disp.voiceUsed = true;
    ++disp.revision;
}

std::vector<double> CoilminesProcessor::pickupCurve (int c, int position, const std::vector<double>& freqs) const
{
    const auto g = guitarSetup (position);
    coil::Slot sl;
    if (c < 0) sl = sourceSlot (position == 0 ? 0 : 2);
    else { sl.n = 1; sl.defs[0] = &coil::pickups[c]; sl.coils[0] = coil::fromDef (coil::pickups[c]); sl.voice = roundToInt (raw[rVoice]->load()); }
    auto db = [&] (double f) { return 20.0 * std::log10 (std::abs (sl.H (g, f)) * std::max (1.0e-4, std::abs (sl.A (g, f))) + 1e-12) + coil::sparkleDb (sl, f); };
    const double ref = db (500.0);
    std::vector<double> out;
    for (double f : freqs) out.push_back (db (f) - ref);
    return out;
}

// Anti-gel : jamais d'appel a l'hote depuis le thread audio ; modele recalcule ici (thread de messages)
void CoilminesProcessor::timerCallback()
{
    bool any = false;
    for (int i = 0; i < numLearn; ++i)
        if (pendingSet[i].exchange (false, std::memory_order_acquire))
            if (auto* prm = learnParam[i]) { prm->setValueNotifyingHost (pendingValue[i].load (std::memory_order_relaxed)); any = true; }
    if (any) { modified = true; ++presetCounter; }
    const int pp = pendingProgram.exchange (-1);
    if (pp >= 0)
    {
        const auto users = userPresetNames();
        if (pp == 0) applyFactoryPreset (0);
        else if (pp - 1 < users.size()) loadUserPreset (users[pp - 1]);
    }
    updateModel (false);

    // profil : ecoute (trames analysees ici), puis ajustement sur un fil a part
    profiler.pump();
    if (calState.load() == calListening && profiler.state.load() == coil::Profiler::ready && analyser == nullptr)
    {
        calState = calAnalysing;
        struct Job : public Thread
        {
            Job (CoilminesProcessor& o) : Thread ("Coilmines profile"), owner (o) {}
            void run() override
            {
                const auto c = owner.calibration();
                const int p = owner.profPos;
                const double rdc = (p == 1 ? c.dcrBridge : c.dcrNeck) * 1e3;
                auto res = owner.profiler.analyse (rdc, owner.guitarSetup(), coil::pickups[p == 1 ? 0 : 1]);
                { const ScopedLock sl (owner.calLock); owner.profResult = res; }
                owner.calState = res.ok ? calDone : calFailed;
            }
            CoilminesProcessor& owner;
        };
        analyser = std::make_unique<Job> (*this);
        analyser->startThread();
    }
    // EARBUD : balayage termine (thread audio) -> ajustement sur un fil a part
    if (calState.load() == calAnalysing && analyser == nullptr && sweepDone.exchange (false))
    {
        struct SweepJob : public Thread
        {
            SweepJob (CoilminesProcessor& o) : Thread ("Coilmines earbud"), owner (o) {}
            void run() override
            {
                const auto c = owner.calibration();
                const int p = owner.profPos;
                const double rdc = (p == 1 ? c.dcrBridge : c.dcrNeck) * 1e3;
                auto g = owner.guitarSetup();
                const auto m = coil::SweepAnalyser::analyse (owner.sweepRec, owner.sweepSpec, owner.sr, rdc, g);
                coil::ProfileResult r;
                r.mode = modeEarbud; r.message = m.message;
                r.L = m.L; r.C = m.C; r.Rp = m.Rp; r.fitDb = m.fitDb; r.ceilHz = 20000.0; r.stability = 0;   // m.C : capacite propre + cable
                r.freqs = m.freqs; r.measuredDb = m.measuredDb; r.fittedDb = m.fittedDb;
                if (m.L > 0)
                {
                    coil::PassiveCoil k { rdc, m.L, m.C, m.Rp }; coil::GuitarSetup g0 = g; g0.cableC = 0;
                    double best = -1e9; for (double f = 300; f < 15000; f *= 1.01) { const double d = std::abs (coil::passiveH (&k, 1, g0, f)); if (d > best) { best = d; r.peakHz = f; } }
                }
                r.confidence = m.ok ? ((m.fitDb < 1.0 && m.snrDb > 30.0) ? 2 : 1) : 0;
                r.ok = m.ok;
                if (r.ok) r.message = "PROFILED";
                { const ScopedLock sl (owner.calLock); owner.profResult = r; }
                owner.calState = r.ok ? calDone : calFailed;
            }
            CoilminesProcessor& owner;
        };
        analyser = std::make_unique<SweepJob> (*this);
        analyser->startThread();
    }
    if (analyser != nullptr && ! analyser->isThreadRunning()) analyser.reset();
}

//==============================================================================
// Calibrage
//==============================================================================
void CoilminesProcessor::setCalibration (const Calibration& c)
{
    { const ScopedLock sl (calLock); cal = c; }
    ++calRevision;
    saveCalibrationFile();
    updateModel (true);
}

File CoilminesProcessor::calibrationFile()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
             .getChildFile (nhd::folderName()).getChildFile ("Coilmines").getChildFile ("Guitar calibration.xml");
}

static std::unique_ptr<XmlElement> calibrationToXml (const CoilminesProcessor::Calibration& c)
{
    auto x = std::make_unique<XmlElement> ("CoilminesCalibration");
    x->setAttribute ("guitar", c.name);
    x->setAttribute ("dcrBridge", c.dcrBridge); x->setAttribute ("dcrNeck", c.dcrNeck);
    x->setAttribute ("potK", c.potK); x->setAttribute ("inputK", c.inputK); x->setAttribute ("cableM", c.cableM);
    for (int p = 0; p < 2; ++p)
    {
        const String k = p == 1 ? "bridge" : "neck";
        x->setAttribute (k + "Measured", c.measured[p]);
        x->setAttribute (k + "L", c.L[p]); x->setAttribute (k + "C", c.C[p]); x->setAttribute (k + "Rp", c.Rp[p]); x->setAttribute (k + "Fit", c.fit[p]);
        x->setAttribute (k + "Ceil", c.ceilHz[p]); x->setAttribute (k + "Method", c.method[p]); x->setAttribute (k + "Confidence", c.confidence[p]);
    }
    return x;
}

static bool calibrationFromXml (const XmlElement* x, CoilminesProcessor::Calibration& c)
{
    if (x == nullptr || ! x->hasTagName ("CoilminesCalibration")) return false;
    c = {};
    c.name = x->getStringAttribute ("guitar", "Spira T-407").trim();
    if (c.name.isEmpty()) c.name = "Spira T-407";
    c.dcrBridge = x->getDoubleAttribute ("dcrBridge", 12.0); c.dcrNeck = x->getDoubleAttribute ("dcrNeck", 12.0);
    c.potK = x->getDoubleAttribute ("potK", 500.0); c.inputK = x->getDoubleAttribute ("inputK", 1000.0); c.cableM = x->getDoubleAttribute ("cableM", 3.0);
    for (int p = 0; p < 2; ++p)
    {
        const String k = p == 1 ? "bridge" : "neck";
        c.measured[p] = x->getBoolAttribute (k + "Measured", false);
        c.L[p] = x->getDoubleAttribute (k + "L"); c.C[p] = x->getDoubleAttribute (k + "C"); c.Rp[p] = x->getDoubleAttribute (k + "Rp"); c.fit[p] = x->getDoubleAttribute (k + "Fit");
        c.ceilHz[p] = x->getDoubleAttribute (k + "Ceil", 20000.0); c.method[p] = x->getIntAttribute (k + "Method", -1); c.confidence[p] = x->getIntAttribute (k + "Confidence", 0);
        if (c.method[p] < 0) c.measured[p] = false;          // anciens fichiers (balayage) : on repart de l'estimation
    }
    return true;
}

static File guitarFileFor (const String& name)
{
    return CoilminesProcessor::guitarFolder().getChildFile (File::createLegalFileName (name.trim()) + ".coilguitar");
}

bool CoilminesProcessor::saveCalibrationFile() const
{
    const auto c = calibration();
    auto f = calibrationFile(); f.getParentDirectory().createDirectory();
    bool ok = calibrationToXml (c)->writeTo (f);
    if (c.name.isNotEmpty())                                 // la guitare active est aussi enregistree sous son nom
    {
        auto g = guitarFileFor (c.name); g.getParentDirectory().createDirectory();
        ok = calibrationToXml (c)->writeTo (g) && ok;
    }
    return ok;
}

bool CoilminesProcessor::loadCalibrationFile()
{
    auto x = XmlDocument::parse (calibrationFile());
    Calibration c;
    if (! calibrationFromXml (x.get(), c)) return false;
    { const ScopedLock sl (calLock); cal = c; }
    ++calRevision;
    return true;
}

File CoilminesProcessor::guitarFolder()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile (nhd::folderName()).getChildFile ("Coilmines").getChildFile ("Guitars");
}

StringArray CoilminesProcessor::guitarNames()
{
    StringArray names;
    for (const auto& f : guitarFolder().findChildFiles (File::findFiles, false, "*.coilguitar"))
    {
        Calibration c;
        auto x = XmlDocument::parse (f);
        if (calibrationFromXml (x.get(), c)) names.addIfNotAlreadyThere (c.name);
    }
    names.sortNatural();
    return names;
}

bool CoilminesProcessor::saveGuitarAs (const String& name)
{
    if (name.trim().isEmpty()) return false;
    auto c = calibration(); c.name = name.trim();
    setCalibration (c);
    return guitarFileFor (c.name).existsAsFile();
}

bool CoilminesProcessor::loadGuitar (const String& name)
{
    auto x = XmlDocument::parse (guitarFileFor (name));
    Calibration c;
    if (! calibrationFromXml (x.get(), c)) return false;
    setCalibration (c);
    return true;
}

bool CoilminesProcessor::deleteGuitar (const String& name)
{
    const bool ok = guitarFileFor (name).deleteFile();
    if (name == guitarName())
    {
        const auto rest = guitarNames();
        if (rest.isEmpty()) newGuitar ("Spira T-407"); else loadGuitar (rest[0]);
    }
    return ok;
}

bool CoilminesProcessor::renameGuitar (const String& newName)
{
    if (newName.trim().isEmpty()) return false;
    const auto old = guitarName();
    auto c = calibration(); c.name = newName.trim();
    setCalibration (c);
    if (old != c.name) guitarFileFor (old).deleteFile();
    return true;
}

void CoilminesProcessor::newGuitar (const String& name)
{
    Calibration c; c.name = name.trim().isEmpty() ? String ("New guitar") : name.trim();
    setCalibration (c);
}

void CoilminesProcessor::startProfile (int position, int mode)
{
    if (calState.load() == calAnalysing) return;
    profPos = jlimit (0, 1, position);
    if (mode == modeEarbud)
    {
        if ((int) sweepRec.size() != sweepLen) sweepRec.assign ((size_t) jmax (1, sweepLen), 0.0f);
        std::fill (sweepRec.begin(), sweepRec.end(), 0.0f);
        sweepProgress = 0.0f; sweepIdx = 0; sweepDone = false;
        calState = calSweeping;
        return;
    }
    profiler.start (mode);
    calState = calListening;
}

void CoilminesProcessor::cancelProfile()
{
    profiler.cancel();
    if (calState.load() != calAnalysing) calState = calIdle;      // un balayage en cours s'arrete aussi (thread audio)
}

void CoilminesProcessor::acceptProfile()
{
    const auto r = lastProfile();
    if (! r.ok) return;
    auto c = calibration();
    const int p = profPos;
    c.measured[p] = true; c.L[p] = r.L; c.C[p] = r.C; c.Rp[p] = r.Rp; c.fit[p] = r.fitDb;
    c.ceilHz[p] = r.ceilHz; c.method[p] = r.mode; c.confidence[p] = r.confidence;
    setCalibration (c);
    calState = calIdle;
}

//==============================================================================
void CoilminesProcessor::handleMidi (MidiBuffer& midi)
{
    const bool latching = raw[rMidiFs]->load() < 0.5f;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int64 when = sampleClock + meta.samplePosition;
        if (m.isController())
        {
            const int cc = m.getControllerNumber(), v = m.getControllerValue();
            const int lt = learnTarget.load();
            if (lt >= 0 && lt < numLearn && cc < 120)
            {
                if (learnDef (lt).type == learnFootswitch && v < 64) continue;
                for (int j = 0; j < numLearn; ++j) if (j != lt && ccMap[j].load() == cc) ccMap[j].store (-1);
                ccMap[lt].store (cc); ramps[lt].msb = -1; prevCC[lt] = v;
                lastLearned.store (lt); learnTarget.store (-1); ++midiCounter;
                continue;
            }
            int ctl = -1;
            for (int j = 0; j < numLearn; ++j) if (ccMap[j].load (std::memory_order_relaxed) == cc) { ctl = j; break; }
            int lsbOf = -1;
            if (ctl < 0)
                for (int k = 0; k < numLearn; ++k)
                {
                    const int msbCC = ccMap[k].load (std::memory_order_relaxed);
                    if (learnDef (k).type == learnContinuous && msbCC >= 0 && msbCC < 32 && cc == msbCC + 32) { lsbOf = k; break; }
                }
            auto continuous = [&] (int k, float raw01)
            {
                auto& r = ramps[k];
                if (raw01 < r.lo) r.lo = raw01;
                if (raw01 > r.hi) r.hi = raw01;
                float v01 = (r.hi - r.lo > 0.4f) ? (raw01 - r.lo) / (r.hi - r.lo) : raw01;     // course apprise
                v01 = jlimit (0.0f, 1.0f, (v01 - 0.02f) / 0.96f);                               // zones mortes aux butees
                if (! r.active) r.value = learnParam[k]->getValue();
                r.left = (int) jlimit (0.002 * sr, 0.040 * sr, (double) (when - r.lastTime));
                r.lastTime = when; r.target = v01; r.step = (r.target - r.value) / (float) r.left; r.active = true;
                queueParam (k, v01);
            };
            if (ctl >= 0)
            {
                const auto& d = learnDef (ctl);
                if (d.type == learnContinuous) { ramps[ctl].msb = v; continuous (ctl, v / 127.0f); }
                else if (d.type == learnSelector)
                {
                    if (auto* c = dynamic_cast<AudioParameterChoice*> (learnParam[ctl]))
                    {
                        const int nItems = c->choices.size();
                        queueParam (ctl, c->convertTo0to1 ((float) jmin (nItems - 1, v * nItems / 128)));
                    }
                }
                else
                {
                    int& prev = prevCC[ctl];
                    const float cur = pendingSet[ctl].load() ? pendingValue[ctl].load() : learnParam[ctl]->getValue();
                    if (String (d.id) == "abc")
                    {
                        // A / B / C : chaque appui passe au jeu suivant (bascule : chaque changement 127 / 0 ; momentane : chaque appui)
                        if ((latching && (v >= 64) != (prev >= 64)) || (! latching && v >= 64 && prev < 64))
                            queueParam (ctl, (float) ((roundToInt (cur * 2.0f) + 1) % 3) / 2.0f);
                    }
                    else if (latching)              queueParam (ctl, v >= 64 ? 1.0f : 0.0f);
                    else if (v >= 64 && prev < 64)  queueParam (ctl, cur > 0.5f ? 0.0f : 1.0f);
                    prev = v;
                }
                ++midiCounter;
            }
            else if (lsbOf >= 0 && ramps[lsbOf].msb >= 0)
            {
                continuous (lsbOf, (float) (ramps[lsbOf].msb * 128 + v) / 16383.0f);
                ++midiCounter;
            }
        }
        else if (m.isProgramChange())
        {
            const int pc = m.getProgramChangeNumber();
            pendingProgram = pc;                       // 0 = Default, 1.. = presets utilisateur (ordre alphabetique)
            ++midiCounter;
        }
    }
    midi.clear();
}

// Aimant (2.0) : signal -> mouvement de la corde -> ecart de flux -> tension, repasse par la bobine d'origine, ajoute a la DI.
// La partie lineaire du son n'est jamais touchee : seul l'ecart (harmoniques et compression du flux) s'ajoute.
void CoilminesProcessor::applyFlux (float* x, int n)
{
    const int want = fluxIdx.load (std::memory_order_acquire);
    if (want != fluxShown && fluxFade >= 1.0f) { fluxPrev = fluxShown; fluxShown = want; fluxFade = 0.0f; }
    if (! flux[fluxShown].active && (fluxFade >= 1.0f || ! flux[fluxPrev].active) && std::abs (lastDelta) < 1e-7f) { fluxFade = 1.0f; disp1 = 0; return; }
    const float fc = coilLpFreq.load();
    if (std::abs (fc - coilLpNow) > 1.0f) { coilLpNow = fc; coilLp.coefficients = dsp::IIR::Coefficients<float>::makeLowPass (sr, jmin (fc, (float) sr * 0.4f), 0.9f); }
    constexpr float mmPerUnit = 2080.0f;                                      // echelle : une DI a -6 dBFS en jeu fort = ~0,5 mm au-dessus du micro
    const float leak = std::exp (-MathConstants<float>::twoPi * 20.0f / (float) sr), gi = mmPerUnit / (float) sr, go = (float) sr / mmPerUnit;
    const float df = 1.0f / (0.015f * (float) sr);
    const auto& a = flux[fluxShown]; const auto& b = flux[fluxPrev];
    for (int i = 0; i < n; ++i)
    {
        disp1 = leak * disp1 + gi * x[i];
        float d = a.active ? a (disp1) : 0.0f;
        if (fluxFade < 1.0f) { fluxFade = jmin (1.0f, fluxFade + df); d = fluxFade * d + (1.0f - fluxFade) * (b.active ? b (disp1) : 0.0f); }
        const float v = (d - leak * lastDelta) * go; lastDelta = d;           // derivee exacte de l'integrateur : rien ne deborde dans le grave
        x[i] += coilLp.processSample (v);
    }
}

// Garde-souffle : quand le micro cible est plus brillant, la correction remonte aussi le souffle de la prise. Le plancher de bruit
// au-dessus de 4 kHz est suivi en continu ; des que les aigus de la guitare y retombent, la remontee se retire (et rien d'autre).
void CoilminesProcessor::guardHiss (const float* in, float* y, int n)
{
    const float boost = hfBoostDb.load();
    const float k2 = 1.0f - std::exp (-MathConstants<float>::twoPi * 2500.0f / (float) sr);
    const float kF = 1.0f - std::exp (-1.0f / (0.008f * (float) sr)), kS = 1.0f - std::exp (-1.0f / (0.120f * (float) sr));
    const int slotLen = (int) (0.5 * sr);                                     // plancher = minimum des 6 dernieres secondes (12 tranches)
    const float gA = 1.0f - std::exp (-1.0f / (0.003f * (float) sr)), gR = 1.0f - std::exp (-1.0f / (0.080f * (float) sr));
    const float minG = Decibels::decibelsToGain (-boost);
    for (int i = 0; i < n; ++i)
    {
        const float h = hfHp[1].processSample (hfHp[0].processSample (in[i])), p = h * h + 1e-14f;
        hfEnv += kF * (p - hfEnv); hfSlow += kS * (p - hfSlow);
        if (hfSlow > 1.0e-12f) hfCur = jmin (hfCur, hfSlow);                  // silence numerique ignore
        if (++hfCount >= slotLen)
        {
            hfCount = 0; if (hfCur < 1.0f) { hfMin[hfSlot] = hfCur; hfSlot = (hfSlot + 1) % 12; }
            hfCur = 1.0f; hfFloor = 4.0e-9f;                                  // jamais au-dessus de -84 dBFS : au-dela, c'est du jeu
            for (float v : hfMin) if (v > 0.0f) hfFloor = jmin (hfFloor, v);
        }
        const float r = hfEnv / hfFloor;                            // rapport signal / souffle (puissance)
        const float t = boost > 1.0f ? jlimit (0.0f, 1.0f, (r - 2.0f) / 8.0f) : 1.0f;      // de 3 a 10 dB au-dessus du souffle
        const float g = minG + (1.0f - minG) * t;
        hfGain += (g > hfGain ? gA : gR) * (g - hfGain);
        outLp += k2 * (y[i] - outLp);
        y[i] = outLp + hfGain * (y[i] - outLp);
    }
}

void CoilminesProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    handleMidi (midi);
    const int nIn = getTotalNumInputChannels();
    if (nIn == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    for (int c = jmax (nIn, nIn == 1 ? 2 : nIn); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;
    for (auto& r : ramps)
        if (r.active)
        {
            const int adv = jmin (r.left, n);
            r.value += r.step * (float) adv; r.left -= adv;
            if (r.left <= 0) { r.value = r.target; r.active = false; }
        }

    const int nCh = jmin (2, buffer.getNumChannels());
    float* x = buffer.getWritePointer (0);
    float inPk = 0.0f;
    for (int i = 0; i < n; ++i) inPk = jmax (inPk, std::abs (x[i]));
    pushPeak (inLevel, inPk);

    // ---- profil : l'entree (DI de la guitare) est copiee pour l'analyse ; le son passe normalement
    profiler.push (x, n);

    // ---- EARBUD : le plugin joue le balayage sur sa sortie (oreillette posee sur le micro) et enregistre son entree
    if (calState.load (std::memory_order_acquire) == calSweeping)
    {
        int idx = sweepIdx.load();
        for (int i = 0; i < n; ++i, ++idx)
        {
            if (idx < sweepLen) sweepRec[(size_t) idx] = x[i];
            const float sv = idx < sweepLen ? coil::sweepSample (sweepSpec, sr, idx) : 0.0f;
            for (int ch = 0; ch < nCh; ++ch) buffer.setSample (ch, i, sv);
        }
        sweepIdx = idx;
        sweepProgress = (float) jmin (1.0, (double) idx / jmax (1, sweepLen));
        if (idx >= sweepLen) { sweepDone = true; calState = calAnalysing; }
        pushPeak (outLevel, 0.0f);
        sampleClock += n;
        return;
    }

    // ---- traitement : aimant (legere non-linearite paire), convolution du modele, protection des crêtes
    const bool active = raw[rFs]->load() > 0.5f;
    const bool peak = raw[rPeak]->load() > 0.5f;
    if (dryBuf.getNumSamples() < n) dryBuf.setSize (1, n, false, false, true);
    dryBuf.copyFrom (0, 0, x, n);
    const float nlT = nlTarget.load();
    for (int i = 0; i < n; ++i)
    {
        nlAmount += 0.0005f * (nlT - nlAmount);
        const float y = x[i] + nlAmount * x[i] * x[i];
        // passe-haut 5 Hz : retire la composante continue creee par le terme pair
        const float hp = y - dcX + 0.99935f * dcY; dcX = y; dcY = hp;
        x[i] = hp;
    }
    applyFlux (x, n);
    {
        float* chans[1] = { x };
        dsp::AudioBlock<float> blk (chans, 1, (size_t) n);
        conv.process (dsp::ProcessContextReplacing<float> (blk));
    }
    const float* dry = dryBuf.getReadPointer (0);
    if (guardEnabled) guardHiss (dry, x, n);
    float outPk = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        bypassMix += ((active ? 1.0f : 0.0f) - bypassMix) * 0.0025f;          // fondu ~20 ms
        float y = dry[i] + bypassMix * (x[i] - dry[i]);
        if (peak && bypassMix > 0.0f)
        {
            const float t = 0.891f, a = std::abs (y);                          // -1 dBFS : genou doux
            if (a > t) y = std::copysign (t + (1.0f - t) * std::tanh ((a - t) / (1.0f - t)), y);
        }
        x[i] = y; outPk = jmax (outPk, std::abs (y));
    }
    if (nCh > 1) buffer.copyFrom (1, 0, x, n);
    pushPeak (outLevel, outPk);
    sampleClock += n;
}

//==============================================================================
// Presets
//==============================================================================
void CoilminesProcessor::applyPreset (const CoilPreset& p)
{
    setParamValue ("aBridge", (float) targetIndexOf (p.aBridge)); setParamValue ("aNeck", (float) targetIndexOf (p.aNeck));
    setParamValue ("bBridge", (float) targetIndexOf (p.bBridge)); setParamValue ("bNeck", (float) targetIndexOf (p.bNeck));
    setParamValue ("cBridge", (float) targetIndexOf (p.cBridge)); setParamValue ("cNeck", (float) targetIndexOf (p.cNeck));
    setParamValue ("voice", (float) p.voice); setParamValue ("morph", p.morph); setParamValue ("magnet", p.magnet);
    setParamValue ("body", p.body); setParamValue ("chime", p.chime); setParamValue ("output", p.output);
    setParamValue ("match", p.match ? 1.0f : 0.0f);
}

void CoilminesProcessor::applyFactoryPreset (int i)
{
    i = jlimit (0, getNumFactoryPresets() - 1, i);
    applyPreset (factoryPresets[(size_t) i]);
    setName (factoryPresets[(size_t) i].name, i);
}

void CoilminesProcessor::setCurrentProgram (int i)
{
    if (MessageManager::getInstance()->isThisTheMessageThread()) applyFactoryPreset (i);
    else pendingProgram = i;
}

File CoilminesProcessor::userPresetFolder()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
             .getChildFile (nhd::folderName()).getChildFile ("Coilmines").getChildFile ("User Presets");
}

StringArray CoilminesProcessor::userPresetNames() const
{
    StringArray names;
    for (const auto& f : userPresetFolder().findChildFiles (File::findFiles, false, "*.preset"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

static const char* const presetParamIds[] = { "aBridge", "aNeck", "bBridge", "bNeck", "cBridge", "cNeck", "voice", "morph", "magnet", "body", "chime", "output", "match", "peak" };

bool CoilminesProcessor::saveUserPreset (const String& nameIn)
{
    const auto name = File::createLegalFileName (nameIn.trim());
    if (name.isEmpty() || name.equalsIgnoreCase ("Default")) return false;
    auto dir = userPresetFolder(); dir.createDirectory();
    XmlElement x ("CoilminesPreset");
    x.setAttribute ("name", name);
    for (auto* id : presetParamIds) x.setAttribute (id, (double) plain (id));
    x.setAttribute ("catalogTargets", targetList().size());
    const bool ok = x.writeTo (dir.getChildFile (name + ".preset"));
    if (ok) setName (name, -1);
    return ok;
}

bool CoilminesProcessor::loadUserPreset (const String& name)
{
    auto x = XmlDocument::parse (userPresetFolder().getChildFile (name + ".preset"));
    if (x == nullptr) return false;
    // catalogue agrandi depuis l'enregistrement : l'ancien index « None » (= ancienne taille) redevient None
    const int oldSize = x->getIntAttribute ("catalogTargets", 57);
    for (auto* id : presetParamIds)
        if (x->hasAttribute (id))
        {
            float v = (float) x->getDoubleAttribute (id);
            if (String (id).endsWith ("Bridge") || String (id).endsWith ("Neck")) v = (float) migrateTargetIndex ((int) std::lround (v), oldSize);
            setParamValue (id, v);
        }
    setName (name, -1);
    return true;
}

bool CoilminesProcessor::deleteUserPreset (const String& name)
{
    const bool ok = userPresetFolder().getChildFile (name + ".preset").deleteFile();
    if (ok && presetName() == name && ! presetIsFactory()) { modified = true; ++presetCounter; }
    return ok;
}

void CoilminesProcessor::stepPreset (int delta)
{
    const auto users = userPresetNames();
    const int nf = getNumFactoryPresets(), total = nf + users.size();
    int cur = factoryIndex.load();
    if (cur < 0) { const int u = users.indexOf (presetName()); cur = u >= 0 ? nf + u : (delta > 0 ? -1 : 0); }
    const int next = ((cur + delta) % total + total) % total;
    if (next < nf) applyFactoryPreset (next); else loadUserPreset (users[next - nf]);
}

//==============================================================================
void CoilminesProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presetName(), nullptr);
    state.setProperty ("presetFactory", factoryIndex.load(), nullptr);
    state.setProperty ("presetModified", modified.load(), nullptr);
    state.setProperty ("uiSize", uiSizeIdx.load(), nullptr);
    state.setProperty ("guitar", guitarName(), nullptr);
    state.setProperty ("catalogTargets", targetList().size(), nullptr);
    for (int i = 0; i < numLearn; ++i) state.setProperty (String ("cc_") + learnDef (i).id, ccMap[i].load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void CoilminesProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = ValueTree::fromXml (*xml);
            for (int i = 0; i < numLearn; ++i) ccMap[i].store (jlimit (-1, 127, (int) state.getProperty (String ("cc_") + learnDef (i).id, -1)));
            uiSizeIdx = jlimit (-1, 2, (int) state.getProperty ("uiSize", -1));
            uiSizeIdx = -1;   // NINEHANDS_SIZE_SESSION : la fenetre rouvre a la taille par defaut du plugin (taille de l'instance gardee pendant la session seulement)
            apvts.replaceState (state);
            {   // catalogue agrandi (ex. Bare Knuckle 7 cordes en 1.8.5) : les micros ajoutes sont en fin de liste,
                // seul l'ancien « None » (index = ancienne taille) doit etre remis a None
                const int oldSize = (int) state.getProperty ("catalogTargets", 57);
                for (auto* id : { "aBridge", "aNeck", "bBridge", "bNeck", "cBridge", "cNeck" })
                {
                    const int v = roundToInt (plain (id)), m = migrateTargetIndex (v, oldSize);
                    if (m != v) setParamValue (id, (float) m);
                }
            }
            setName (state.getProperty ("presetName", "Default").toString(), (int) state.getProperty ("presetFactory", 0));
            modified = (bool) state.getProperty ("presetModified", false);
            // guitare du projet : rechargee si elle est enregistree et differente de la guitare active
            const String g = state.getProperty ("guitar", String()).toString();
            if (g.isNotEmpty() && g != guitarName() && guitarNames().contains (g)) loadGuitar (g);
            updateModel (true);
        }
}

AudioProcessorEditor* CoilminesProcessor::createEditor() { return new CoilminesEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CoilminesProcessor(); }
