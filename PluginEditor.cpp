#include "PluginEditor.h"
#include "NineHandsStatusText.h"
#include "BinaryData.h"
#include "WigaWindowSize.h"
#include "NineHandsGlow.h"

using namespace juce;

namespace
{
    // design 1 « Noir & cuivre »
    // ecran : blanc chaud (ancien ambre) avec touches rouges, accorde a la facade rouge pailletee et a ses LED blanches
    const Colour amber (0xfff2ece6), redAcc (0xffff4b3e), white (0xffebebee);
    Image png (const void* d, int n) { return ImageCache::getFromMemory (d, n); }
    Rectangle<float> centred (Point<float> c, float w, float h) { return { c.x - w * 0.5f, c.y - h * 0.5f, w, h }; }

    const char* const watchIds[CoilminesEditor::numWatch] = { "position", "aBridge", "aNeck", "bBridge", "bNeck", "cBridge", "cNeck", "abc", "voice",
                                                              "morph", "magnet", "body", "chime", "output", "match", "peak", "footswitch", "midiFsMode",
                                                              "fStrings", "fCoil", "fActive", "fOn" };
    // selecteurs de la facade : parametre et nombre de positions (haut -> bas)
    const char* const switchParam[5] = { "fStrings", "fCoil", "position", "fActive", "voice" };
    const int switchPositions[5] = { 2, 2, 3, 2, 3 };
    // position visuelle (0 = haut) <-> valeur du parametre ; Pickup inverse : haut = Pickup 1 = chevalet (position 2)
    int valueForSwitch (int i, int visual) { return i == 2 ? 2 - visual : visual; }
    int visualForSwitch (int i, int value) { return i == 2 ? 2 - value : value; }
    const char* const knobLabels[5] = { "MORPH", "MAGNET", "BODY", "CHIME", "OUTPUT" };

    // grille de l'ecran
    Rectangle<float> graphArea() { const auto s = layout::screen; return { s.getX() + 26, s.getY() + 112, s.getWidth() - 52, s.getHeight() - 158 }; }

    // panneau de calibrage : lignes de l'onglet GUITAR
}

//==============================================================================
// EDITEUR
//==============================================================================
CoilminesEditor::CoilminesEditor (CoilminesProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    plate = png (BinaryData::plate_png, BinaryData::plate_pngSize);
    glass = png (BinaryData::screens_glass_overlay_png, BinaryData::screens_glass_overlay_pngSize);
    {
        const char* names[5] = { "strings", "coil", "pickup", "active", "voice" };
        const char* st[3] = { "top", "mid", "bottom" };
        for (int i = 0; i < 5; ++i)
            for (int k = 0; k < 3; ++k)
            {
                int sz = 0;
                const String res = "switch_" + String (names[i]) + "_" + st[k] + "_png";
                if (auto* d = BinaryData::getNamedResource (res.toRawUTF8(), sz)) switchImg[i][k] = png (d, sz);
            }
        btnImg[0][0] = png (BinaryData::btn_match_off_png, BinaryData::btn_match_off_pngSize);
        btnImg[0][1] = png (BinaryData::btn_match_down_png, BinaryData::btn_match_down_pngSize);
        btnImg[0][2] = png (BinaryData::btn_match_on_png, BinaryData::btn_match_on_pngSize);
        btnLed[0]    = png (BinaryData::btn_match_led_png, BinaryData::btn_match_led_pngSize);
        btnImg[1][0] = png (BinaryData::btn_peak_off_png, BinaryData::btn_peak_off_pngSize);
        btnImg[1][1] = png (BinaryData::btn_peak_down_png, BinaryData::btn_peak_down_pngSize);
        btnImg[1][2] = png (BinaryData::btn_peak_on_png, BinaryData::btn_peak_on_pngSize);
        btnLed[1]    = png (BinaryData::btn_peak_led_png, BinaryData::btn_peak_led_pngSize);
        fsImg[0][0] = png (BinaryData::fs_bypass_up_png, BinaryData::fs_bypass_up_pngSize);
        fsImg[0][1] = png (BinaryData::fs_bypass_down_png, BinaryData::fs_bypass_down_pngSize);
        fsLed[0]    = png (BinaryData::fs_bypass_led_png, BinaryData::fs_bypass_led_pngSize);
        fsImg[1][0] = png (BinaryData::fs_ab_up_png, BinaryData::fs_ab_up_pngSize);
        fsImg[1][1] = png (BinaryData::fs_ab_down_png, BinaryData::fs_ab_down_pngSize);
        fsLed[1]    = png (BinaryData::fs_ab_led_png, BinaryData::fs_ab_led_pngSize);
        for (int i = 0; i < (int) std::size (layout::labels) && i < 24; ++i)
        {
            int sz = 0;
            if (auto* d = BinaryData::getNamedResource (("lbl_" + String (layout::labels[i].id) + "_on_png").toRawUTF8(), sz)) lblOn[i] = png (d, sz);
            if (auto* d = BinaryData::getNamedResource (("lbl_" + String (layout::labels[i].id) + "_off_png").toRawUTF8(), sz)) lblOff[i] = png (d, sz);
        }
        arrowImg[0] = png (BinaryData::arrow_left_png, BinaryData::arrow_left_pngSize);
        arrowImg[1] = png (BinaryData::arrow_right_png, BinaryData::arrow_right_pngSize);
    }
    boldFace = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    medFace  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
    orbFace  = Typeface::createSystemTypefaceFor (BinaryData::Orbitron_ttf, BinaryData::Orbitron_ttfSize);
    if (auto xml = XmlDocument::parse (String::fromUTF8 (BinaryData::NineHandsLogoWhite_svg, BinaryData::NineHandsLogoWhite_svgSize)))
        logo = Drawable::createFromSVG (*xml);
    menuLnf.f = { medFace, medFace, boldFace };
    setLookAndFeel (&menuLnf);
    glowPercent = NineHandsGlow::percent (JucePlugin_Name);

    // potards du skin : seule la couronne tourne ; centre brosse, ombre et occlusion sont dans la plaque
    for (const auto& kp : layout::knobs)
    {
        nh::Knob::Layers L;
        int sz = 0;
        if (auto* d = BinaryData::getNamedResource (("knob_" + String (kp.id) + "_crown_png").toRawUTF8(), sz)) L.crown = png (d, sz);
        if (auto* d = BinaryData::getNamedResource (("knob_" + String (kp.id) + "_highlight_png").toRawUTF8(), sz)) L.highlight = png (d, sz);
        auto* prm = proc.apvts.getParameter (kp.id);
        jassert (prm != nullptr);
        auto k = std::make_unique<nh::Knob> (*prm, L);
        const String pid (kp.id);
        k->onRightClick = [this, pid] (const MouseEvent&) { showContextMenu (CoilminesProcessor::learnIndexOf (pid)); };
        k->onUserChange = [this, pid] { showStatus (pid); };
        k->setInterceptsMouseClicks (true, false);
        addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
    }
    for (int i = 0; i < numWatch; ++i) lastVals[i] = proc.plain (watchIds[i]);

    const int defaultW = roundToInt ((float) defaultH * baseW / baseH);
    setResizable (true, true);
    setResizeLimits (defaultW, defaultH, roundToInt ((float) maxH * baseW / baseH), maxH);
    hostLock.setLimits (defaultW, defaultH, roundToInt ((float) maxH * baseW / baseH), maxH);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setOpaque (true);
    const int startH = sizeHeight (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiSizeIdx.load(), numSizes));
    setSize (roundToInt ((float) jlimit (defaultH, maxH, startH) * baseW / baseH), jlimit (defaultH, maxH, startH));
    rebuildCaches();
    startTimerHz (30);
}

CoilminesEditor::~CoilminesEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

int CoilminesEditor::sizeHeight (int idx)
{
    const int h[numSizes] = { defaultH, 557, 743 };     // 60 / 75 / 100 %
    return h[jlimit (0, numSizes - 1, idx)];
}

void CoilminesEditor::setScaledHeight (int h)
{
    h = jlimit (defaultH, maxH, h);
    setSize (roundToInt ((float) h * baseW / baseH), h);
    hostLock.enforce();
}

Rectangle<int> CoilminesEditor::scaled (Rectangle<float> r) const
{
    return r.transformedBy (AffineTransform::scale (unitScale())).getSmallestIntegerContainer().expanded (1);
}

float CoilminesEditor::physicalScale() const
{
    if (forcedScale > 0.0f) return forcedScale;
    return jlimit (1.0f, 4.0f, (float) Component::getApproximateScaleFactorForComponent (this));
}

void CoilminesEditor::resized()
{
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const auto& k = layout::knobs[i];
        const float side = k.r * 2.0f;           // sprites 280 px = 70 unites
        knobs[i]->setBounds ((Rectangle<float> (k.x - side * 0.5f, k.y - side * 0.5f, side, side) * unitScale()).toNearestInt());
    }
    resizeSettle = 4;
}

void CoilminesEditor::rebuildCaches (float sc)
{
    if (sc <= 0.0f) sc = cacheScale > 0.0f ? cacheScale : physicalScale();
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    if (w == cacheW && h == cacheH && std::abs (sc - cacheScale) < 0.01f && plateScaled.isValid()) return;
    cacheW = w; cacheH = h; cacheScale = sc;
    const int pw = roundToInt ((float) w * sc), ph = roundToInt ((float) h * sc);
    plateScaled = pw >= plate.getWidth() ? plate : plate.rescaled (pw, ph, Graphics::highResamplingQuality);
    glassScaled = pw >= glass.getWidth() ? glass : glass.rescaled (pw, ph, Graphics::highResamplingQuality);
    repaint();
}

//==============================================================================
// Serigraphie vectorielle (Poppins) : chemins en unites du plugin
//==============================================================================
Path CoilminesEditor::textPath (const String& s, float em, bool bold, float track, int anchor, float rot) const
{
    const Font font (FontOptions (bold ? boldFace : medFace).withPointHeight (em));
    const float tr = track * em;
    float total = 0.0f;
    for (int i = 0; i < s.length(); ++i) total += GlyphArrangement::getStringWidth (font, String::charToString (s[i])) + (i > 0 ? tr : 0.0f);
    const float base = (font.getAscent() - font.getDescent()) * 0.5f;
    GlyphArrangement ga;
    float x = anchor == 0 ? -total * 0.5f : (anchor == 1 ? 0.0f : -total);
    for (int i = 0; i < s.length(); ++i)
    {
        const String ch = String::charToString (s[i]);
        ga.addLineOfText (font, ch, x, base);
        x += GlyphArrangement::getStringWidth (font, ch) + tr;
    }
    Path p; ga.createPath (p);
    if (rot != 0.0f) p.applyTransform (AffineTransform::rotation (-rot * MathConstants<float>::pi / 180.0f));
    return p;
}

void CoilminesEditor::addText (const String& s, float em, float x, float y, Colour c, float track, int anchor, bool bold, float rot)
{
    auto p = textPath (s, em, bold, track, anchor, rot);
    p.applyTransform (AffineTransform::translation (x, y));
    for (auto& it : print) if (it.col == c) { it.path.addPath (p); return; }
    print.push_back ({ p, c });
}

void CoilminesEditor::drawText (Graphics& g, const String& s, float em, float x, float y, Colour c, float track, int anchor, bool bold)
{
    g.setColour (c);
    g.fillPath (textPath (s, em, bold, track, anchor), AffineTransform::translation (x, y));
}

//==============================================================================
// Ecran
//==============================================================================
void CoilminesEditor::drawCurve (Graphics& g, const std::vector<double>& f, const std::vector<double>& db, Rectangle<float> a, float range,
                                 Colour c, bool dashed, bool glow, bool dotted)
{
    if (f.size() < 2) return;
    auto fx = [&] (double fv) { return a.getX() + (float) ((std::log10 (fv) - std::log10 (40.0)) / (std::log10 (20000.0) - std::log10 (40.0))) * a.getWidth(); };
    auto dy = [&] (double d) { return a.getCentreY() - (float) jlimit (-range * 1.0, range * 1.0, d) / range * a.getHeight() * 0.5f; };
    Path p;
    for (size_t i = 0; i < f.size(); ++i) { const float x = fx (f[i]), y = dy (db[i]); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
    if (dashed)
    {
        const float dl[2] = { dotted ? 1.6f : 5.0f, dotted ? 3.2f : 4.0f };
        Path d; PathStrokeType (dotted ? 1.7f : 1.5f, PathStrokeType::curved, PathStrokeType::rounded).createDashedStroke (d, p, dl, 2);
        g.setColour (c); g.fillPath (d);
        return;
    }
    if (glow)
        for (float w : { 8.0f, 5.0f, 3.5f })
        {
            g.setColour (c.withAlpha (0.08f * glowPercent / 100.0f));
            g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
        }
    g.setColour (c); g.strokePath (p, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
}

void CoilminesEditor::drawScreen (Graphics& g)
{
    const auto s = layout::screen;
    const auto& d = proc.display();
    const Colour dim = amber.withMultipliedBrightness (0.42f), dim2 = amber.withMultipliedBrightness (0.22f);
    const float x0 = s.getX() + 26, top = s.getY(), cx = layout::frameW * 0.5f;
    drawText (g, "SOURCE", 10.5f, x0, top + 24, dim, 0.14f, 1);
    g.setColour (white); g.setFont (Font (FontOptions (medFace).withPointHeight (17.0f)));
    g.drawText (d.source, Rectangle<float> (x0, top + 36, cx - 30 - x0, 24), Justification::centredLeft, true);
    drawText (g, "TARGET", 10.5f, cx + 18, top + 24, dim, 0.14f, 1);
    {   // cible du jeu actif, dans la couleur de son jeu (A rouge, B ambre, C bleu)
        static const Colour sc[3] = { Colour (0xffff4b3e), Colour (0xffffb23e), Colour (0xff4fb8ff) };
        g.setColour (sc[jlimit (0, 2, d.set)]);
    }
    g.setFont (Font (FontOptions (medFace).withPointHeight (17.0f)));
    g.drawFittedText (d.target, Rectangle<float> (cx + 18, top + 36, s.getRight() - 26 - (cx + 18), 24).toNearestInt(), Justification::centredLeft, 1, 0.7f);
    {   // fleche source -> cible
        g.setColour (dim);
        g.drawLine (cx - 16, top + 48, cx + 2, top + 48, 1.6f);
        Path tri; tri.addTriangle (cx + 6, top + 48, cx - 2, top + 43, cx - 2, top + 53); g.fillPath (tri);
    }
    drawText (g, d.position, 10.5f, x0, top + 76, white, 0.14f, 1);
    drawText (g, String::fromUTF8 ("7 STRINGS  \xc2\xb7  DROP G#"), 10.5f, x0 + 84, top + 76, dim, 0.10f, 1);
    {   // bouton CALIBRATE a la place de l'ancien badge PROFILED : vert une fois le micro calibre, rouge sinon
        const auto r = calOpenRect();
        const Colour cc = d.calibrated ? Colour (0xff6fdc7c) : redAcc;
        g.setColour (cc.withAlpha (0.12f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (cc); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.2f);
        g.drawEllipse (r.getX() + 12, r.getCentreY() - 4.5f, 9, 9, 1.4f);
        g.fillEllipse (r.getX() + 14.8f, r.getCentreY() - 1.7f, 3.4f, 3.4f);
        drawText (g, "CALIBRATE", 9.5f, r.getCentreX() + 8, r.getCentreY() + 0.5f, cc, 0.16f, 0);
    }
    const auto a = graphArea();
    const int set = jlimit (0, 2, d.set);
    auto letter = [] (int k) { return String::charToString ((juce_wchar) ('A' + (k % 3))) + "  "; };
    // chaque jeu a sa couleur : A rouge, B ambre, C bleu (jeu actif en trait plein, les deux autres en tirets et en points)
    auto setColour = [] (int k) { static const Colour c[3] = { Colour (0xffff4b3e), Colour (0xffffb23e), Colour (0xff4fb8ff) }; return c[(k % 3 + 3) % 3]; };
    const Colour cA = setColour (set), cB = setColour (set + 1), cC = setColour (set + 2);
    {   // legende : jeu actif (trait plein) et les deux autres jeux (tirets, points), chacun dans sa couleur
        g.setColour (cA); g.drawLine (a.getX(), a.getY() - 14, a.getX() + 18, a.getY() - 14, 2.2f);
        g.setFont (Font (FontOptions (boldFace).withPointHeight (10.0f)));
        g.drawText (letter (set) + d.target.toUpperCase(), Rectangle<float> (a.getX() + 26, a.getY() - 22, 250, 16), Justification::centredLeft, true);
        const float x1 = a.getX() + 290, x2 = a.getX() + 520;
        g.setColour (cB);
        for (int k = 0; k < 3; ++k) g.drawLine (x1 + k * 7.0f, a.getY() - 14, x1 + 4 + k * 7.0f, a.getY() - 14, 1.6f);
        g.drawText (letter (set + 1) + d.other.toUpperCase(), Rectangle<float> (x1 + 28, a.getY() - 22, 190, 16), Justification::centredLeft, true);
        g.setColour (cC);
        for (int k = 0; k < 6; ++k) g.fillEllipse (x2 + k * 3.6f, a.getY() - 15, 1.8f, 1.8f);
        g.drawText (letter (set + 2) + d.other2.toUpperCase(), Rectangle<float> (x2 + 28, a.getY() - 22, 190, 16), Justification::centredLeft, true);
        g.setColour (dim);
        g.drawText ("MORPH " + String (roundToInt (proc.plain ("morph"))) + " %", Rectangle<float> (a.getRight() - 120, a.getY() - 22, 120, 16), Justification::centredRight);
    }
    const float range = 12.0f;
    auto fx = [&] (double fv) { return a.getX() + (float) ((std::log10 (fv) - std::log10 (40.0)) / (std::log10 (20000.0) - std::log10 (40.0))) * a.getWidth(); };
    g.setFont (Font (FontOptions (medFace).withPointHeight (9.5f)));
    for (double fv : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (dim2); g.drawLine (fx (fv), a.getY(), fx (fv), a.getBottom(), 1.0f);
        g.setColour (dim); g.drawText (fv < 1000 ? "100" : (fv < 10000 ? "1k" : "10k"), Rectangle<float> (60, 14).withCentre ({ fx (fv), a.getBottom() + 14 }), Justification::centred);
    }
    for (int db : { -12, -6, 0, 6, 12 })
    {
        const float y = a.getCentreY() - (float) db / range * a.getHeight() * 0.5f;
        g.setColour (db == 0 ? dim : dim2); g.drawLine (a.getX(), y, a.getRight(), y, db == 0 ? 1.4f : 1.0f);
    }
    g.setColour (dim);
    g.drawText ("+12", Rectangle<float> (a.getX() - 34, a.getY() - 7, 30, 14), Justification::centredRight);
    g.drawText ("-12", Rectangle<float> (a.getX() - 34, a.getBottom() - 7, 30, 14), Justification::centredRight);
    g.saveState(); g.reduceClipRegion (a.expanded (2, 4).toNearestInt());
    drawCurve (g, d.freqs, d.dbOther2, a, range, cC.withAlpha (0.85f), true, false, true);
    drawCurve (g, d.freqs, d.dbOther, a, range, cB.withAlpha (0.85f), true, false);
    drawCurve (g, d.freqs, d.db, a, range, cA, false, true);
    g.restoreState();
}

//==============================================================================
// Panneau de calibrage (dans l'ecran)
//==============================================================================
void CoilminesEditor::drawCalibration (Graphics& g)
{
    const auto s = layout::screen;
    const Colour dim = amber.withMultipliedBrightness (0.42f), dim2 = amber.withMultipliedBrightness (0.22f);
    const float x0 = s.getX() + 26, top = s.getY();
    // guitare active (profil enregistre) : clic = menu des guitares
    drawText (g, "GUITAR", 10.0f, x0, top + 28, dim, 0.14f, 1);
    {
        const auto r = guitarPillRect();
        g.setColour (Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (amber.withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
        g.setColour (white); g.setFont (Font (FontOptions (medFace).withPointHeight (13.0f)));
        g.drawText (proc.guitarName(), r.withTrimmedLeft (14).withTrimmedRight (26), Justification::centredLeft, true);
        Path tri; const float cx = r.getRight() - 14, cy = r.getCentreY();
        tri.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
        g.setColour (amber); g.fillPath (tri);
        const auto sa = saveAsRect();
        g.setColour (amber.withAlpha (0.10f)); g.fillRoundedRectangle (sa, sa.getHeight() * 0.5f);
        g.setColour (amber.withAlpha (0.8f)); g.drawRoundedRectangle (sa.reduced (0.5f), sa.getHeight() * 0.5f, 1.0f);
        drawText (g, "SAVE AS", 9.5f, sa.getCentreX(), sa.getCentreY() + 0.5f, amber, 0.16f, 0);
    }
    {   // CLOSE : retour a l'ecran principal (remplace la touche CAL de la facade)
        const auto r = calCloseRect();
        g.setColour (amber.withAlpha (0.10f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (amber); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.2f);
        const float cx = r.getX() + 16, cy = r.getCentreY();
        g.drawLine (cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f, 1.5f); g.drawLine (cx - 3.5f, cy + 3.5f, cx + 3.5f, cy - 3.5f, 1.5f);
        drawText (g, "CLOSE", 9.5f, r.getCentreX() + 7, cy + 0.5f, amber, 0.16f, 0);
    }
    g.setColour (dim2); g.drawLine (x0, top + 52, s.getRight() - 26, top + 52, 1.0f);
    const auto c = proc.calibration();

    // ---- onglet PROFILE : Coilmines ecoute la guitare qui entre
    const int st = proc.calState.load();
    const auto& prof = proc.profiler;
    const Colour soft (0xffcfcfd4), red (0xffff7060), green (0xff7fe08a);
    auto button = [&] (int b, const String& label, bool primary)
    {
        const auto r = profButtonRect (b);
        g.setColour (amber.withAlpha (primary ? 0.22f : 0.08f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (amber); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, primary ? 1.5f : 1.1f);
        drawText (g, label, primary ? 13.0f : 11.5f, r.getCentreX(), r.getCentreY() + 0.5f, amber, 0.2f, 0);
    };
    if (st == CoilminesProcessor::calIdle)
    {
        const char* pos[2] = { "NECK", "BRIDGE" };
        drawText (g, "PICKUP", 10.0f, x0, top + 76, dim, 0.14f, 1);
        for (int p = 0; p < 2; ++p)
        {
            const auto r = Rectangle<float> (x0 + 66 + p * 92.0f, top + 64, 84, 24);
            const bool sel = p == calProfPos;
            g.setColour (sel ? amber.withAlpha (0.18f) : Colours::transparentBlack); g.fillRoundedRectangle (r, 5);
            g.setColour (sel ? amber : dim); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1.0f);
            drawText (g, pos[p], 10.0f, r.getCentreX(), r.getCentreY() + 0.5f, sel ? amber : dim, 0.12f, 0);
            if (c.measured[p]) { g.setColour (green); g.fillEllipse (r.getRight() - 12, r.getY() + 4, 5, 5); }
        }
        if (c.measured[calProfPos])
            drawText (g, "PROFILED  (" + String (coil::profileModeName (c.method[calProfPos])) + ")", 9.5f, s.getRight() - 26, top + 76, green, 0.10f, 2);
        for (int m = 0; m < 4; ++m)
        {
            const auto r = profCardRect (m);
            const bool sel = m == calMode;
            const char* desc[4] = { "Play freely.", "Notes, then chords.", "Neck, then chords.", "Earbud on pickup." };
            const char* dur[4] = { "ABOUT 30 S", "ABOUT 90 S", "ABOUT 3 MIN", "10 S  \xc2\xb7  PRECISE" };
            g.setColour (sel ? amber.withAlpha (0.14f) : Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (r, 8);
            g.setColour (sel ? amber : dim2); g.drawRoundedRectangle (r.reduced (0.5f), 8, sel ? 1.4f : 1.0f);
            drawText (g, coil::profileModeName (m), 13.0f, r.getCentreX(), r.getY() + 24, sel ? amber : soft, 0.14f, 0);
            drawText (g, desc[m], 9.5f, r.getCentreX(), r.getY() + 50, sel ? white : soft.withAlpha (0.8f), 0.0f, 0, false);
            drawText (g, String::fromUTF8 (dur[m]), 8.0f, r.getCentreX(), r.getY() + 74, m == 3 ? green.withAlpha (sel ? 1.0f : 0.6f) : dim, 0.10f, 0);
        }
        if (calMode == 3)
        {
            drawText (g, "Plug wired earbuds into the interface's headphone output, lay one flat on the pickup.", 9.8f, s.getCentreX(), top + 230, soft, 0.0f, 0, false);
            drawText (g, "Mute the strings, guitar volume on 10, then START : 8 s sweep, the guitar sound is muted.", 9.5f, s.getCentreX(), top + 250, dim, 0.0f, 0, false);
        }
        else
        {
            drawText (g, "Select the same pickup on the guitar, volume on 10, then play.", 10.0f, s.getCentreX(), top + 236, soft, 0.0f, 0, false);
            drawText (g, "Coilmines listens to the guitar coming in and builds the profile of your pickup.", 9.5f, s.getCentreX(), top + 256, dim, 0.0f, 0, false);
        }
        button (0, "START", true);
        return;
    }
    if (st == CoilminesProcessor::calListening)
    {
        const auto& md = coil::profileMode (prof.mode);
        const int stp = jmin (prof.step, md.numSteps - 1);
        const auto& sp = md.steps[stp];
        drawText (g, String (md.name) + String::fromUTF8 ("  \xc2\xb7  ") + (calProfPos == 1 ? "BRIDGE" : "NECK") + String::fromUTF8 ("  \xc2\xb7  STEP ") + String (stp + 1) + " / " + String (md.numSteps),
                  10.0f, x0, top + 76, dim, 0.12f, 1);
        const bool pulse = (Time::getMillisecondCounter() / 500) % 2 == 0;
        const bool bad = prof.tooLoud || (prof.tooQuiet && sp.hits >= 0);
        g.setColour ((bad ? red : green).withAlpha (pulse ? 1.0f : 0.35f)); g.fillEllipse (s.getRight() - 112, top + 72, 7, 7);
        drawText (g, "LISTENING", 9.5f, s.getRight() - 26, top + 76, bad ? red : green, 0.14f, 2);
        drawText (g, sp.title, 20.0f, s.getCentreX(), top + 120, white, 0.16f, 0);
        drawText (g, sp.hint, 11.0f, s.getCentreX(), top + 148, soft, 0.0f, 0, false);
        const float pr = (float) prof.stepProgress();
        const auto bar = Rectangle<float> (420, 10).withCentre ({ s.getCentreX(), top + 184 });
        g.setColour (dim2); g.fillRoundedRectangle (bar, 5);
        g.setColour (amber); g.fillRoundedRectangle (bar.withWidth (jmax (10.0f, bar.getWidth() * pr)), 5);
        const String cnt = sp.hits < 0 ? "MEASURING THE NOISE  " + String (jmin (prof.stepTime, sp.seconds), 1) + " / " + String (sp.seconds, 1) + " S"
                         : sp.hits > 0 ? "NOTES / CHORDS  " + String (jmin (prof.hits, sp.hits)) + " / " + String (sp.hits)
                                       : "PLAYING  " + String (jmin ((int) prof.activeSec, (int) sp.seconds)) + " / " + String ((int) sp.seconds) + " S";
        drawText (g, cnt, 10.5f, s.getCentreX(), top + 206, amber, 0.12f, 0);
        if (prof.tooLoud) drawText (g, "SOUND HEARD : MUTE THE STRINGS", 10.0f, s.getCentreX(), top + 230, red, 0.10f, 0);
        else if (prof.tooQuiet && sp.hits >= 0) drawText (g, "NOTHING HEARD : PLAY LOUDER OR CHECK THE INPUT", 10.0f, s.getCentreX(), top + 230, red, 0.10f, 0);
        // etapes
        const float sw = (s.getWidth() - 52) / (float) md.numSteps;
        for (int i = 0; i < md.numSteps; ++i)
        {
            const float cx = x0 + sw * (i + 0.5f), cy = top + 258;
            const Colour col = i < stp ? amber : (i == stp ? white : dim);
            g.setColour (col); if (i <= stp) g.fillEllipse (cx - 4, cy - 4, 8, 8); else g.drawEllipse (cx - 4, cy - 4, 8, 8, 1.0f);
            if (i + 1 < md.numSteps) { g.setColour (dim2); g.drawLine (cx + 8, cy, cx + sw - 8, cy, 1.0f); }
            drawText (g, md.steps[i].title, 8.5f, cx, cy + 16, col, 0.10f, 0);
        }
        button (1, stp + 1 < md.numSteps ? "NEXT STEP" : "FINISH", true);
        button (2, "CANCEL", false);
        return;
    }
    if (st == CoilminesProcessor::calSweeping)
    {
        drawText (g, String::fromUTF8 ("EARBUD  \xc2\xb7  ") + (calProfPos == 1 ? "BRIDGE" : "NECK"), 10.0f, x0, top + 76, dim, 0.12f, 1);
        drawText (g, "SWEEP", 20.0f, s.getCentreX(), top + 120, white, 0.16f, 0);
        drawText (g, "Keep the earbud still on the pickup, strings muted.", 11.0f, s.getCentreX(), top + 148, soft, 0.0f, 0, false);
        const float pr = proc.sweepProgress.load();
        const auto bar = Rectangle<float> (420, 10).withCentre ({ s.getCentreX(), top + 184 });
        g.setColour (dim2); g.fillRoundedRectangle (bar, 5);
        g.setColour (amber); g.fillRoundedRectangle (bar.withWidth (jmax (10.0f, bar.getWidth() * pr)), 5);
        drawText (g, String (roundToInt (pr * 100)) + " %", 10.5f, s.getCentreX(), top + 206, amber, 0.12f, 0);
        button (5, "CANCEL", false);
        return;
    }
    if (st == CoilminesProcessor::calAnalysing)
    {
        drawText (g, calMode == 3 ? "ANALYSING THE SWEEP..." : "ANALYSING YOUR PLAYING...", 14.0f, s.getCentreX(), s.getCentreY(), white, 0.14f, 0);
        return;
    }
    // resultat : reponse du micro deduite du jeu (points) et modele ajuste (trait)
    const auto res = proc.lastProfile();
    const auto area = Rectangle<float> (x0, top + 96, s.getWidth() - 52, s.getHeight() - 146);
    const auto ga = Rectangle<float> (area.getX() + 30, area.getY() + 6, area.getWidth() - 30, area.getHeight() - 104);
    auto xOf = [&] (double fv) { return ga.getX() + (float) ((std::log10 (fv) - std::log10 (200.0)) / (std::log10 (16000.0) - std::log10 (200.0))) * ga.getWidth(); };
    auto yOf = [&] (double d) { return ga.getY() + (float) ((6.0 - jlimit (-36.0, 6.0, d)) / 42.0) * ga.getHeight(); };
    for (double fv : { 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) { g.setColour (dim2); g.drawLine (xOf (fv), ga.getY(), xOf (fv), ga.getBottom(), 1.0f); }
    for (double d : { 0.0, -12.0, -24.0, -36.0 }) { g.setColour (dim2); g.drawLine (ga.getX(), yOf (d), ga.getRight(), yOf (d), 1.0f); drawText (g, String ((int) d) + " dB", 8.0f, ga.getX() - 6, yOf (d), dim, 0.05f, 2); }
    if (res.ceilHz < 15000)
    {
        g.setColour (red.withAlpha (0.10f)); g.fillRect (Rectangle<float>::leftTopRightBottom (xOf (res.ceilHz), ga.getY(), ga.getRight(), ga.getBottom()));
        drawText (g, "NOISE", 8.5f, xOf (res.ceilHz) + 6, ga.getY() + 10, red.withAlpha (0.8f), 0.12f, 1);
    }
    if (! res.freqs.empty())
    {
        for (size_t i = 0; i < res.freqs.size(); ++i) { if (res.freqs[i] < 200.0) continue; g.setColour (white.withAlpha (0.75f)); g.fillEllipse (xOf (res.freqs[i]) - 1.7f, yOf (res.measuredDb[i]) - 1.7f, 3.4f, 3.4f); }
        Path pth;
        bool started = false;
        for (size_t i = 0; i < res.freqs.size(); ++i)
        {
            if (res.freqs[i] < 200.0) continue;
            const Point<float> pt (xOf (res.freqs[i]), yOf (res.fittedDb[i]));
            if (! started) { pth.startNewSubPath (pt); started = true; } else pth.lineTo (pt);
        }
        g.setColour (amber); g.strokePath (pth, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        const float ly = top + 76;
        g.setColour (white.withAlpha (0.75f)); g.fillEllipse (s.getRight() - 230, ly - 2, 4, 4);
        drawText (g, "YOUR PICKUP", 9.5f, s.getRight() - 220, ly, dim, 0.12f, 1);
        g.setColour (amber); g.drawLine (s.getRight() - 104, ly, s.getRight() - 88, ly, 2.0f);
        drawText (g, "MODEL", 9.5f, s.getRight() - 80, ly, dim, 0.12f, 1);
    }
    drawText (g, String (coil::profileModeName (res.mode)) + String::fromUTF8 ("  \xc2\xb7  ") + (calProfPos == 1 ? "BRIDGE" : "NECK"), 10.0f, x0, top + 76, dim, 0.12f, 1);
    g.setFont (Font (FontOptions (medFace).withPointHeight (9.0f)));
    for (double fv : { 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (dim);
        g.drawText (fv < 1000 ? String ((int) fv) : String ((int) (fv / 1000)) + "k", Rectangle<float> (60, 14).withCentre ({ xOf (fv), ga.getBottom() + 11 }), Justification::centred);
    }
    const bool ok = st == CoilminesProcessor::calDone;
    const char* conf[3] = { "LOW", "MEDIUM", "HIGH" };
    if (ok)
    {
        drawText (g, (res.peakHz > 320.0 ? "PEAK " + String (res.peakHz / 1000.0, 2) + " kHz" : String ("NO PEAK")) + String::fromUTF8 ("   \xc2\xb7   L ") + String (res.L, 2) + String::fromUTF8 (" H   \xc2\xb7   Rp ")
                     + String (roundToInt (res.Rp / 1000.0)) + String::fromUTF8 (" k\xce\xa9   \xc2\xb7   FIT ") + String (res.fitDb, 1) + " dB", 11.5f, s.getCentreX(), area.getBottom() - 62, white, 0.05f, 0);
        if (res.darkInput)
            drawText (g, "CONFIDENCE " + String (conf[jlimit (0, 2, res.confidence)]) + String::fromUTF8 ("   \xc2\xb7   VERY DARK DI : HI-Z INPUT ? TONE ON 10 ? TRY EARBUD"),
                      9.0f, s.getCentreX(), area.getBottom() - 42, amber, 0.06f, 0);
        else
        drawText (g, "CONFIDENCE " + String (conf[jlimit (0, 2, res.confidence)]) + (res.ceilHz < 15000 ? String::fromUTF8 ("   \xc2\xb7   NO BOOST ABOVE ") + String (res.ceilHz / 1000.0, 1) + " kHz" : String()),
                  9.5f, s.getCentreX(), area.getBottom() - 42, res.confidence >= 2 ? green : amber, 0.10f, 0);
        button (3, "KEEP", true);
        button (6, "KEEP AS...", false);
        button (4, "RETRY", false);
    }
    else
    {
        drawText (g, res.message, 11.5f, s.getCentreX(), area.getBottom() - 54, red, 0.06f, 0);
        button (4, "RETRY", true);
    }
}

Rectangle<float> CoilminesEditor::profCardRect (int m) const
{
    const auto s = layout::screen;
    const float w = (s.getWidth() - 52 - 30) / 4.0f;
    return { s.getX() + 26 + m * (w + 10), s.getY() + 104, w, 96 };
}

Rectangle<float> CoilminesEditor::guitarPillRect() const
{
    const auto s = layout::screen;
    return { s.getX() + 26 + 66, s.getY() + 14, 196, 28 };
}

Rectangle<float> CoilminesEditor::saveAsRect() const
{
    const auto p = guitarPillRect();
    return { p.getRight() + 10, p.getY(), 92, p.getHeight() };
}

// SAVE AS : enregistre la guitare (calibrage + profils) sous un nouveau nom ; keepProfileFirst : garde d'abord le profil affiche
void CoilminesEditor::askSaveGuitarAs (bool keepProfileFirst)
{
    auto safe = Component::SafePointer<CoilminesEditor> (this);
    // la guitare actuelle n'est pas modifiee : la nouvelle est creee d'abord, puis (KEEP AS) le profil y est garde
    auto doSave = [safe, keepProfileFirst] (const String& n)
    {
        if (safe == nullptr) return;
        if (! safe->proc.saveGuitarAs (n)) return;
        if (keepProfileFirst) safe->proc.acceptProfile();
        safe->showMessage ("GUITAR SAVED : " + n.toUpperCase());
        safe->askRepaintUnits (layout::mainScreen);
    };
    askGuitarName ("Save guitar as", proc.guitarName(), [safe, doSave] (const String& n)
    {
        if (safe == nullptr) return;
        if (n != safe->proc.guitarName() && CoilminesProcessor::guitarNames().contains (n))
        {
            AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Save guitar as", "\"" + n + "\" already exists. Replace it?", "Replace", "Cancel", safe.getComponent(),
                ModalCallbackFunction::create ([doSave, n] (int r) { if (r == 1) doSave (n); }));
            return;
        }
        doSave (n);
    });
}

PopupMenu CoilminesEditor::buildGuitarMenu (int base) const
{
    PopupMenu m;
    const auto names = CoilminesProcessor::guitarNames();
    const auto cur = proc.guitarName();
    m.addSectionHeader ("Guitars");
    for (int i = 0; i < names.size() && i < 90; ++i) m.addItem (base + 10 + i, names[i], true, names[i] == cur);
    if (names.isEmpty()) m.addItem (base + 9, "(no saved guitar yet)", false);
    m.addSeparator();
    m.addItem (base + 5, "Save \"" + cur + "\"");
    m.addItem (base + 1, "Save as...");
    m.addItem (base + 2, "Rename \"" + cur + "\"...");
    m.addItem (base + 3, "New guitar (default values)...");
    m.addItem (base + 4, "Delete \"" + cur + "\"", names.contains (cur));
    return m;
}

void CoilminesEditor::askGuitarName (const String& title, const String& initial, std::function<void (const String&)> done)
{
    auto* aw = new AlertWindow (title, "Name of the guitar:", MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", initial);
    if (auto* te = aw->getTextEditor ("name")) te->setLookAndFeel (&menuLnf);   // clic droit : menu standard du plugin
    aw->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
    aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    aw->enterModalState (true, ModalCallbackFunction::create ([aw, done] (int r)
    {
        if (r != 1) return;
        const auto name = aw->getTextEditorContents ("name").trim();
        if (name.isNotEmpty()) done (name);
    }), true);
}

void CoilminesEditor::handleGuitarMenu (int item)
{
    auto safe = Component::SafePointer<CoilminesEditor> (this);
    auto after = [safe] (const String& msg) { if (safe != nullptr) { safe->showMessage (msg); safe->askRepaintUnits (layout::mainScreen); } };
    if (item >= 10)
    {
        const auto names = CoilminesProcessor::guitarNames();
        if (item - 10 < names.size() && proc.loadGuitar (names[item - 10])) after ("GUITAR : " + names[item - 10].toUpperCase());
        return;
    }
    switch (item)
    {
        case 1: askSaveGuitarAs (false); break;
        case 5: if (proc.saveGuitarAs (proc.guitarName())) after ("GUITAR SAVED : " + proc.guitarName().toUpperCase()); break;
        case 2: askGuitarName ("Rename guitar", proc.guitarName(), [safe, after] (const String& n)
                { if (safe != nullptr && safe->proc.renameGuitar (n)) after ("GUITAR RENAMED : " + n.toUpperCase()); }); break;
        case 3: askGuitarName ("New guitar", "New guitar", [safe, after] (const String& n)
                { if (safe != nullptr) { safe->proc.newGuitar (n); after ("NEW GUITAR : " + n.toUpperCase()); } }); break;
        case 4:
        {
            const auto cur = proc.guitarName();
            AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Delete guitar", "Delete the guitar \"" + cur + "\" and its profile?", "Delete", "Cancel", this,
                ModalCallbackFunction::create ([safe, cur, after] (int r) { if (safe != nullptr && r == 1) { safe->proc.deleteGuitar (cur); after ("GUITAR DELETED"); } }));
            break;
        }
        default: break;
    }
}

Rectangle<float> CoilminesEditor::profButtonRect (int b) const
{
    const auto s = layout::screen;
    const float y = s.getBottom() - 34;
    switch (b)
    {
        case 0:  return Rectangle<float> (180, 40).withCentre ({ s.getCentreX(), y });
        case 1:  return Rectangle<float> (150, 34).withCentre ({ s.getCentreX() - 85, y });
        case 2:  return Rectangle<float> (150, 34).withCentre ({ s.getCentreX() + 85, y });
        case 5:  return Rectangle<float> (150, 34).withCentre ({ s.getCentreX(), y });
        case 3:  return Rectangle<float> (130, 34).withCentre ({ s.getCentreX() - 145, y });
        case 6:  return Rectangle<float> (130, 34).withCentre ({ s.getCentreX(), y });
        default: return Rectangle<float> (130, 34).withCentre ({ s.getCentreX() + (proc.calState.load() == CoilminesProcessor::calDone ? 145.0f : 0.0f), y });
    }
}

//==============================================================================
void CoilminesEditor::drawPresetBar (Graphics& g)
{
    // ecran « pill » du skin : le verre est dans la plaque ; fleches en sprites, nom du preset ou ligne d'etat
    const auto r = layout::presetRect;
    const float a = statusAlpha, pa = a > 0.0f ? 0.0f : 1.0f;      // jamais les deux textes en meme temps
    const Font f (FontOptions (orbFace).withPointHeight (layout::presetFont));
    const float aw = 40.0f;
    if (pa > 0.0f)
    {
        g.setColour (Colours::black);
        g.setOpacity (pa * (hoverPreset == 1 ? 1.0f : 0.85f)); g.drawImage (arrowImg[0], layout::arrowLeft);
        g.setOpacity (pa * (hoverPreset == 3 ? 1.0f : 0.85f)); g.drawImage (arrowImg[1], layout::arrowRight);
        g.setOpacity (1.0f);
        g.setFont (f);
        g.setColour ((midiFlash > 0 ? Colour (layout::ledWhite) : Colour (0xffd8d2d8)).withAlpha (pa * (hoverPreset == 2 ? 1.0f : 0.92f)));
        g.drawFittedText (presetLine, r.reduced (aw, 0).toNearestInt(), Justification::centred, 1, 0.6f);
    }
    if (a > 0.0f)
    {
        g.setFont (f);
        g.setColour (Colour (layout::ledWhite).withAlpha (a));
        nhstatus::draw (g, statusLine, r.reduced (r.getHeight() * 0.5f, 0), Justification::centred);   // chiffres à chasse fixe, plus d'écrasement variable
    }
}

void CoilminesEditor::drawFacade (Graphics& g)
{
    using namespace layout;
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    const float glow = (float) glowPercent / 100.0f;
    const bool live = proc.plain ("footswitch") > 0.5f;      // bypass : toutes les lumieres de la facade s'eteignent
    // drawImage peint avec l'alpha de la couleur courante : sans ce reglage, une couleur transparente laissee par la
    // ligne d'etat ou un halo rend les sprites suivants transparents (selecteurs, footswitches invisibles)
    g.setColour (Colours::black); g.setOpacity (1.0f);
    // selecteurs : 2 positions (haut / bas) ou 3 (haut / milieu / bas)
    for (int i = 0; i < 5; ++i)
    {
        const int v = visualForSwitch (i, roundToInt (proc.plain (switchParam[i])));
        const int k = switchPositions[i] == 2 ? (v == 0 ? 0 : 2) : jlimit (0, 2, v);
        g.drawImage (switchImg[i][k], switches[i].r);
        // inscription de la position choisie allumee, les autres eteintes
        const char* names[5] = { "strings", "coil", "pickup", "active", "voice" };
        for (int pz = 0; pz < 3; ++pz)
        {
            if (pz == 1 && switchPositions[i] == 2) continue;
            const int li = labelIndex (String (names[i]) + (pz == 0 ? "_top" : pz == 1 ? "_mid" : "_bottom"));
            if (li >= 0) g.drawImage (pz == k && live ? lblOn[li] : lblOff[li], layout::labels[li].r);
        }
    }
    // boutons poussoirs : enfonce pendant le clic, verrouille (halo) quand actif
    for (int b = 0; b < 2; ++b)
    {
        const bool on = proc.plain (b == 0 ? "match" : "peak") > 0.5f;
        const bool down = pressedHit.kind == (b == 0 ? hMatch : hPeak);
        const auto r = b == 0 ? btnMatch : btnPeak;
        g.setColour (Colours::black); g.setOpacity (1.0f);
        g.drawImage (btnImg[b][down ? 1 : 0], r);       // plus de lumiere sur la touche
        // deux modes par bouton : Level (ecart reel) ou Match (niveau egalise) ; Peak (libre) ou Protect (limite a -1 dBFS)
        for (int part = 0; part < 2; ++part)
        {
            const int li = labelIndex (String (b == 0 ? "match" : "peak") + (part == 0 ? "_top" : "_bottom"));
            if (li >= 0) g.drawImage ((part == 1) == on && live ? lblOn[li] : lblOff[li], layout::labels[li].r);
        }
    }
    // footswitches : BYPASS (anneau et inscription allumes = bypass engage, tout le reste eteint), A / B / C (anneau : A eteint, B a moitie, C plein)
    auto ring = [&] (int i, Rectangle<float> sprite, Rectangle<float> ledRect, float lv, bool pressed)
    {
        g.setColour (Colours::black); g.setOpacity (1.0f);
        g.drawImage (fsImg[i][pressed ? 1 : 0], sprite);
        if (lv <= 0.003f) return;
        // halo comme Octopus : lumiere diffuse de part et d'autre de l'anneau (rayon de l'anneau du sprite : 37,25 unites)
        const auto c = ledRect.getCentre(); const float R = 37.25f;
        for (float w = 16.0f; w > 2.5f; w -= 1.5f)
        {
            g.setColour (Colour (ledWhite).withAlpha (0.055f * glow * lv));
            g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, w);
        }
        g.setOpacity (jmin (1.0f, lv)); g.drawImage (fsLed[i], ledRect); g.setOpacity (1.0f);
    };
    ring (0, fsBypass, fsBypassLed, fsLevel, pressedHit.kind == hFsBypass);
    ring (1, fsAB, fsABLed, live ? abLevel : 0.0f, pressedHit.kind == hFsAB);
    {   // A / B / C : seule la lettre du jeu actif s'allume ; BYPASS s'allume quand le bypass est engage
        const int set = jlimit (0, 2, roundToInt (proc.plain ("abc")));
        for (int k = 0; k < 3; ++k)
        {
            const int li = labelIndex (String ("abc_") + (char) ('a' + k));
            if (li >= 0) g.drawImage (k == set && live ? lblOn[li] : lblOff[li], layout::labels[li].r);
        }
        const int lb = labelIndex ("bypass");
        if (lb >= 0) g.drawImage (! live ? lblOn[lb] : lblOff[lb], layout::labels[lb].r);   // BYPASS allume = bypass engage
    }
    // jauges LCD autour des potards (piste sombre dans la plaque) : arc blanc du debut de course a la valeur
    for (const auto& kp : layout::knobs)
    {
        auto* prm = proc.apvts.getParameter (kp.id);
        if (prm == nullptr || ! live) continue;               // bypass : jauges eteintes
        const float v = prm->getValue();
        const bool bipolar = String (kp.id) != "morph";
        const float av = degreesToRadians (-135.0f) + v * degreesToRadians (270.0f);
        const float a0 = bipolar ? jmin (0.0f, av) : degreesToRadians (-135.0f), a1 = bipolar ? jmax (0.0f, av) : av;
        if (a1 - a0 < 0.012f)
        {   // au centre : un simple repere
            g.setColour (Colour (ledWhite));
            g.fillEllipse (kp.x - 2.2f, kp.y - gaugeR - 2.2f, 4.4f, 4.4f);
            continue;
        }
        Path arc; arc.addCentredArc (kp.x, kp.y, gaugeR, gaugeR, 0.0f, a0, a1, true);
        g.setColour (Colour (ledWhite).withAlpha (0.10f * glow));
        g.strokePath (arc, PathStrokeType (gaugeW * 2.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colour (ledWhite));
        g.strokePath (arc, PathStrokeType (gaugeW, PathStrokeType::curved, PathStrokeType::butt));
    }

    // VU-metres : 24 segments sur fond 504351 (gauche = entree, droite = sortie)
    auto vu = [&] (Rectangle<float> w, float lv)
    {
        const float step = (w.getHeight() - 2 * vuPad) / (float) vuSegments, sh = step * 0.7f;
        const int on = roundToInt (lv * vuSegments);
        for (int k = 0; k < vuSegments; ++k)
        {
            const float y = w.getBottom() - vuPad - (float) (k + 1) * step + (step - sh) * 0.5f;
            const auto seg = Rectangle<float> (w.getX() + vuPad, y, w.getWidth() - 2 * vuPad, sh);
            if (k < on)
            {
                // blanc, puis ambre a l'approche de 0 dBFS (-6 dB), rouge a la saturation (-1,5 dB et au-dessus)
                const Colour c = k >= vuSegments - 1 ? Colour (0xffff3b30) : k >= vuSegments - 3 ? Colour (0xffffa53a) : Colour (ledWhite);
                g.setColour (c.withAlpha (0.20f * glow)); g.fillRect (seg.expanded (1.5f, 1.0f));
                g.setColour (c); g.fillRect (seg);
            }
            else { g.setColour (Colours::white.withAlpha (0.045f)); g.fillRect (seg); }
        }
    };
    vu (vuL, live ? vuIn : 0.0f);
    vu (vuR, live ? vuOut : 0.0f);
}

// zone d'une commande avec ses inscriptions (union du sprite et des textes allumes / eteints)
Rectangle<float> CoilminesEditor::switchArea (int i) const
{
    const char* names[5] = { "strings", "coil", "pickup", "active", "voice" };
    auto r = layout::switches[jlimit (0, 4, i)].r;
    for (const auto& l : layout::labels) if (String (l.id).startsWith (names[jlimit (0, 4, i)])) r = r.getUnion (l.r);
    return r.expanded (6);
}

Rectangle<float> CoilminesEditor::switchRowArea() const
{
    auto r = switchArea (0);
    for (int i = 1; i < 5; ++i) r = r.getUnion (switchArea (i));
    return r;
}

Rectangle<float> CoilminesEditor::buttonArea (int b) const
{
    auto r = b == 0 ? layout::btnMatch : layout::btnPeak;
    for (const auto& l : layout::labels) if (String (l.id).startsWith (b == 0 ? "match" : "peak")) r = r.getUnion (l.r);
    return r.expanded (6);
}

int CoilminesEditor::labelIndex (const String& id) const
{
    for (int i = 0; i < (int) std::size (layout::labels); ++i) if (id == layout::labels[i].id) return i;
    return -1;
}

void CoilminesEditor::drawReadouts (Graphics& g)
{
    // graduation au centre du potard (Orbitron, encre sombre gravee sur le disque brosse)
    for (const auto& kp : layout::knobs)
    {
        auto* prm = proc.apvts.getParameter (kp.id);
        if (prm == nullptr) continue;
        const float v = proc.plain (kp.id);
        const String id (kp.id);
        String t = id == "output" ? (v > 0.05f ? "+" : "") + String (v, std::abs (v) < 9.95f ? 1 : 0) + "dB"
                 : (id == "morph" ? String (roundToInt (v)) : (v > 0.5f ? "+" : "") + String (roundToInt (v))) + "%";
        t = t.replace ("0", "O");                     // le zero d'Orbitron est barre : le O lui ressemble sans la barre
        const auto r = Rectangle<float> (kp.x - 22, kp.y - 11, 44, 22);
        g.setFont (Font (FontOptions (orbFace).withPointHeight (t.length() > 4 ? 15.5f : layout::knobReadoutFont)));
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawFittedText (t, r.translated (0, 0.7f).toNearestInt(), Justification::centred, 1, 0.55f);
        g.setColour (Colour (0xff141216));
        g.drawFittedText (t, r.toNearestInt(), Justification::centred, 1, 0.55f);
    }
}

//==============================================================================
void CoilminesEditor::paint (Graphics& g)
{
    lastPaintMs = Time::getMillisecondCounterHiRes();
    repaintAskedMs = 0.0;
    g.fillAll (Colour (0xff111113));
    const Image& bg = plateScaled.isValid() ? plateScaled : plate;
    g.setColour (Colours::black); g.setOpacity (1.0f);
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat());

    g.addTransform (AffineTransform::scale (unitScale()));
    {   // grand ecran : contenu dessine dans le repere virtuel (370 de haut), ramene au verre du skin
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (layout::mainScreen, layout::mainCorner);
        g.reduceClipRegion (clip);
        g.addTransform (layout::screenToReal());
        if (calOpen) drawCalibration (g); else if (pickOpen) drawPicker (g); else drawScreen (g);
        if (proc.plain ("footswitch") < 0.5f)
        {   // bypass : l'ecran s'eteint (vue principale, ecran de choix des micros, calibrage) avec la mention BYPASS
            g.setColour (Colours::black.withAlpha (0.78f)); g.fillRect (layout::screen.expanded (40));
            drawText (g, "BYPASS", 22.0f, layout::screen.getCentreX(), layout::screen.getCentreY(), Colour (0xff6a6a70), 0.5f, 0);
        }
    }
    drawPresetBar (g);
    drawFacade (g);
}

void CoilminesEditor::paintOverChildren (Graphics& g)
{
    {
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::scale (unitScale()));
        drawReadouts (g);
    }
    // reflets du verre des ecrans, par-dessus leur contenu
    const Image& gl = glassScaled.isValid() ? glassScaled : glass;
    g.setColour (Colours::black); g.setOpacity (1.0f);
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    if (gl.isValid()) g.drawImage (gl, getLocalBounds().toFloat());
}

//==============================================================================
// Anti-gel v2
//==============================================================================
void CoilminesEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if (peer != lastPeer) { lastPeer = peer; repaint(); }
   #if JUCE_WINDOWS
    if (peer != nullptr)
    {
        int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
        if (sw < 0) sw = 0;
        if (peer->getCurrentRenderingEngine() != sw) peer->setCurrentRenderingEngine (sw);
    }
   #endif
}
void CoilminesEditor::parentHierarchyChanged() { useSoftwareRenderer(); hostLock.track (*this); }
void CoilminesEditor::visibilityChanged() { useSoftwareRenderer(); if (isShowing()) repaint(); }
void CoilminesEditor::askRepaint (Rectangle<int> r)
{
    if (repaintAskedMs <= 0.0) repaintAskedMs = Time::getMillisecondCounterHiRes();
    repaint (r);
}

//==============================================================================
String CoilminesEditor::statusText (const String& id) const
{
    auto* prm = proc.apvts.getParameter (id);
    if (prm == nullptr) return {};
    if (id == "footswitch") return prm->getValue() > 0.5f ? "COILMINES ON" : "BYPASS";
    if (id == "abc") return "SET " + prm->getCurrentValueAsText() + String::fromUTF8 ("  \xc2\xb7  ") + proc.display().target.toUpperCase();
    const String dot = String::fromUTF8 ("  \xc2\xb7  ");
    if (id == "position")
    {
        const int p = roundToInt (proc.plain ("position"));
        return p == 2 ? "PICKUP 1" + dot + "BRIDGE" : p == 1 ? "PICKUP 1+2" + dot + "BOTH" : "PICKUP 2" + dot + "NECK";
    }
    if (id == "voice") return "VOICE " + prm->getCurrentValueAsText() + (proc.display().voiceUsed ? String() : dot + "FISHMAN FLUENCE ONLY");
    if (id == "fStrings" || id == "fCoil" || id == "fActive") return "FILTER" + dot + prm->getCurrentValueAsText().toUpperCase();
    if (id == "fOn") return prm->getValue() > 0.5f ? "FILTERS ON" : "ALL PICKUPS";
    if (id == "match") return prm->getValue() > 0.5f ? "LEVEL MATCH ON" : "LEVEL MATCH OFF";
    if (id == "peak") return prm->getValue() > 0.5f ? "PEAK PROTECT ON" : "PEAK PROTECT OFF";
    const int li = CoilminesProcessor::learnIndexOf (id);
    const String name = li >= 0 ? CoilminesProcessor::learnDef (li).name : prm->getName (40);
    return (name + "  " + prm->getCurrentValueAsText()).toUpperCase();
}

void CoilminesEditor::showStatus (const String& id) { showMessage (statusText (id)); }
void CoilminesEditor::showMessage (const String& s, double ms) { statusLine = s; statusUntil = Time::getMillisecondCounterHiRes() + ms; }

void CoilminesEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (pickOpen && roundToInt (proc.plain ("position")) == lastPickerPz)
    {   // marque parcourue, retenue tant que le selecteur Pickup ne bouge pas (il change la liste des marques)
        const auto gr = brandGroups();
        if (pickBrand < (int) gr.size()) pickBrandName = gr[(size_t) pickBrand].name;
    }
    if (getPeer() != lastPeer || now - lastRendererCheckMs > 1000.0) { lastRendererCheckMs = now; useSoftwareRenderer(); }
    hostLock.track (*this);
    if (resizeSettle > 0 && --resizeSettle == 0) rebuildCaches();
    else if (resizeSettle == 0 && now - lastScaleCheckMs > 250.0)
    {
        lastScaleCheckMs = now;
        const float sc = physicalScale();
        if (std::abs (sc - cacheScale) > 0.01f) rebuildCaches (sc);
    }
    if (repaintAskedMs > 0.0 && isShowing() && now - repaintAskedMs > 1500.0 && lastPaintMs < repaintAskedMs)
    {
        repaintAskedMs = 0.0; lastPeer = nullptr; useSoftwareRenderer(); repaint();
    }

    int changed = -1, nChanged = 0;
    for (int i = 0; i < numWatch; ++i)
    {
        const float v = proc.plain (watchIds[i]);
        if (std::abs (v - lastVals[i]) > 1.0e-4f)
        {
            lastVals[i] = v; ++nChanged;
            if (changed < 0 || String (watchIds[i]) != "fOn") changed = i;     // fOn suit un selecteur filtre : on affiche le selecteur
        }
    }
    const int pc = proc.presetCounter.load();
    bool presetLoaded = false;
    if (pc != lastPresetCounter)
    {
        // le compteur bouge aussi quand un reglage modifie le preset (« * ») : seul un vrai chargement efface la ligne d'etat
        lastPresetCounter = pc;
        const String nm = proc.presetName();
        const bool mod = proc.presetIsModified();
        presetLoaded = nm != lastPresetName || ! mod;
        lastPresetName = nm;
        presetLine = nm + (mod ? " *" : "");
        if (presetLoaded) statusUntil = 0;
        askRepaintUnits (layout::presetRect.expanded (60, 4));
    }
    if (nChanged >= 1 && nChanged <= 2 && ! presetLoaded) { showStatus (watchIds[changed]); proc.markModified(); }
    if (nChanged > 0 && pickOpen)
    {
        // le selecteur Pickup bouge : l'ecran de choix suit (Pickup 1 = chevalet, Pickup 2 = manche ; 1+2 garde l'emplacement edite)
        const int pz = roundToInt (proc.plain ("position"));
        if (pz != lastPickerPz) { lastPickerPz = pz; pickKeepBrand = true; }   // selecteur Pickup : on reste dans la marque, liste en haut
        if (pz != 1) pickPos = pz == 2 ? 1 : 0;
        pickerSync(); askRepaintUnits (layout::mainScreen);
    }
    {   // bypass : toute la facade s'eteint ou se rallume
        const bool liveNow = proc.plain ("footswitch") > 0.5f;
        if (liveNow != lastLive) { lastLive = liveNow; repaint(); }
    }
    if (nChanged > 0)
    {
        // commandes peintes : seulement les zones concernees
        askRepaintUnits ({ 150, 470, 875, 105 });    // potards : jauges et graduations
        askRepaintUnits (switchRowArea());           // selecteurs et leurs inscriptions
        askRepaintUnits (buttonArea (0)); askRepaintUnits (buttonArea (1));
    }
    // ecran : nouveau modele, ou calibrage en cours
    const auto& d = proc.display();
    const int cs = proc.calState.load();
    if (d.revision != lastDispRev || cs != lastCalState) { lastDispRev = d.revision; lastCalState = cs; askRepaintUnits (layout::mainScreen); }
    if (calOpen && cs == CoilminesProcessor::calSweeping)
    {
        const float pr = proc.sweepProgress.load();
        if (std::abs (pr - drawnProg) > 0.004f) { drawnProg = pr; askRepaintUnits (layout::mainScreen); }
    }
    if (calOpen && cs == CoilminesProcessor::calListening)
    {
        const int tk = proc.profiler.tick.load();
        const bool blink = ((int) (now / 500.0)) % 2 == 0;
        if (tk != lastProfTick || blink != (drawnProg > 0.5f)) { lastProfTick = tk; drawnProg = blink ? 1.0f : 0.0f; askRepaintUnits (layout::mainScreen); }
    }

    const int lt = proc.learnTarget.load();
    const int learned = proc.lastLearned.exchange (-1);
    if (learned >= 0) showMessage ((String (CoilminesProcessor::learnDef (learned).name) + " = CC " + String (proc.ccMap[learned].load())).toUpperCase(), 2000);
    else if (lt >= 0) showMessage (String::fromUTF8 ("MIDI LEARN \xc2\xb7 ") + String (CoilminesProcessor::learnDef (lt).name).toUpperCase(), 250);
    const int mc = proc.midiCounter.load();
    if (mc != lastMidi) { lastMidi = mc; midiFlash = 6; }
    if (midiFlash > 0 && --midiFlash == 0) askRepaintUnits (layout::presetRect.expanded (3));

    const float target = now < statusUntil ? 1.0f : 0.0f;
    statusAlpha = target >= statusAlpha ? target : jmax (target, statusAlpha - 0.12f);      // la ligne d'etat prend la place tout de suite
    if (statusAlpha < 0.005f) statusAlpha = 0;
    if (statusAlpha > 0.995f) statusAlpha = 1;
    if (std::abs (statusAlpha - drawnStatus) > 0.003f || (statusAlpha > 0 && (nChanged > 0 || statusLine != drawnStatusLine)))
    {
        drawnStatus = statusAlpha; drawnStatusLine = statusLine;
        askRepaintUnits (layout::presetRect.expanded (3));
    }

    // VU-metres et anneaux des footswitchs (fondu 0,45 / 0,28)
    auto meter = [] (float pk) { return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (pk, -80.0f) + 48.0f) / 48.0f); };
    // crete lue depuis la derniere image ; -1 = aucun bloc audio recu : derniere valeur gardee ~165 ms, puis 0
    auto take = [] (std::atomic<float>& a, float& held, int& age)
    {
        const float v = a.exchange (-1.0f);
        if (v >= 0.0f) { held = v; age = 0; } else if (++age > 5) held = 0.0f;
        return held;
    };
    const float ti = meter (take (proc.inLevel, heldIn, ageIn)), to = meter (take (proc.outLevel, heldOut, ageOut));
    vuIn += (ti - vuIn) * (ti > vuIn ? 0.6f : 0.15f);
    vuOut += (to - vuOut) * (to > vuOut ? 0.6f : 0.15f);
    if (std::abs (vuIn - drawnVuIn) > 0.02f) { drawnVuIn = vuIn; askRepaintUnits (layout::vuL.expanded (2)); }
    if (std::abs (vuOut - drawnVuOut) > 0.02f) { drawnVuOut = vuOut; askRepaintUnits (layout::vuR.expanded (2)); }
    const int abcNow = roundToInt (proc.plain ("abc"));
    if (abcNow != lastAbc) { if (lastAbc >= 0) abFlashUntil = now + 450.0; lastAbc = abcNow; askRepaintUnits ({ 960, 676, 130, 40 }); }
    const float fsT = proc.plain ("footswitch") > 0.5f ? 0.0f : 1.0f, abT = now < abFlashUntil ? 1.0f : 0.0f;   // anneau BYPASS allume quand le bypass est engage
    fsLevel += (fsT - fsLevel) * (fsT > fsLevel ? 0.45f : 0.28f); if (std::abs (fsLevel - fsT) < 0.003f) fsLevel = fsT;
    abLevel += (abT - abLevel) * (abT > abLevel ? 0.45f : 0.28f); if (std::abs (abLevel - abT) < 0.003f) abLevel = abT;
    if (std::abs (fsLevel - drawnFs) > 0.004f) { drawnFs = fsLevel; askRepaintUnits (layout::fsBypassLed.getUnion ({ 85.0f, 676.0f, 125.0f, 38.0f })); }
    if (std::abs (abLevel - drawnAB) > 0.004f) { drawnAB = abLevel; askRepaintUnits (layout::fsABLed); }
}

//==============================================================================
// Souris
//==============================================================================
CoilminesEditor::Hit CoilminesEditor::hitAt (Point<float> u) const
{
    using namespace layout;
    Hit h;
    // grand ecran : le contenu vit dans le repere virtuel de 370 unites de haut
    const bool inScr = mainScreen.contains (u);
    const auto v = inScr ? u.transformedBy (screenToReal().inverted()) : Point<float> (-1.0e5f, -1.0e5f);
    if (presetRect.contains (u)) { h.kind = u.x < presetRect.getX() + 44 ? hPresetPrev : (u.x > presetRect.getRight() - 44 ? hPresetNext : hPresetName); return h; }
    if (calOpen && inScr)
    {
        const auto top = screen.getY();
        if (calCloseRect().contains (v)) { h.kind = hCalClose; return h; }
        if (guitarPillRect().contains (v)) { h.kind = hCalGuitar; return h; }
        if (saveAsRect().contains (v)) { h.kind = hCalSaveAs; return h; }
        const float x0 = screen.getX() + 26;
        const int st = proc.calState.load();
        if (st == CoilminesProcessor::calIdle)
        {
            for (int p = 0; p < 2; ++p) if (Rectangle<float> (x0 + 66 + p * 92.0f, top + 64, 84, 24).contains (v)) { h.kind = hCalPos; h.a = p; return h; }
            for (int m = 0; m < 4; ++m) if (profCardRect (m).contains (v)) { h.kind = hCalMode; h.a = m; return h; }
            if (profButtonRect (0).contains (v)) { h.kind = hCalStart; return h; }
        }
        else if (st == CoilminesProcessor::calSweeping)
        {
            if (profButtonRect (5).contains (v)) { h.kind = hCalCancel; return h; }
        }
        else if (st == CoilminesProcessor::calListening)
        {
            if (profButtonRect (1).contains (v)) { h.kind = hCalNext; return h; }
            if (profButtonRect (2).contains (v)) { h.kind = hCalCancel; return h; }
        }
        else if (st == CoilminesProcessor::calDone || st == CoilminesProcessor::calFailed)
        {
            if (st == CoilminesProcessor::calDone && profButtonRect (3).contains (v)) { h.kind = hCalKeep; return h; }
            if (st == CoilminesProcessor::calDone && profButtonRect (6).contains (v)) { h.kind = hCalKeepAs; return h; }
            if (profButtonRect (4).contains (v)) { h.kind = hCalRetry; return h; }
        }
        return h;
    }
    if (pickOpen && inScr)
    {
        for (int i = 0; i < 3; ++i) if (pickRect (0, i).contains (v)) { h.kind = hPickSet; h.a = i; return h; }
        for (int i = 0; i < 2; ++i) if (pickRect (1, i).contains (v)) { h.kind = hPickPos; h.a = i; return h; }
        if (pickRect (2).contains (v)) { h.kind = hCalOpen; return h; }
        if (pickRect (7).contains (v)) { h.kind = hPickAll; return h; }
        if (pickRect (5).contains (v)) { h.kind = hPickCancel; return h; }
        if (pickRect (6).contains (v)) { h.kind = hPickSelect; return h; }
        const auto& gr = brandGroups();
        for (int i = 0; i <= (int) gr.size(); ++i) if (pickRect (3, i).contains (v)) { h.kind = hPickBrand; h.a = i; return h; }
        if (pickBrand < (int) gr.size())
            for (int i = 0; i < pickVisibleRows(); ++i)
                if (pickScroll + i < gr[(size_t) pickBrand].items.size() && pickRect (4, i).contains (v)) { h.kind = hPickModel; h.a = gr[(size_t) pickBrand].items[pickScroll + i]; return h; }
        return h;
    }
    if (! calOpen && calOpenRect().contains (v)) { h.kind = hCalOpen; return h; }
    if (! calOpen && Rectangle<float> (frameW * 0.5f + 10, screen.getY() + 30, screen.getRight() - frameW * 0.5f - 20, 34).contains (v)) { h.kind = hTarget; return h; }
    for (int i = 0; i < 5; ++i)
        if (switches[i].r.withSizeKeepingCentre (76.0f, switches[i].r.getHeight() + 44.0f).contains (u))
        {
            // clic : position la plus proche du curseur (2 positions : haut / bas ; 3 : haut / milieu / bas) ;
            // inscription du haut = position haute, du bas = position basse ; « 1+2 » / « 2 » a droite = milieu
            float t = jlimit (0.0f, 0.999f, (u.y - switches[i].r.getY()) / switches[i].r.getHeight());
            if (switchPositions[i] == 3 && u.x > switches[i].r.getRight() + 2 && t > 0.3f && t < 0.7f) t = 0.5f;
            h.kind = hSwitch; h.a = i;
            const int vis = jlimit (0, switchPositions[i] - 1, (int) (t * (float) switchPositions[i]));
            h.b = valueForSwitch (i, switchPositions[i] == 2 ? vis : vis);
            return h;
        }
    if (btnMatch.expanded (4).contains (u)) { h.kind = hMatch; return h; }
    if (btnPeak.expanded (4).contains (u))  { h.kind = hPeak; return h; }
    if (fsAB.contains (u)) { h.kind = hFsAB; return h; }
    if (fsBypass.contains (u)) { h.kind = hFsBypass; return h; }
    return h;
}

int CoilminesEditor::learnIndexForHit (const Hit& h) const
{
    switch (h.kind)
    {
        case hSwitch:   return CoilminesProcessor::learnIndexOf (switchParam[jlimit (0, 4, h.a)]);
        case hMatch:    return CoilminesProcessor::learnIndexOf ("match");
        case hPeak:     return CoilminesProcessor::learnIndexOf ("peak");
        case hFsAB:     return CoilminesProcessor::learnIndexOf ("abc");
        case hFsBypass: return CoilminesProcessor::learnIndexOf ("footswitch");
        default:        return -1;
    }
}

void CoilminesEditor::toggleParam (const char* id)
{
    if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture(); }
}

void CoilminesEditor::setChoice (const char* id, int idx)
{
    if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) idx)); p->endChangeGesture(); }
}

void CoilminesEditor::mouseDown (const MouseEvent& e)
{
    const auto u = e.position / unitScale();
    if (e.mods.isPopupMenu()) { showContextMenu (learnIndexForHit (hitAt (u))); return; }
    pressAt (u);
}

// outil de test : zones cliquables reelles (unites de la facade) et clic simule
Rectangle<float> CoilminesEditor::debugRect (const String& n) const
{
    const auto s = layout::screen;
    Rectangle<float> v;
    if (n == "calOpen") v = calOpenRect();
    else if (n == "calClose") v = calCloseRect();
    else if (n.startsWith ("card")) v = profCardRect (n.getTrailingIntValue());
    else if (n.startsWith ("btn")) v = profButtonRect (n.getTrailingIntValue());
    else if (n.startsWith ("pos")) v = { s.getX() + 26 + 66 + n.getTrailingIntValue() * 92.0f, s.getY() + 64, 84, 24 };
    else if (n == "target") v = { layout::frameW * 0.5f + 10, s.getY() + 30, s.getRight() - layout::frameW * 0.5f - 20, 34 };
    else if (n.startsWith ("pickSet")) v = pickRect (0, n.getTrailingIntValue());
    else if (n.startsWith ("pick")) v = pickRect (n.getTrailingIntValue());
    return v.transformedBy (layout::screenToReal());
}

void CoilminesEditor::pressAt (Point<float> u)
{
    const auto h = hitAt (u);
    if (statusAlpha > 0.0f && layout::presetRect.contains (u)) statusUntil = 0;
    pressedHit = h;
    switch (h.kind)
    {
        case hPresetPrev: proc.stepPreset (-1); break;
        case hPresetNext: proc.stepPreset (1); break;
        case hPresetName: showPresetMenu(); break;
        case hSwitch:
            setChoice (switchParam[h.a], h.b); askRepaintUnits (switchArea (h.a));
            if (h.a == 0 || h.a == 1 || h.a == 3)
            {   // un selecteur filtre bouge : les filtres s'appliquent et l'ecran de choix des micros s'ouvre
                setChoice ("fOn", 1); pickFromSwitch = true;
                if (! pickOpen && ! calOpen) openPicker(); else if (pickOpen) { pickerSync(); askRepaintUnits (layout::mainScreen); }
            }
            break;
        case hMatch:      toggleParam ("match"); askRepaintUnits (buttonArea (0)); break;
        case hPeak:       toggleParam ("peak"); askRepaintUnits (buttonArea (1)); break;
        case hCalOpen:    closePicker (true); openCalibration(); break;
        case hCalClose:   calOpen = false; if (proc.calState.load() == CoilminesProcessor::calListening || proc.calState.load() == CoilminesProcessor::calSweeping) proc.cancelProfile(); repaint(); break;
        case hTarget:     pickFromSwitch = false; openPicker(); break;
        case hPickSet:
        {
            pickSet = h.a;
            setChoice ("abc", h.a);        // le jeu edite devient le jeu actif : on entend ce qu'on choisit
            pickFromSwitch = true;         // A / B / C : le curseur se place sur la premiere marque
            pickerSync(); repaint(); break;
        }
        case hPickPos:
        {
            pickPos = h.a;
            pickerSync(); repaint(); break;
        }
        case hPickBrand:
            pickFromSwitch = false;
            pickerSelectBrand (h.a);
            if (h.a == (int) brandGroups().size()) setChoice (pickSlotId(), CoilminesProcessor::noneIndex());
            break;
        case hPickModel:
            pickFromSwitch = false;
            if (pickBoth()) pickPos = coil::pickups[CoilminesProcessor::targetList()[h.a]].pos == 2 ? 1 : 0;   // 1+2 : chevalet ou manche selon le micro
            setChoice (pickSlotId(), h.a); repaint(); break;
        case hPickCancel: closePicker (false); break;
        case hPickAll:    toggleParam ("fOn"); break;      // la liste se resynchronise au tick suivant
        case hPickSelect: closePicker (true); break;
        case hFsAB:       setChoice ("abc", (roundToInt (proc.plain ("abc")) + 1) % 3); askRepaintUnits (layout::fsABLed); break;
        case hFsBypass:   toggleParam ("footswitch"); askRepaintUnits (layout::fsBypassLed.getUnion ({ 85.0f, 676.0f, 125.0f, 38.0f })); break;
        case hCalGuitar:
            buildGuitarMenu (0).showMenuAsync (PopupMenu::Options().withMousePosition(),
                [safe = Component::SafePointer<CoilminesEditor> (this)] (int r) { if (safe != nullptr && r > 0) safe->handleGuitarMenu (r); });
            break;
        case hCalPos:     calProfPos = h.a; askRepaintUnits (layout::mainScreen); break;
        case hCalMode:    calMode = h.a; askRepaintUnits (layout::mainScreen); break;
        case hCalStart:   proc.startProfile (calProfPos, calMode); askRepaintUnits (layout::mainScreen); break;
        case hCalNext:    proc.nextProfileStep(); askRepaintUnits (layout::mainScreen); break;
        case hCalCancel:  proc.cancelProfile(); askRepaintUnits (layout::mainScreen); break;
        case hCalSaveAs:  askSaveGuitarAs (false); break;
        case hCalKeepAs:  askSaveGuitarAs (true); break;
        case hCalKeep:    proc.acceptProfile(); showMessage (String (calProfPos == 1 ? "BRIDGE" : "NECK") + " PICKUP PROFILED"); askRepaintUnits (layout::mainScreen); break;
        case hCalRetry:   proc.cancelProfile(); proc.calState = CoilminesProcessor::calIdle; askRepaintUnits (layout::mainScreen); break;
        default: break;
    }
}

void CoilminesEditor::mouseDrag (const MouseEvent& e)
{
    if (pressedHit.kind != hSwitch) return;
    // glisser un selecteur vers le haut ou le bas
    const auto& r = layout::switches[pressedHit.a].r;
    const int n = switchPositions[pressedHit.a];
    const float t = jlimit (0.0f, 0.999f, (e.position.y / unitScale() - r.getY()) / r.getHeight());
    const int p = valueForSwitch (pressedHit.a, jlimit (0, n - 1, (int) (t * (float) n)));
    if (p != roundToInt (proc.plain (switchParam[pressedHit.a])))
    {
        setChoice (switchParam[pressedHit.a], p); askRepaintUnits (switchArea (pressedHit.a));
        if (pressedHit.a == 0 || pressedHit.a == 1 || pressedHit.a == 3) pickFromSwitch = true;
        if (pickOpen) { pickerSync(); askRepaintUnits (layout::mainScreen); }
    }
}

void CoilminesEditor::mouseUp (const MouseEvent&)
{
    if (pressedHit.kind == hFsAB) askRepaintUnits (layout::fsABLed);
    if (pressedHit.kind == hFsBypass) askRepaintUnits (layout::fsBypassLed.getUnion ({ 85.0f, 676.0f, 125.0f, 38.0f }));
    if (pressedHit.kind == hMatch) askRepaintUnits (buttonArea (0));
    if (pressedHit.kind == hPeak) askRepaintUnits (buttonArea (1));
    pressedHit = {};
}

void CoilminesEditor::mouseMove (const MouseEvent& e)
{
    const auto h = hitAt (e.position / unitScale());
    const int hz = h.kind == hPresetPrev ? 1 : h.kind == hPresetName ? 2 : h.kind == hPresetNext ? 3 : 0;
    if (hz != hoverPreset) { hoverPreset = hz; askRepaintUnits (layout::presetRect.expanded (3)); }
    setMouseCursor (h.kind != hNone ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void CoilminesEditor::mouseExit (const MouseEvent&) { if (hoverPreset != 0) { hoverPreset = 0; askRepaintUnits (layout::presetRect.expanded (3)); } }

void CoilminesEditor::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const auto h = hitAt (e.position / unitScale());
    const int d = w.deltaY > 0 ? 1 : (w.deltaY < 0 ? -1 : 0);
    if (d == 0) return;
    const auto u = e.position / unitScale();
    const auto v = u.transformedBy (layout::screenToReal().inverted());
    if (pickOpen && layout::mainScreen.contains (u) && pickBrand < (int) brandGroups().size()
        && pickRect (4, 0).withHeight (24.0f * (float) pickVisibleRows()).contains (v))
    {
        const int n = brandGroups()[(size_t) pickBrand].items.size();
        pickScroll = jlimit (0, jmax (0, n - pickVisibleRows()), pickScroll - d);
        askRepaintUnits (layout::mainScreen); return;
    }
    if (h.kind == hSwitch)
    {
        const int vis = jlimit (0, switchPositions[h.a] - 1, visualForSwitch (h.a, roundToInt (proc.plain (switchParam[h.a]))) - d);
        setChoice (switchParam[h.a], valueForSwitch (h.a, vis));
        if (h.a == 0 || h.a == 1 || h.a == 3)
        {
            setChoice ("fOn", 1); pickFromSwitch = true;
            if (! pickOpen && ! calOpen) openPicker(); else if (pickOpen) { pickerSync(); askRepaintUnits (layout::mainScreen); }
        }
    }
}

//==============================================================================
// Ecran de choix du micro cible : marques a gauche, modeles a droite (remplace le tambour)
//==============================================================================
// liste filtree par les selecteurs de la facade : 6 / 7 cordes, simple bobinage / humbucker, passif / actif
bool CoilminesEditor::pickupPassesFilters (int targetIdx, int mask) const
{
    const auto& d = coil::pickups[CoilminesProcessor::targetList()[targetIdx]];
    const String t (d.type);
    const bool seven = d.strings == 7, active = d.kind != 0;
    const bool single = d.kind == 0 && (t == "SC" || t == "TB" || t == "TN" || t == "P90");
    // la liste ne montre que les micros de l'emplacement edite : chevalet (Pickup 1) ou manche (Pickup 2)
    if (pickBoth()) { if (d.pos != 0 && d.pos != 2) return false; }     // Pickup 1+2 : chevalet et manche de chaque marque
    else if (d.pos != (pickPos == 0 ? 0 : 2)) return false;
    return ((mask & 1) == 0 || seven == (proc.plain ("fStrings") > 0.5f))
        && ((mask & 2) == 0 || single == (proc.plain ("fCoil") < 0.5f))
        && ((mask & 4) == 0 || active == (proc.plain ("fActive") > 0.5f));
}

std::vector<CoilminesEditor::BrandGroup> CoilminesEditor::brandGroups() const
{
    std::vector<BrandGroup> gr;
    const auto& l = CoilminesProcessor::targetList();
    // 1 = cordes, 2 = bobinage, 4 = electronique : on garde le plus de filtres possible sans vider la liste
    int mask = 0;
    for (int m : { 7, 6, 3, 2, 5, 4, 1, 0 })
        if (proc.plain ("fOn") > 0.5f)
    {
        bool any = false;
        for (int i = 0; i < l.size() && ! any; ++i) any = pickupPassesFilters (i, m);
        if (any) { mask = m; break; }
    }
    filterMask = mask;
    for (int i = 0; i < l.size(); ++i)
    {
        if (! pickupPassesFilters (i, mask)) continue;
        const String b (coil::pickups[l[i]].brand);
        BrandGroup* g = nullptr;
        for (auto& x : gr) if (x.name == b) g = &x;
        if (g == nullptr) { gr.push_back ({ b, {} }); g = &gr.back(); }
        g->items.add (i);
    }
    if (pickBoth())
        for (auto& x : gr)
        {
            Array<int> br, nk;
            for (int i : x.items) (coil::pickups[l[i]].pos == 2 ? br : nk).add (i);
            x.items = br; x.items.addArray (nk);
        }
    return gr;
}

void CoilminesEditor::pickerSync()
{
    // marque du micro de l'emplacement edite (sinon la premiere de la liste filtree, ou la ligne None)
    const int cur = roundToInt (proc.plain (pickSlotId()));
    const auto gr = brandGroups();
    pickBrand = cur >= CoilminesProcessor::noneIndex() || gr.empty() ? (int) gr.size() : 0;
    pickScroll = 0;
    for (size_t b = 0; b < gr.size(); ++b)
        if (const int k = gr[b].items.indexOf (cur); k >= 0) { pickBrand = (int) b; pickScroll = jmax (0, k - pickVisibleRows() + 1); }
    if (pickKeepBrand)
    {   // selecteur Pickup : on reste dans la marque parcourue (si elle a des micros pour la nouvelle position), liste remise en haut
        pickKeepBrand = false;
        for (size_t b = 0; b < gr.size(); ++b) if (gr[b].name == pickBrandName) { pickBrand = (int) b; pickScroll = 0; return; }
        if (! gr.empty()) { pickBrand = 0; pickScroll = 0; }
        return;
    }
    if (pickFromSwitch && ! gr.empty() && pickBrand != 0)
    {   // ouvert ou filtre par un selecteur : le curseur se place toujours sur la premiere marque
        pickBrand = 0; pickScroll = 0;
    }
}

Rectangle<float> CoilminesEditor::calOpenRect() const
{
    return pickRect (2);              // meme place que le CALIBRATE de l'ecran de choix
}

Rectangle<float> CoilminesEditor::calCloseRect() const
{
    return pickRect (2);              // CLOSE : a la place du bouton CALIBRATE, d'un ecran a l'autre
}

int CoilminesEditor::pickVisibleRows() const { return 7; }     // dessous : apercu de la courbe du micro

Rectangle<float> CoilminesEditor::pickRect (int part, int i) const
{
    const auto s = layout::screen;
    const float x0 = s.getX() + 20, top = s.getY(), split = 192;
    switch (part)
    {
        case 0:  return { x0 + i * 40.0f, top + 10, 34, 22 };                    // A / B / C
        case 1:  return { x0 + 134 + i * 80.0f, top + 10, 74, 22 };              // NECK / BRIDGE
        case 2:  return { s.getRight() - 20 - 112, top + 9, 112, 24 };           // CALIBRATE
        case 7:  return { x0 + 134 + 2 * 80.0f + 16, top + 10, 112, 22 };        // ALL PICKUPS (filtres coupes)
        case 3:  return { s.getX(), top + 60 + i * 24.0f, split, 24 };           // marque
        case 4:  return { s.getX() + split + 1, top + 60 + i * 24.0f, s.getWidth() - split - 1, 24 };   // modele
        case 5:  return { s.getRight() - 20 - 96 - 10 - 88, s.getBottom() - 37, 88, 26 };   // CANCEL
        case 6:  return { s.getRight() - 20 - 96, s.getBottom() - 37, 96, 26 };   // SELECT
        default: return {};
    }
}

const char* CoilminesEditor::pickSlotId() const
{
    const char* ids[3][2] = { { "aNeck", "aBridge" }, { "bNeck", "bBridge" }, { "cNeck", "cBridge" } };
    return ids[jlimit (0, 2, pickSet)][pickPos == 0 ? 0 : 1];
}

void CoilminesEditor::openPicker()
{
    for (int i = 0; i < 6; ++i) pickSaved[i] = roundToInt (proc.plain (pickIds[i]));
    pickSaved[6] = roundToInt (proc.plain ("abc"));
    pickSet = pickSaved[6];
    pickPos = roundToInt (proc.plain ("position")) == 0 ? 0 : 1;
    lastPickerPz = roundToInt (proc.plain ("position"));
    pickerSync();
    calOpen = false; pickOpen = true;
    repaint();
}

void CoilminesEditor::closePicker (bool keep)
{
    if (! pickOpen) return;
    if (! keep)
    {
        for (int i = 0; i < 6; ++i) if (roundToInt (proc.plain (pickIds[i])) != pickSaved[i]) setChoice (pickIds[i], pickSaved[i]);
        if (roundToInt (proc.plain ("abc")) != pickSaved[6]) setChoice ("abc", pickSaved[6]);
    }
    pickOpen = false; pickFromSwitch = false; lastPickerPz = -1;
    repaint();
}

void CoilminesEditor::mouseDoubleClick (const MouseEvent& e)
{
    if (pickOpen && hitAt (e.position / unitScale()).kind == hPickModel) closePicker (true);   // double-clic sur un modele = SELECT
}

static String pickupSpecs (const coil::PickupDef& d)
{
    const String t (d.type);
    String s = t;
    if (d.kind == 1) s = "ACTIVE"; else if (d.kind == 2) s = "ACTIVE  (FLUENCE)";
    else if (t == "HB") s = "HUMBUCKER"; else if (t == "SC") s = "SINGLE COIL"; else if (t == "P90") s = "P-90";
    else if (t == "TB") s = "TELE BRIDGE"; else if (t == "TN") s = "TELE NECK"; else if (t == "WR") s = "WIDE RANGE";
    const String dot = String::fromUTF8 ("  \xc2\xb7  ");
    s << dot << (d.pos == 2 ? "BRIDGE" : d.pos == 0 ? "NECK" : "MIDDLE");
    if (d.strings == 7) s << dot << "7 STRINGS";
    if (d.kind == 0 && d.R > 0) s << dot << String (d.R / 1000.0f, 1) << String::fromUTF8 (" k\xce\xa9") << dot << String (d.L, 1) << " H";
    return s;
}

void CoilminesEditor::drawPicker (Graphics& g)
{
    const auto s = layout::screen;
    const Colour dim = amber.withMultipliedBrightness (0.42f), dim2 = amber.withMultipliedBrightness (0.22f);
    const Colour soft (0xffcfcfd4), grey (0xff8f8f95);
    const float top = s.getY(), split = 192;
    const auto gr = brandGroups();
    const int cur = roundToInt (proc.plain (pickSlotId()));
    const bool none = cur >= CoilminesProcessor::noneIndex();

    auto pill = [&] (Rectangle<float> r, const String& t, bool on, float em)
    {
        g.setColour (on ? amber.withAlpha (0.20f) : Colours::transparentBlack); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? amber : amber.withMultipliedBrightness (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, on ? 1.4f : 1.0f);
        drawText (g, t, em, r.getCentreX(), r.getCentreY() + 0.5f, on ? amber : amber.withMultipliedBrightness (0.62f), 0.14f, 0);
    };
    // en-tete : jeu A / B, micro manche / chevalet, CALIBRATE
    for (int i = 0; i < 3; ++i) pill (pickRect (0, i), String::charToString ((juce_wchar) ('A' + i)), pickSet == i, 10.0f);
    const bool both = pickBoth();
    for (int i = 0; i < 2; ++i) pill (pickRect (1, i), i == 0 ? "NECK" : "BRIDGE", both || pickPos == i, 9.0f);
    const char* slotIds[3][2] = { { "aNeck", "aBridge" }, { "bNeck", "bBridge" }, { "cNeck", "cBridge" } };
    const int curN = roundToInt (proc.plain (slotIds[jlimit (0, 2, pickSet)][0])), curB = roundToInt (proc.plain (slotIds[jlimit (0, 2, pickSet)][1]));
    const int noneI = CoilminesProcessor::noneIndex();
    pill (pickRect (7), "ALL PICKUPS", proc.plain ("fOn") < 0.5f, 9.0f);
    {
        const auto r = pickRect (2);
        const Colour cc = proc.display().calibrated ? Colour (0xff6fdc7c) : redAcc;
        g.setColour (cc.withAlpha (0.12f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (cc); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.2f);
        g.drawEllipse (r.getX() + 12, r.getCentreY() - 4.5f, 9, 9, 1.4f);
        g.fillEllipse (r.getX() + 14.8f, r.getCentreY() - 1.7f, 3.4f, 3.4f);
        drawText (g, "CALIBRATE", 9.5f, r.getCentreX() + 8, r.getCentreY() + 0.5f, cc, 0.16f, 0);
    }
    g.setColour (dim2);
    g.drawLine (s.getX(), top + 42, s.getRight(), top + 42, 1.0f);
    g.drawLine (s.getX() + split, top + 42, s.getX() + split, s.getBottom() - 46, 1.0f);
    g.drawLine (s.getX(), s.getBottom() - 46, s.getRight(), s.getBottom() - 46, 1.0f);
    drawText (g, "BRAND", 8.0f, s.getX() + 14, top + 52, dim, 0.18f, 1);
    if (pickBrand < (int) gr.size())
        drawText (g, String::fromUTF8 ("MODEL  \xc2\xb7  ") + gr[(size_t) pickBrand].name.toUpperCase(), 8.0f, s.getX() + split + 15, top + 52, dim, 0.18f, 1);
    {   // filtre des selecteurs de la facade
        const String dot = String::fromUTF8 ("  \xc2\xb7  ");
        // filtre ignore (il viderait la liste) : affiche « ANY ... »
        const String ft = proc.plain ("fOn") < 0.5f ? String::fromUTF8 ("ALL PICKUPS  \xc2\xb7  MOVE A SWITCH TO FILTER") :
                          String ((filterMask & 1) == 0 ? "ANY STRINGS" : proc.plain ("fStrings") > 0.5f ? "7 STRINGS" : "6 STRINGS")
                        + dot + ((filterMask & 2) == 0 ? "ANY COIL" : proc.plain ("fCoil") > 0.5f ? "HUMBUCKER" : "SINGLE COIL")
                        + dot + ((filterMask & 4) == 0 ? "ANY TYPE" : proc.plain ("fActive") > 0.5f ? "ACTIVE" : "PASSIVE");
        drawText (g, ft, 8.0f, s.getRight() - 16, top + 52, filterMask == 7 || proc.plain ("fOn") < 0.5f ? amber.withMultipliedBrightness (0.62f) : redAcc, 0.14f, 2);
    }

    auto highlight = [&] (Rectangle<float> r)
    {
        g.setGradientFill (ColourGradient (redAcc.withAlpha (0.28f), r.getX(), 0, redAcc.withAlpha (0.05f), r.getRight(), 0, false));
        g.fillRect (r);
        g.setColour (redAcc); g.fillRect (r.withWidth (2.5f));
    };
    // colonne des marques (+ aucun micro cible)
    for (int i = 0; i <= (int) gr.size(); ++i)
    {
        const auto r = pickRect (3, i);
        const bool isNone = i == (int) gr.size();
        const bool sel = isNone ? (none && pickBrand == i) : pickBrand == i;
        if (sel) highlight (r);
        g.setColour (Colours::white.withAlpha (0.035f)); g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getBottom(), 1.0f);
        if (isNone)
        {
            g.setColour (sel ? amber : grey); g.setFont (Font (FontOptions (medFace).withPointHeight (10.5f)));
            g.drawText ("None  (source, raw)", r.withTrimmedLeft (14), Justification::centredLeft, true);
        }
        else
        {
            g.setColour (sel ? amber : white); g.setFont (Font (FontOptions (medFace).withPointHeight (12.5f)));
            g.drawText (gr[(size_t) i].name, r.withTrimmedLeft (14).withTrimmedRight (30), Justification::centredLeft, true);
            g.setColour (Colour (0xff6b5a45)); g.setFont (Font (FontOptions (medFace).withPointHeight (8.5f)));
            g.drawText (String (gr[(size_t) i].items.size()), r.withTrimmedRight (12), Justification::centredRight, false);
        }
    }
    // colonne des modeles : nom + etiquettes courtes (7 cordes, B / N)
    if (pickBrand < (int) gr.size())
    {
        const auto& items = gr[(size_t) pickBrand].items;
        const auto& l = CoilminesProcessor::targetList();
        for (int i = 0; i < pickVisibleRows() && pickScroll + i < items.size(); ++i)
        {
            const int ti = items[pickScroll + i];
            const auto& d = coil::pickups[l[ti]];
            const auto r = pickRect (4, i);
            const bool sel = both ? (ti == curB || ti == curN) : ti == cur;
            if (sel) highlight (r);
            g.setColour (Colours::white.withAlpha (0.035f)); g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getBottom(), 1.0f);
            g.setColour (sel ? amber : white); g.setFont (Font (FontOptions (medFace).withPointHeight (12.5f)));
            g.drawText (d.model, r.withTrimmedLeft (15).withTrimmedRight (200), Justification::centredLeft, true);
            // etiquettes en bout de ligne (de droite a gauche) : 7 STR, type, position
            float cx = r.getRight() - 14;
            auto chip = [&] (const String& t)
            {
                const float w = (float) t.length() * 6.2f + 14.0f;
                const auto c = Rectangle<float> (cx - w, r.getCentreY() - 7.5f, w, 15);
                g.setColour (redAcc.withAlpha (sel ? 0.85f : 0.45f)); g.drawRoundedRectangle (c.reduced (0.5f), 3.5f, 1.0f);
                drawText (g, t, 7.5f, c.getCentreX(), c.getCentreY() + 0.5f, sel ? Colours::white : amber.withAlpha (0.82f), 0.12f, 0);
                cx -= w + 5;
            };
            const String ty (d.type);
            if (d.strings == 7) chip ("7 STR");
            chip (d.kind == 1 ? "EMG" : d.kind == 2 ? "FLUENCE" : ty == "TB" || ty == "TN" ? "TELE" : ty == "P90" ? "P-90" : ty);
            chip (d.pos == 2 ? "BRIDGE" : d.pos == 0 ? "NECK" : "MIDDLE");
        }
        if (items.size() > pickVisibleRows())   // petite barre de defilement
        {
            const float y0 = top + 62, hh = 24.0f * (float) pickVisibleRows() - 4;
            const float bh = hh * (float) pickVisibleRows() / (float) items.size();
            const float by = y0 + (hh - bh) * (float) pickScroll / (float) (items.size() - pickVisibleRows());
            g.setColour (amber.withAlpha (0.45f)); g.fillRoundedRectangle (s.getRight() - 4, by, 2.5f, bh, 1.2f);
        }
    }
    else
    {
        g.setColour (soft); g.setFont (Font (FontOptions (medFace).withPointHeight (11.0f)));
        g.drawText (none || gr.empty() ? (gr.empty() ? "No pickup matches the switches : change them below the screen."
                                                      : "No target pickup : the source guitar is heard raw.")
                                       : "Choose a brand.", pickRect (4, 4).withHeight (24), Justification::centred, false);
    }
    {   // apercu en bas a droite : reponse du micro choisi (trait) et de ton micro d'origine (tirets), montes dans la guitare
        const auto area = Rectangle<float> (s.getX() + split + 15, top + 60 + 24.0f * (float) pickVisibleRows() + 8, s.getRight() - 16 - (s.getX() + split + 15), 0)
                              .withBottom (s.getBottom() - 54);
        g.setColour (dim2); g.drawLine (s.getX() + split, area.getY() - 4, s.getRight(), area.getY() - 4, 1.0f);
        const auto ga = area.withTrimmedTop (16);
        std::vector<double> fs;
        for (int i = 0; i < 64; ++i) fs.push_back (60.0 * std::pow (16000.0 / 60.0, i / 63.0));
        const float lo = -40.0f, hi = 8.0f;
        auto xOf = [&] (double f) { return ga.getX() + (float) (std::log (f / 60.0) / std::log (16000.0 / 60.0)) * ga.getWidth(); };
        auto yOf = [&] (double d) { return ga.getY() + (hi - jlimit ((double) lo, (double) hi, d)) / (hi - lo) * ga.getHeight(); };
        for (double f : { 100.0, 1000.0, 10000.0 }) { g.setColour (dim2); g.drawLine (xOf (f), ga.getY(), xOf (f), ga.getBottom(), 1.0f); }
        for (double d : { 0.0, -12.0, -24.0, -36.0 }) { g.setColour (d == 0.0 ? dim2.brighter (0.4f) : dim2); g.drawLine (ga.getX(), yOf (d), ga.getRight(), yOf (d), 1.0f); }
        auto curve = [&] (const std::vector<double>& db, Colour c, bool dashed, float w)
        {
            Path p;
            for (size_t i = 0; i < fs.size(); ++i) { const float x = xOf (fs[i]), y = (float) yOf (db[i]); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
            g.setColour (c);
            if (dashed) { Path d; const float dl[] = { 5.0f, 4.0f }; PathStrokeType (w).createDashedStroke (d, p, dl, 2); g.fillPath (d); }
            else g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
        };
        const auto& tl = CoilminesProcessor::targetList();
        if (both)
        {   // 1+2 : chevalet (rouge) et manche (blanc), chacun avec ton micro d'origine en tirets
            curve (proc.pickupCurve (-1, 2, fs), redAcc.withAlpha (0.55f), true, 1.3f);
            curve (proc.pickupCurve (-1, 0, fs), soft.withAlpha (0.45f), true, 1.3f);
            if (curB < noneI) curve (proc.pickupCurve (tl[curB], 2, fs), redAcc, false, 2.0f);
            if (curN < noneI) curve (proc.pickupCurve (tl[curN], 0, fs), soft, false, 2.0f);
            g.setColour (redAcc); g.drawLine (area.getX(), area.getY() + 6, area.getX() + 14, area.getY() + 6, 2.0f);
            drawText (g, "BRIDGE", 7.5f, area.getX() + 20, area.getY() + 6.5f, redAcc, 0.14f, 1);
            g.setColour (soft); g.drawLine (area.getX() + 76, area.getY() + 6, area.getX() + 90, area.getY() + 6, 2.0f);
            drawText (g, "NECK", 7.5f, area.getX() + 96, area.getY() + 6.5f, soft, 0.14f, 1);
        }
        else
        {
            const int posC = pickPos == 0 ? 0 : 2;
            curve (proc.pickupCurve (-1, posC, fs), grey, true, 1.4f);
            if (! none) curve (proc.pickupCurve (tl[cur], posC, fs), redAcc, false, 2.0f);
            g.setColour (redAcc); g.drawLine (area.getX(), area.getY() + 6, area.getX() + 14, area.getY() + 6, 2.0f);
            const String nm = none ? String ("NO TARGET") : String (coil::pickups[tl[cur]].model).toUpperCase();
            drawText (g, nm, 7.5f, area.getX() + 20, area.getY() + 6.5f, redAcc, 0.14f, 1);
        }
        for (int k = 0; k < 3; ++k) { g.setColour (grey); g.drawLine (area.getRight() - 96 + k * 6.0f, area.getY() + 6, area.getRight() - 92 + k * 6.0f, area.getY() + 6, 1.4f); }
        drawText (g, "YOUR PICKUP", 7.5f, area.getRight(), area.getY() + 6.5f, grey, 0.14f, 2);
    }
    // pied : micro choisi + CANCEL / SELECT
    const float x0 = s.getX() + 20;
    if (both)
    {
        auto nameOf = [&] (int t) { return t >= noneI ? String ("None") : String (coil::pickups[CoilminesProcessor::targetList()[t]].brand) + " " + coil::pickups[CoilminesProcessor::targetList()[t]].model; };
        drawText (g, "B", 9.0f, x0, s.getBottom() - 32, redAcc, 0.1f, 1);
        drawText (g, "N", 9.0f, x0, s.getBottom() - 14, soft, 0.1f, 1);
        g.setFont (Font (FontOptions (medFace).withPointHeight (11.0f)));
        g.setColour (pickPos == 1 ? amber : soft);
        g.drawText (nameOf (curB), Rectangle<float> (x0 + 14, s.getBottom() - 41, 300, 18), Justification::centredLeft, true);
        g.setColour (pickPos == 0 ? amber : soft);
        g.drawText (nameOf (curN), Rectangle<float> (x0 + 14, s.getBottom() - 23, 300, 18), Justification::centredLeft, true);
    }
    else if (none)
    {
        g.setColour (amber); g.setFont (Font (FontOptions (medFace).withPointHeight (12.5f)));
        g.drawText ("None  (source pickup)", Rectangle<float> (x0, s.getBottom() - 42, 260, 20), Justification::centredLeft, true);
        drawText (g, "THE GUITAR IS HEARD RAW", 7.5f, x0, s.getBottom() - 15, grey, 0.10f, 1);
    }
    else
    {
        const auto& d = coil::pickups[CoilminesProcessor::targetList()[cur]];
        g.setColour (amber); g.setFont (Font (FontOptions (medFace).withPointHeight (12.5f)));
        g.drawText (String (d.brand) + String::fromUTF8 (" \xc2\xb7 ") + d.model, Rectangle<float> (x0, s.getBottom() - 42, 290, 20), Justification::centredLeft, true);
        drawText (g, pickupSpecs (d), 7.5f, x0, s.getBottom() - 15, grey, 0.10f, 1);
    }
    {
        const auto c = pickRect (5);
        g.setColour (amber.withMultipliedBrightness (0.5f)); g.drawRoundedRectangle (c.reduced (0.5f), c.getHeight() * 0.5f, 1.2f);
        drawText (g, "CANCEL", 10.0f, c.getCentreX(), c.getCentreY() + 0.5f, amber.withMultipliedBrightness (0.7f), 0.18f, 0);
        const auto o = pickRect (6);
        g.setColour (redAcc); g.fillRoundedRectangle (o, o.getHeight() * 0.5f);
        drawText (g, "SELECT", 10.0f, o.getCentreX(), o.getCentreY() + 0.5f, Colours::white, 0.18f, 0);
    }
}

void CoilminesEditor::showPresetMenu()
{
    // plus de presets d'usine : Default (sans micro cible) + presets utilisateur, Save / Delete
    PopupMenu m;
    m.addItem (100, "Default  (no target)", true, proc.presetIsFactory());
    const auto users = proc.userPresetNames();
    if (! users.isEmpty())
    {
        m.addSectionHeader ("User presets");
        for (int i = 0; i < users.size(); ++i) m.addItem (1000 + i, users[i], true, ! proc.presetIsFactory() && proc.presetName() == users[i]);
    }
    m.addSeparator();
    m.addItem (90, "Save preset...");
    const bool canDelete = ! proc.presetIsFactory() && users.contains (proc.presetName());
    m.addItem (91, canDelete ? "Delete \"" + proc.presetName() + "\"" : String ("Delete preset"), canDelete);
    m.setLookAndFeel (&menuLnf);
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (scaled (layout::presetRect))),
        [safe = Component::SafePointer<CoilminesEditor> (this), users] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 90) safe->askSavePreset();
            else if (r == 91) safe->askDeletePreset (safe->proc.presetName());
            else if (r == 100) safe->proc.applyFactoryPreset (0);
            else if (r >= 1000) safe->proc.loadUserPreset (users[r - 1000]);
        });
}

void CoilminesEditor::askDeletePreset (const String& name)
{
    if (name.isEmpty()) return;
    AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Delete preset", "Delete the user preset \"" + name + "\" ?", "Delete", "Cancel", this,
        ModalCallbackFunction::create ([safe = Component::SafePointer<CoilminesEditor> (this), name] (int r)
        {
            if (safe == nullptr || r != 1) return;
            if (safe->proc.deleteUserPreset (name)) safe->showMessage ("PRESET DELETED");
        }));
}

void CoilminesEditor::askSavePreset()
{
    auto* aw = new AlertWindow ("Save preset", "Name of the user preset:", MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", proc.presetIsFactory() ? proc.presetName() + " (user)" : proc.presetName());
    if (auto* te = aw->getTextEditor ("name")) te->setLookAndFeel (&menuLnf);   // clic droit : menu standard du plugin
    aw->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    aw->enterModalState (true, ModalCallbackFunction::create ([safe = Component::SafePointer<CoilminesEditor> (this), aw] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto name = aw->getTextEditorContents ("name").trim();
        if (name.equalsIgnoreCase ("Default")) { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Save preset", "\"Default\" is reserved."); return; }
        safe->proc.saveUserPreset (name);
    }), true);
}

//==============================================================================
// Menu clic droit (design d'Octopus, ouvert la ou on clique)
//==============================================================================
PopupMenu CoilminesEditor::buildContextMenu (int learnIdx)
{
    using namespace NineHandsMenu;
    PopupMenu menu;
    menu.setLookAndFeel (&menuLnf);
    auto ccText = [this] (int i) { const int cc = proc.ccMap[i].load(); return cc >= 0 ? "CC " + String (cc) : String ("not assigned"); };
    const int lt = proc.learnTarget.load();
    if (learnIdx >= 0)
    {
        const String name = CoilminesProcessor::learnDef (learnIdx).name;
        addHeader (menu, menuLnf.f, icoKnob, amber, name, "MIDI: " + ccText (learnIdx));
        menu.addItem (1000 + learnIdx, "MIDI Learn: " + name, true, lt == learnIdx);
        menu.addItem (1100 + learnIdx, "Clear MIDI: " + name, proc.ccMap[learnIdx].load() >= 0);
        menu.addItem (1200, "Cancel MIDI learn", lt >= 0);
        return menu;
    }
    addHeader (menu, menuLnf.f, icoPedal, amber, "Coilmines", "Pickup modeler  v" + String (JucePlugin_VersionString));
    PopupMenu load, del;
    menu.addItem (100, "Default  (no target)", true, proc.presetIsFactory());
    const auto users = proc.userPresetNames();
    for (int i = 0; i < users.size(); ++i) load.addItem (2000 + i, users[i], true, ! proc.presetIsFactory() && proc.presetName() == users[i]);
    for (int i = 0; i < users.size(); ++i) del.addItem (2500 + i, users[i]);
    if (users.isEmpty()) { load.addItem (1999, "(no user preset yet)", false); del.addItem (1998, "(no user preset yet)", false); }
    menu.addSubMenu ("Load user preset", load);
    menu.addItem (90, "Save user preset...");
    menu.addSubMenu ("Delete user preset", del, ! users.isEmpty());
    menu.addSeparator();

    // micros cibles : jeu A / B, chevalet / manche, ranges par marque
    const char* slotIds[6] = { "aBridge", "aNeck", "bBridge", "bNeck", "cBridge", "cNeck" };
    const char* slotNames[6] = { "Set A : bridge pickup", "Set A : neck pickup", "Set B : bridge pickup", "Set B : neck pickup",
                                 "Set C : bridge pickup", "Set C : neck pickup" };
    const auto& l = CoilminesProcessor::targetList();
    for (int s = 0; s < 6; ++s)
    {
        PopupMenu sub; String brand; PopupMenu brandMenu;
        const int cur = roundToInt (proc.plain (slotIds[s]));
        sub.addItem (3000 + s * 200 + CoilminesProcessor::noneIndex(), "None  (source pickup, raw)", true, cur == CoilminesProcessor::noneIndex());
        sub.addSeparator();
        for (int i = 0; i <= l.size(); ++i)
        {
            const String b = i < l.size() ? String (coil::pickups[l[i]].brand) : String();
            if (b != brand && brand.isNotEmpty()) { sub.addSubMenu (brand, brandMenu); brandMenu = PopupMenu(); }
            if (i == l.size()) break;
            brand = b;
            brandMenu.addItem (3000 + s * 200 + i, CoilminesProcessor::pickupLabel (l[i]).fromFirstOccurrenceOf (brand + " ", false, false), true, cur == i);
        }
        menu.addSubMenu (slotNames[s], sub);
    }
    menu.addItem (95, calOpen ? "Close calibration" : "Calibration...");
    menu.addSubMenu ("Guitar  (" + proc.guitarName() + ")", buildGuitarMenu (5000));
    menu.addSeparator();

    PopupMenu midi;
    midi.addSectionHeader ("MIDI Learn");
    for (int i = 0; i < CoilminesProcessor::numLearn; ++i)
        midi.addItem (1000 + i, "Learn: " + String (CoilminesProcessor::learnDef (i).name) + "  (" + ccText (i) + ")", true, lt == i);
    midi.addSeparator();
    midi.addItem (1200, "Cancel MIDI learn", lt >= 0);
    midi.addItem (1201, "Clear all MIDI assignments");
    midi.addSeparator();
    NineHandsWindow::addMidiFootswitchMode (midi, proc.plain ("midiFsMode") < 0.5f);
    midi.addSeparator();
    NineHandsWindow::addProgramChangeInfo (midi);
    menu.addSubMenu ("MIDI", midi);
    menu.addSeparator();
    const char* names[numSizes] = { "60 %", "75 %", "100 %" };
    const int heights[numSizes] = { sizeHeight (0), sizeHeight (1), sizeHeight (2) };
    PopupMenu engine;
    engine.addItem (1300, "2.0  (new)", true, proc.plain ("engine") < 0.5f);
    engine.addItem (1301, "1.9  (previous sound)", true, proc.plain ("engine") > 0.5f);
    menu.addSubMenu ("Engine", engine);
    menu.addSubMenu ("Plugin size", NineHandsWindow::sizeMenu (JucePlugin_Name, numSizes, names, heights, getHeight()));
    menu.addSubMenu ("Glow intensity", NineHandsWindow::glowMenu (glowPercent));
    return menu;
}

void CoilminesEditor::showContextMenu (int learnIdx)
{
    auto menu = buildContextMenu (learnIdx);
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(),
        [safe = Component::SafePointer<CoilminesEditor> (this), users = proc.userPresetNames()] (int r)
        {
            if (safe == nullptr || r == 0 || r == 9001) return;
            auto& ed = *safe; auto& pr = ed.proc;
            int inst = pr.uiSizeIdx.load();
            const int sz = NineHandsWindow::handleSize (r, JucePlugin_Name, numSizes, inst);
            if (sz >= 0) { pr.uiSizeIdx = inst; ed.setScaledHeight (sizeHeight (sz)); return; }
            if (const int pc = NineHandsWindow::handleGlow (r, JucePlugin_Name)) { ed.glowPercent = pc; ed.repaint(); return; }
            const char* slotIds[6] = { "aBridge", "aNeck", "bBridge", "bNeck", "cBridge", "cNeck" };
            if (r == NineHandsWindow::idLatch || r == NineHandsWindow::idMomentary) ed.setChoice ("midiFsMode", r == NineHandsWindow::idMomentary ? 1 : 0);
            else if (r == 90) ed.askSavePreset();
            else if (r == 95) { if (ed.calOpen) { ed.calOpen = false; ed.repaint(); } else ed.openCalibration(); }
            else if (r >= 5000 && r < 5200) ed.handleGuitarMenu (r - 5000);
            else if (r >= 100 && r < 1000) pr.applyFactoryPreset (r - 100);
            else if (r >= 3000 && r < 4200) ed.setChoice (slotIds[(r - 3000) / 200], (r - 3000) % 200);
            else if (r >= 2500 && r < 2500 + users.size()) ed.askDeletePreset (users[r - 2500]);
            else if (r >= 2000 && r < 2000 + users.size()) pr.loadUserPreset (users[r - 2000]);
            else if (r >= 1000 && r < 1000 + CoilminesProcessor::numLearn) pr.learnTarget.store (r - 1000);
            else if (r >= 1100 && r < 1100 + CoilminesProcessor::numLearn) pr.ccMap[r - 1100].store (-1);
            else if (r == 1300 || r == 1301) { ed.setChoice ("engine", r - 1300); ed.repaint(); }
            else if (r == 1200) pr.learnTarget.store (-1);
            else if (r == 1201) { pr.learnTarget.store (-1); pr.resetMidiMap(); }
        });
}
