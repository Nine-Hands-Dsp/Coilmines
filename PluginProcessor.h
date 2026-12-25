#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include "CoilEngine.h"
#include "GuitarProfiler.h"
#include "NineHandsPresets.h"
#include "NineHandsSize.h"

//==============================================================================
// COILMINES (NINE HANDS | DSP) - modelisation de micros de guitare.
// Le micro cible remplace le micro d'origine A LA MEME PLACE : l'inverseur POSITION suit le selecteur de la guitare
// (manche, milieu = les deux micros en parallele, chevalet). Deux jeux de micros cibles A / B (footswitch A/B).
// Voir README.md, CoilEngine.h et tools/catalog/MODELE_SCIENTIFIQUE_COILMINES.md.
//==============================================================================

struct CoilPreset
{
    const char* name;
    const char* aBridge; const char* aNeck; const char* bBridge; const char* bNeck;
    int voice; float morph, magnet, body, chime, output; bool match;
    const char* cBridge = nullptr; const char* cNeck = nullptr;   // jeu C (None par defaut)
};

class CoilminesProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    CoilminesProcessor();
    ~CoilminesProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Coilmines"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    // ---------------- catalogue ----------------
    static const juce::Array<int>& targetList();               // indices du catalogue proposes comme cibles
    static juce::String pickupLabel (int catIndex, bool withPos = true);
    static int targetIndexOf (const char* id);                  // position dans targetList() ; "NONE" -> noneIndex()
    static int noneIndex() { return targetList().size(); }
    static int migrateTargetIndex (int idx, int oldSize);   // ancien catalogue plus petit : son « None » redevient None
    // apercu de l'ecran de choix : reponse (dB, 0 a 500 Hz) d'un micro du catalogue (-1 = micro d'origine) monte dans la guitare
    std::vector<double> pickupCurve (int catIndex, int position, const std::vector<double>& freqs) const;

    // ---------------- presets ----------------
    static int getNumFactoryPresets();
    static const CoilPreset& getFactoryPreset (int i);
    int getNumPrograms() override { return getNumFactoryPresets(); }
    int getCurrentProgram() override { return juce::jmax (0, currentPreset.load()); }
    void setCurrentProgram (int i) override;
    const juce::String getProgramName (int i) override { return getFactoryPreset (i).name; }
    void changeProgramName (int, const juce::String&) override {}
    void applyFactoryPreset (int i);
    void applyPreset (const CoilPreset& p);      // aussi utilise par l'outil de test (jeux de micros)
    static bool isPresetParam (const juce::String& id);          // reglage enregistre dans les presets (ni bypass, ni guitare, ni ecoute)
    void markModified() { currentPreset = NineHandsPresets::editedIndex; }       // son nom reste affiche, suivi de « * »
    std::atomic<int> currentPreset { 0 };                        // 0 = Default, puis userIndex / editedIndex de NineHandsPresets.h
    std::atomic<int> presetCounter { 0 };                        // +1 a chaque preset charge
    void writePreset (juce::XmlElement&) const;        // presets du dossier choisi (NineHandsPresets.h)
    void readPreset (const juce::XmlElement&);
    NineHandsPresets::Library presets { JucePlugin_Name, [this] (juce::XmlElement& x) { writePreset (x); }, [this] (const juce::XmlElement& x) { readPreset (x); },
                                        [this] { currentPreset = NineHandsPresets::userIndex; ++presetCounter; }, [] (NineHandsPresets::Library& l) { importOldPresets (l); } };
    static void importOldPresets (NineHandsPresets::Library&);   // presets d'avant : dossier « User Presets » des reglages

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParamValue (const juce::String& id, float plain);
    float plain (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    // ---------------- MIDI Learn ----------------
    enum LearnType { learnContinuous, learnToggle, learnSelector, learnFootswitch };
    struct LearnDef { const char* id; const char* name; int type; };
    static constexpr int numLearn = 12;
    static const LearnDef& learnDef (int i);
    static int learnIndexOf (const juce::String& id);
    std::atomic<int> ccMap[numLearn];
    std::atomic<int> learnTarget { -1 }, lastLearned { -1 };
    void resetMidiMap() { for (auto& c : ccMap) c.store (-1); }
    std::atomic<int> midiCounter { 0 };

    // ---------------- etat affiche ----------------
    std::atomic<float> inLevel { -1.0f }, outLevel { -1.0f };   // crete depuis la derniere lecture ; -1 : aucun bloc recu
    static void pushPeak (std::atomic<float>& a, float pk) { float c = a.load (std::memory_order_relaxed); while (pk > c && ! a.compare_exchange_weak (c, pk, std::memory_order_relaxed)) {} }
    NineHandsSize::OwnSize ownSize;          // taille choisie pour cette fenêtre, enregistrée avec le projet
    struct Display
    {
        std::vector<double> freqs, db, dbOther, dbOther2;     // courbe active, jeux suivants (pointilles)
        juce::String source, target, other, other2, position, sourceState;
        int set = 0;
        bool voiceUsed = false, calibrated = false; int revision = 0;
    };
    const Display& display() const { return disp; }      // thread de messages seulement

    // ---------------- calibrage ----------------
    struct Calibration
    {
        double dcrBridge = 12.0, dcrNeck = 12.0;            // kOhm (multimetre)
        double potK = 500.0, inputK = 1000.0, cableM = 3.0; // potards (k), entree Hi-Z (k), cable (m)
        bool measured[2] { false, false };                  // 0 manche, 1 chevalet : micro profile par ecoute
        double L[2] { 0, 0 }, C[2] { 0, 0 }, Rp[2] { 0, 0 }, fit[2] { 0, 0 };
        double ceilHz[2] { 20000, 20000 };                  // au-dela : plus que du bruit dans la DI
        int method[2] { -1, -1 };                           // 0 QUICK, 1 STANDARD, 2 EXPERT
        int confidence[2] { 0, 0 };
        juce::String name { "Spira T-407" };                // nom de la guitare (profil enregistre)
    };
    Calibration calibration() const { const juce::ScopedLock sl (calLock); return cal; }
    void setCalibration (const Calibration& c);
    bool saveCalibrationFile() const;                        // reutilisable dans les autres projets
    bool loadCalibrationFile();
    static juce::File calibrationFile();

    // ---------------- guitares enregistrees (un fichier par guitare, nomme) ----------------
    static juce::File guitarFolder();
    static juce::StringArray guitarNames();
    bool saveGuitarAs (const juce::String& name);            // enregistre le calibrage actuel sous ce nom (devient la guitare active)
    bool loadGuitar (const juce::String& name);
    bool deleteGuitar (const juce::String& name);
    bool renameGuitar (const juce::String& newName);
    void newGuitar (const juce::String& name);               // valeurs par defaut, sans profil
    juce::String guitarName() const { return calibration().name; }

    // ---------------- profil de guitare (touche CAL) ----------------
    enum CalState { calIdle, calListening, calAnalysing, calDone, calFailed, calSweeping };
    static constexpr int modeEarbud = 3;                     // mode 3 : balayage par une oreillette posee sur le micro
    std::atomic<int> calState { calIdle };
    void startProfile (int position, int mode);              // position : 0 manche, 1 chevalet ; mode : 0 QUICK, 1 STANDARD, 2 EXPERT, 3 EARBUD
    std::atomic<float> sweepProgress { 0.0f };
    coil::SweepSpec sweepSpec;
    void nextProfileStep() { profiler.nextStep(); }
    void cancelProfile();
    void acceptProfile();                                    // garde le profil comme micro d'origine
    coil::ProfileResult lastProfile() const { const juce::ScopedLock sl (calLock); return profResult; }
    int profilePosition() const { return profPos; }
    coil::Profiler profiler;

private:
    void timerCallback() override;
    void handleMidi (juce::MidiBuffer&);
    void queueParam (int learnIdx, float norm01);
    void updateModel (bool force);
    coil::Slot sourceSlot (int position) const;
    coil::Slot targetSlot (int position, int set) const;
    coil::GuitarSetup guitarSetup (int position = -1) const;

    juce::dsp::Convolution conv;
    coil::MinPhaseDesigner designer;
    double sr = 48000.0; int maxBlock = 512;
    juce::AudioBuffer<float> dryBuf;
    float dcX = 0, dcY = 0, bypassMix = 1.0f, nlAmount = 0.0f;
    std::atomic<float> nlTarget { 0.0f };                    // moteur 1.9 seulement
    // aimant (2.0) : tables calculees sur le thread de messages, lues par le thread audio (trois tampons, jamais de verrou)
    coil::FluxTable flux[3]; std::atomic<int> fluxIdx { 0 }; int fluxShown = 0, fluxPrev = 0; float fluxFade = 1.0f;
    float disp1 = 0, lastDelta = 0; juce::dsp::IIR::Filter<float> coilLp;
    std::atomic<float> coilLpFreq { 2300.0f }; float coilLpNow = 0;
    void applyFlux (float* x, int n);
    // garde-souffle : les aigus ajoutes se retirent quand il ne reste que le souffle de la prise
    std::atomic<float> hfBoostDb { 0.0f }; juce::dsp::IIR::Filter<float> hfHp[2]; float hfEnv = 0, hfSlow = 0, hfFloor = 1.0e-12f, hfMin[12] {}, hfCur = 1.0f, hfGain = 1.0f, outLp = 0; int hfCount = 0, hfSlot = 0;
    void guardHiss (const float* in, float* y, int n);
public:
    bool guardEnabled = true;                                // coupe par l'outil de mesure seulement
private:
    juce::String modelKey; double lastModelMs = 0;
    Display disp;

    juce::RangedAudioParameter* learnParam[numLearn] {};
    std::atomic<float> pendingValue[numLearn];
    std::atomic<bool>  pendingSet[numLearn];
    int prevCC[numLearn] {};
    struct Ramp { bool active = false; float value = 0, target = 0, step = 0; int left = 0; juce::int64 lastTime = 0; int msb = -1; float lo = 1, hi = 0; };
    Ramp ramps[numLearn];
    juce::int64 sampleClock = 0;
    std::atomic<int> pendingProgram { -1 };

    // calibrage
    juce::CriticalSection calLock;
    Calibration cal; int calRevision = 0;
    coil::ProfileResult profResult;
    int profPos = 1;
    std::vector<float> sweepRec; std::atomic<int> sweepIdx { 0 }; int sweepLen = 0;
    std::atomic<bool> sweepDone { false };
    std::unique_ptr<juce::Thread> analyser;

    std::atomic<float>* raw[24] {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoilminesProcessor)
};
