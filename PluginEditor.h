#pragma once
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "Layout.h"
#include "NineHandsMenu.h"
#include "NineHandsWindow.h"
#include "NHKnob.h"

//==============================================================================
// Tambour de selection : cylindre vertical centre sur la zone qui l'ouvre, molette puis clic, Entree / Echap.
//==============================================================================
class DrumSelector : public juce::Component
{
public:
    DrumSelector (juce::StringArray items, int current, juce::Rectangle<float> anchor, juce::Colour accent, juce::Typeface::Ptr face,
                  std::function<void (int)> onChoose);
    void paint (juce::Graphics&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void()> onClose;
    float unit = 1.0f;
private:
    juce::Rectangle<float> box() const;
    void choose();
    juce::StringArray items; int sel; float scroll; juce::Rectangle<float> anchor; juce::Colour accent; juce::Typeface::Ptr face;
    std::function<void (int)> onChoose;
    float dragY0 = 0, scroll0 = 0; bool dragged = false;
};

//==============================================================================
class CoilminesEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CoilminesEditor (CoilminesProcessor&);
    ~CoilminesEditor() override;

    void paint (juce::Graphics&) override;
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
    static constexpr int numWatch = 16;
    static int sizeHeight (int idx);
    void setScaledHeight (int h);
    void forceRenderScale (float sc) { forcedScale = sc; rebuildCaches (sc); }

    // outil de rendu : ouvrir le panneau de calibrage sur un onglet / injecter un resultat
    void openCalibration (int tab, int mode = -1) { calOpen = true; calTab = tab; if (mode >= 0) calMode = mode; repaint(); }
    juce::PopupMenu buildContextMenu (int learnIdx = -1);

private:
    enum HitKind { hNone, hPresetPrev, hPresetName, hPresetNext, hPosUp, hPosDown, hMatch, hPeak, hVoice, hCal, hFsAB, hFsBypass, hTarget,
                   hCalTab, hCalGuitar, hCalRow, hCalArrow, hCalPos, hCalMode, hCalStart, hCalNext, hCalCancel, hCalKeep, hCalRetry, hCalClose };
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
                    juce::Colour c, bool dashed, bool glow);
    void drawCalibration (juce::Graphics&);
    void drawPresetBar (juce::Graphics&);
    void drawControls (juce::Graphics&);
    void drawFootRing (juce::Graphics&, juce::Point<float> c, float level, bool pressed);

    // panneau de calibrage
    juce::Rectangle<float> calRowRect (int row) const;
    void stepCalValue (int row, int dir);
    juce::String calValueText (int row) const;
    juce::Rectangle<float> profCardRect (int m) const;
    juce::Rectangle<float> guitarPillRect() const;
    juce::PopupMenu buildGuitarMenu (int base) const;
    void handleGuitarMenu (int item);
    void askGuitarName (const juce::String& title, const juce::String& initial, std::function<void (const juce::String&)> done);
    juce::Rectangle<float> profButtonRect (int b) const;     // 0 START, 1 NEXT STEP, 2 CANCEL, 3 KEEP, 4 RETRY

    void showContextMenu (int learnIdx);
    void showPresetMenu();
    void askSavePreset();
    void openTargetDrum();
    void toggleParam (const char* id);
    void setChoice (const char* id, int idx);
    juce::String statusText (const juce::String& id) const;
    void showStatus (const juce::String& id);
    void showMessage (const juce::String& s, double ms = 2500.0);

    CoilminesProcessor& proc;
    NineHandsMenu::MenuLnf menuLnf;
    NineHandsWindow::HostLock hostLock;
    juce::Typeface::Ptr boldFace, medFace;
    juce::Image background, bgScaled, togUp, togMid, togDn, keyUp, keyDn, calUp, calDn;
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
    double statusUntil = 0;
    float statusAlpha = 0, drawnStatus = -1;
    float vuIn = 0, vuOut = 0, drawnVuIn = -1, drawnVuOut = -1, fsLevel = 0, abLevel = 0, drawnFs = -1, drawnAB = -1, drawnProg = -1;
    int hoverPreset = 0, glowPercent = 100;
    Hit pressedHit;
    std::unique_ptr<DrumSelector> drum;
    int lastMidi = 0, midiFlash = 0;

    bool calOpen = false; int calTab = 0, calProfPos = 1, calMode = 1, lastProfTick = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoilminesEditor)
};
