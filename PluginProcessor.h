#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include "CoilEngine.h"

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
    static int targetIndexOf (const char* id);                  // position dans targetList()

    // ---------------- presets ----------------
    static int getNumFactoryPresets();
    static const CoilPreset& getFactoryPreset (int i);
    int getNumPrograms() override { return getNumFactoryPresets(); }
    int getCurrentProgram() override { return juce::jmax (0, factoryIndex.load()); }
    void setCurrentProgram (int i) override;
    const juce::String getProgramName (int i) override { return getFactoryPreset (i).name; }
    void changeProgramName (int, const juce::String&) override {}
    void applyFactoryPreset (int i);
    static juce::File userPresetFolder();
    juce::StringArray userPresetNames() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    void stepPreset (int delta);
    juce::String presetName() const { const juce::ScopedLock sl (nameLock); return currentName; }
    bool presetIsFactory() const { return factoryIndex.load() >= 0; }
    bool presetIsModified() const { return modified.load(); }
    void markModified() { modified = true; ++presetCounter; }
    std::atomic<int> presetCounter { 0 };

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
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f };
    std::atomic<int> uiSizeIdx { -1 }, uiHeight { 0 };
    struct Display
    {
        std::vector<double> freqs, db, dbOther;     // courbe active, courbe de l'autre jeu (pointilles)
        juce::String source, target, other, position, sourceState;
        bool voiceUsed = false, calibrated = false; int revision = 0;
    };
    const Display& display() const { return disp; }      // thread de messages seulement

    // ---------------- calibrage ----------------
    struct Calibration
    {
        double dcrBridge = 12.0, dcrNeck = 12.0;            // kOhm (multimetre)
        double potK = 500.0, inputK = 1000.0, cableM = 3.0; // potards (k), entree Hi-Z (k), cable (m)
        bool measured[2] { false, false };                  // 0 manche, 1 chevalet
        double L[2] { 0, 0 }, C[2] { 0, 0 }, Rp[2] { 0, 0 }, fit[2] { 0, 0 };
    };
    Calibration calibration() const { const juce::ScopedLock sl (calLock); return cal; }
    void setCalibration (const Calibration& c);
    bool saveCalibrationFile() const;                        // reutilisable dans les autres projets
    bool loadCalibrationFile();
    static juce::File calibrationFile();

    enum CalState { calIdle, calRunning, calAnalysing, calDone, calFailed };
    std::atomic<int> calState { calIdle };
    std::atomic<float> calProgress { 0.0f };
    void startSweep (int position);                          // 0 manche, 1 chevalet
    void cancelSweep();
    coil::CalResult lastCalResult() const { const juce::ScopedLock sl (calLock); return calResult; }
    int sweepPosition() const { return sweepPos; }
    void acceptSweep();                                      // garde la mesure comme micro d'origine
    coil::SweepSpec sweepSpec;

private:
    void timerCallback() override;
    void handleMidi (juce::MidiBuffer&);
    void queueParam (int learnIdx, float norm01);
    void applyPreset (const CoilPreset& p);
    void updateModel (bool force);
    coil::Slot sourceSlot (int position) const;
    coil::Slot targetSlot (int position, bool setB) const;
    coil::GuitarSetup guitarSetup() const;

    juce::dsp::Convolution conv;
    coil::MinPhaseDesigner designer;
    double sr = 48000.0; int maxBlock = 512;
    juce::AudioBuffer<float> dryBuf;
    float dcX = 0, dcY = 0, bypassMix = 1.0f, nlAmount = 0.0f;
    std::atomic<float> nlTarget { 0.0f };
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

    std::atomic<int> factoryIndex { 0 };
    std::atomic<bool> modified { false };
    juce::String currentName { "Nazgul 7 Metal" };
    juce::CriticalSection nameLock;
    void setName (const juce::String& n, int factory) { { const juce::ScopedLock sl (nameLock); currentName = n; } factoryIndex = factory; modified = false; ++presetCounter; }

    // calibrage
    juce::CriticalSection calLock;
    Calibration cal; int calRevision = 0;
    coil::CalResult calResult;
    std::vector<float> sweepRec; std::atomic<int> sweepIdx { 0 }; int sweepLen = 0, sweepPos = 1;
    std::unique_ptr<juce::Thread> analyser;

    std::atomic<float>* raw[24] {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoilminesProcessor)
};
