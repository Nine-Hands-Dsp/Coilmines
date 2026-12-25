#pragma once
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "Layout.h"
#include "LayoutLabels.h"
#include "NineHandsMenu.h"
#include "NineHandsWindow.h"
#include "NHKnob.h"

//==============================================================================
// Tambour de selection : cylindre vertical centre sur la zone qui l'ouvre, molette puis clic, Entree / Echap.
//==============================================================================
//==============================================================================
class CoilminesEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CoilminesEditor (CoilminesProcessor&);
    ~CoilminesEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr float baseW = layout::frameW, baseH = layout::frameH;
    static constexpr int defaultH = 495, maxH = 1114;          // format double : 60 % = 495 (minimum), 100 % = 743, jusqu'a 150 %
    static constexpr int numSizes = 3;
    static constexpr int numWatch = 22;
    static int sizeHeight (int idx);
    void setScaledHeight (int h);
    void forceRenderScale (float sc) { forcedScale = sc; rebuildCaches (sc); }

    // outil de rendu : ouvrir le panneau de calibrage sur un onglet / injecter un resultat
    void openCalibration (int mode = -1) { closePicker (false); calOpen = true; if (mode >= 0) calMode = mode; repaint(); }
    void openPicker();
    // outil de test (tools/render) : clic simule en unites de la facade, zones reelles des boutons de l'ecran
    void pressAt (juce::Point<float> u);
    juce::Rectangle<float> debugRect (const juce::String& name) const;
    void clickAt (const juce::String& name) { pressAt (debugRect (name).getCentre()); pressedHit = {}; }
    bool isCalOpen() const { return calOpen; }
    bool isPickOpen() const { return pickOpen; }
    int pickBrandForTest() const { return pickBrand; }
    void setPickBrandForTest (int b) { pickBrand = b; pickFromSwitch = false; }
    juce::String pickBrandNameForTest() const { const auto gr = brandGroups(); return pickBrand < (int) gr.size() ? gr[(size_t) pickBrand].name : juce::String(); }
    juce::Rectangle<float> debugSwitchArea (int i) const { return switchArea (i); }
    bool statusShownForTest() const { return statusAlpha > 0.5f; }
    int calModeSel() const { return calMode; }
    int calPosSel() const { return calProfPos; }                                   // ecran de choix du micro cible (marques / modeles)
    void closePicker (bool keep);                        // keep = false : remet les micros d'avant (CANCEL)
    void pickerSelectBrand (int b) { pickBrand = b; pickScroll = 0; repaint(); }
    juce::PopupMenu buildContextMenu (int learnIdx = -1);
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    enum HitKind { hNone, hPresetPrev, hPresetName, hPresetNext, hPosUp, hPosDown, hMatch, hPeak, hVoice, hCal, hFsAB, hFsBypass, hTarget,
                   hCalGuitar, hCalSaveAs, hCalKeepAs, hCalPos, hCalMode, hCalStart, hCalNext, hCalCancel, hCalKeep, hCalRetry, hCalClose,
                   hCalOpen, hSwitch, hPickAll, hPickSet, hPickPos, hPickBrand, hPickModel, hPickCancel, hPickSelect };
    struct Hit { HitKind kind = hNone; int a = -1, b = 0; };
    Hit hitAt (juce::Point<float> u) const;
    int learnIndexForHit (const Hit&) const;

    void timerCallback() override;
    void useSoftwareRenderer();
    void askRepaint (juce::Rectangle<int> r);
    void askRepaintUnits (juce::Rectangle<float> r) { askRepaint (scaled (r)); }
    void rebuildCaches (float scale = 0.0f);
    float physicalScale() const;
    juce::Rectangle<int> scaled (juce::Rectangle<float> r) const;
    float unitScale() const { return (float) getHeight() / baseH; }

    juce::Path textPath (const juce::String& s, float em, bool bold, float track, int anchor, float rot = 0.0f) const;
    void buildPrint();
    void addText (const juce::String& s, float em, float x, float y, juce::Colour c, float track = 0.06f, int anchor = 0, bool bold = true, float rot = 0.0f);
    void drawText (juce::Graphics&, const juce::String& s, float em, float x, float y, juce::Colour c, float track, int anchor, bool bold = true);

    void drawScreen (juce::Graphics&);
    void drawCurve (juce::Graphics&, const std::vector<double>& f, const std::vector<double>& db, juce::Rectangle<float> area, float range,
                    juce::Colour c, bool dashed, bool glow, bool dotted = false);
    void drawCalibration (juce::Graphics&);
    void drawPresetBar (juce::Graphics&);
    void drawFacade (juce::Graphics&);
    void drawReadouts (juce::Graphics&);

    // panneau de calibrage
    juce::Rectangle<float> profCardRect (int m) const;
    juce::Rectangle<float> guitarPillRect() const;
    juce::Rectangle<float> saveAsRect() const;
    void askSaveGuitarAs (bool keepProfileFirst);
    juce::PopupMenu buildGuitarMenu (int base) const;
    void handleGuitarMenu (int item);
    void askGuitarName (const juce::String& title, const juce::String& initial, std::function<void (const juce::String&)> done);
    juce::Rectangle<float> profButtonRect (int b) const;     // 0 START, 1 NEXT STEP, 2 CANCEL, 3 KEEP, 4 RETRY

    void showContextMenu (int learnIdx);
    void showPresetMenu();
    void stepPreset (int delta);
    juce::String buildPresetLine() const;
    void toggleParam (const char* id);
    void setChoice (const char* id, int idx);
    juce::String statusText (const juce::String& id) const;
    void showStatus (const juce::String& id);
    void showMessage (const juce::String& s, double ms = 2500.0);

    CoilminesProcessor& proc;
    NineHandsMenu::MenuLnf menuLnf;
    NineHandsWindow::HostLock hostLock;
    NineHandsWindow::SizeKeeper sizeKeeper;
    NineHandsPresets::Menus userPresets { proc.presets, *this, [this] (const juce::String& s) { showMessage (s.toUpperCase(), 1800); lastPresetCounter = proc.presetCounter.load(); } };
    juce::Typeface::Ptr boldFace, medFace, orbFace;
    juce::Image plate, plateScaled, glass, glassScaled;           // skin rouge : plaque complete et reflets des ecrans
    juce::Image lblOn[24], lblOff[24];
    int labelIndex (const juce::String& id) const;
    juce::Rectangle<float> switchArea (int i) const, switchRowArea() const, buttonArea (int b) const;
    juce::Image switchImg[5][3], btnImg[2][3], btnLed[2], fsImg[2][2], fsLed[2], arrowImg[2];
    std::unique_ptr<juce::Drawable> logo;

    struct PrintItem { juce::Path path; juce::Colour col; };
    std::vector<PrintItem> print;
    juce::Path emblem;

    std::vector<std::unique_ptr<nh::Knob>> knobs;

    int cacheW = 0, cacheH = 0, resizeSettle = 0;
    float cacheScale = 0.0f, forcedScale = 0.0f;
    void* lastPeer = nullptr;
    double lastPaintMs = 0, repaintAskedMs = 0, lastScaleCheckMs = 0, lastRendererCheckMs = 0;

    float lastVals[numWatch] {};
    int lastPresetCounter = -1, lastDispRev = -1, lastCalState = -1;
    juce::String presetLine, statusLine;
    juce::String drawnStatusLine;   // texte de la ligne d'état au dernier dessin
    double statusUntil = 0;
    float statusAlpha = 0, drawnStatus = -1;
    int ageIn = 0, ageOut = 0;
    float heldIn = 0, heldOut = 0, vuIn = 0, vuOut = 0, drawnVuIn = -1, drawnVuOut = -1, fsLevel = 0, abLevel = 0, drawnFs = -1, drawnAB = -1, drawnProg = -1;
    int hoverPreset = 0, glowPercent = 100;
    Hit pressedHit;
    int lastMidi = 0, midiFlash = 0;

    int lastAbc = -1; double abFlashUntil = 0;
    bool lastLive = true;
    bool calOpen = false; int calProfPos = 1, calMode = 1, lastProfTick = -1;

    // ecran de choix du micro cible : marques a gauche, modeles a droite
    struct BrandGroup { juce::String name; juce::Array<int> items; };   // items = index dans targetList()
    std::vector<BrandGroup> brandGroups() const;
    bool pickupPassesFilters (int targetIdx, int mask = 7) const;
    mutable int filterMask = 7;                          // filtres reellement appliques (un filtre qui viderait la liste est ignore)
    void pickerSync();
    bool pickFromSwitch = false;
    int lastPickerPz = -1;           // derniere position du selecteur Pickup vue par l'ecran de choix
    bool pickKeepBrand = false;      // selecteur Pickup : rester dans la marque parcourue
    mutable juce::String pickBrandName;
    bool pickBoth() const { return juce::roundToInt (proc.plain ("position")) == 1; }   // Pickup 1+2 : chevalet et manche listes
    void drawPicker (juce::Graphics&);
    juce::Rectangle<float> calOpenRect() const;          // bouton CALIBRATE de l'ecran principal
    juce::Rectangle<float> calCloseRect() const;         // bouton CLOSE du panneau de calibrage
    juce::Rectangle<float> pickRect (int part, int i = 0) const;
    const char* pickSlotId() const;
    int pickVisibleRows() const;
    bool pickOpen = false; int pickSet = 0, pickPos = 1, pickBrand = 0, pickScroll = 0;
    int pickSaved[7] = {};                               // 6 emplacements + jeu actif a l'ouverture (CANCEL)
    static constexpr const char* pickIds[6] = { "aBridge", "aNeck", "bBridge", "bNeck", "cBridge", "cNeck" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoilminesEditor)
};
