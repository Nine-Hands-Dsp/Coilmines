#include "PluginEditor.h"
#include "BinaryData.h"
#include "WigaWindowSize.h"
#include "NineHandsGlow.h"

using namespace juce;

namespace
{
    // design 1 « Noir & cuivre »
    const Colour copper (0xffcd8c5c), copper2 (0xff966848), silk (0xffe2d6c8), amber (0xffffa840), keyInk (0xff1c1a20), white (0xffebebee);
    Image png (const void* d, int n) { return ImageCache::getFromMemory (d, n); }
    Rectangle<float> centred (Point<float> c, float w, float h) { return { c.x - w * 0.5f, c.y - h * 0.5f, w, h }; }

    const char* const watchIds[CoilminesEditor::numWatch] = { "position", "aBridge", "aNeck", "bBridge", "bNeck", "setB", "voice", "morph", "magnet",
                                                              "body", "chime", "output", "match", "peak", "footswitch", "midiFsMode" };
    const char* const knobLabels[5] = { "MORPH", "MAGNET", "BODY", "CHIME", "OUTPUT" };

    // grille de l'ecran
    Rectangle<float> graphArea() { const auto s = layout::screen; return { s.getX() + 26, s.getY() + 112, s.getWidth() - 52, s.getHeight() - 158 }; }

    // panneau de calibrage : lignes de l'onglet GUITAR
}

//==============================================================================
// TAMBOUR
//==============================================================================
DrumSelector::DrumSelector (StringArray it, int cur, Rectangle<float> a, Colour acc, Typeface::Ptr f, std::function<void (int)> cb)
    : items (std::move (it)), sel (cur), scroll ((float) cur), anchor (a), accent (acc), face (f), onChoose (std::move (cb))
{
    setWantsKeyboardFocus (true);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

Rectangle<float> DrumSelector::box() const
{
    const float rowH = 22.0f * unit;
    const float w = jmax (anchor.getWidth() + 30.0f * unit, 300.0f * unit), h = rowH * 9;
    auto b = Rectangle<float> (w, h).withCentre ({ anchor.getCentreX(), anchor.getBottom() + h * 0.5f - rowH * 0.5f - 6.0f * unit });
    if (b.getBottom() > getHeight() - 30.0f * unit) b.setY (getHeight() - 30.0f * unit - h);
    if (b.getY() < 2) b.setY (2);
    return b;
}

void DrumSelector::paint (Graphics& g)
{
    const float rowH = 22.0f * unit, visible = 9.0f;
    const auto b = box();
    g.setColour (Colours::black.withAlpha (0.985f));
    g.fillRoundedRectangle (b.expanded (6.0f * unit), 8.0f * unit);
    ColourGradient halo (accent.withAlpha (0.10f), b.getCentreX(), b.getCentreY(), accent.withAlpha (0.0f), b.getCentreX() + b.getWidth() * 0.6f, b.getCentreY(), true);
    g.setGradientFill (halo); g.fillRect (b);
    const auto band = Rectangle<float> (b.getWidth(), rowH).withCentre (b.getCentre());
    g.setColour (accent.withAlpha (0.18f)); g.fillRoundedRectangle (band.reduced (4.0f * unit, 1.0f), 4.0f * unit);
    g.setColour (accent.withAlpha (0.7f)); g.drawRoundedRectangle (band.reduced (4.0f * unit, 1.0f), 4.0f * unit, 1.0f);
    g.saveState(); g.reduceClipRegion (b.toNearestInt());
    for (int i = 0; i < items.size(); ++i)
    {
        const float off = (float) i - scroll;
        if (std::abs (off) > visible * 0.5f + 1) continue;
        const float y = b.getCentreY() + off * rowH;
        const float k = 1.0f - jmin (1.0f, std::abs (off) / (visible * 0.5f));
        g.setFont (Font (FontOptions (face).withHeight (rowH * (0.58f + 0.16f * k))));
        g.setColour ((std::abs (off) < 0.5f ? accent : Colours::white).withAlpha (0.25f + 0.75f * k));
        g.drawText (items[i], Rectangle<float> (b.getWidth(), rowH).withCentre ({ b.getCentreX(), y }), Justification::centred);
    }
    g.restoreState();
    g.setColour (Colours::white.withAlpha (0.55f));
    g.setFont (Font (FontOptions (face).withHeight (11.0f * unit)));
    g.drawText (String::fromUTF8 ("SCROLL  \xc2\xb7  CLICK TO CHOOSE"), Rectangle<float> (b.getWidth() + 60 * unit, 16 * unit).withCentre ({ b.getCentreX(), b.getBottom() + 16.0f * unit }), Justification::centred);
}

void DrumSelector::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& wd)
{
    scroll = jlimit (0.0f, (float) items.size() - 1, scroll - wd.deltaY * 4.0f);
    sel = roundToInt (scroll); scroll = (float) sel;
    repaint();
}
void DrumSelector::mouseDown (const MouseEvent& e) { dragY0 = e.position.y; scroll0 = scroll; dragged = false; }
void DrumSelector::mouseDrag (const MouseEvent& e)
{
    const float d = (e.position.y - dragY0) / (22.0f * unit);
    if (std::abs (d) > 0.2f) dragged = true;
    scroll = jlimit (0.0f, (float) items.size() - 1, scroll0 - d);
    sel = roundToInt (scroll); repaint();
}
void DrumSelector::mouseUp (const MouseEvent& e)
{
    if (! dragged)
    {
        const auto b = box();
        if (! b.expanded (6.0f * unit).contains (e.position)) { if (onClose) onClose(); return; }
        const int clicked = sel + roundToInt ((e.position.y - b.getCentreY()) / (22.0f * unit));
        if (isPositiveAndBelow (clicked, items.size())) sel = clicked;
    }
    choose();
}
bool DrumSelector::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    if (k == KeyPress::returnKey) { choose(); return true; }
    if (k == KeyPress::upKey)   { sel = jmax (0, sel - 1); scroll = (float) sel; repaint(); return true; }
    if (k == KeyPress::downKey) { sel = jmin (items.size() - 1, sel + 1); scroll = (float) sel; repaint(); return true; }
    return false;
}
void DrumSelector::choose() { if (onChoose) onChoose (sel); if (onClose) onClose(); }

//==============================================================================
// EDITEUR
//==============================================================================
CoilminesEditor::CoilminesEditor (CoilminesProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    background = png (BinaryData::background_png, BinaryData::background_pngSize);
    togUp  = png (BinaryData::toggle_up_png, BinaryData::toggle_up_pngSize);
    togMid = png (BinaryData::toggle_mid_png, BinaryData::toggle_mid_pngSize);
    togDn  = png (BinaryData::toggle_dn_png, BinaryData::toggle_dn_pngSize);
    keyUp  = png (BinaryData::key_up_png, BinaryData::key_up_pngSize);
    keyDn  = png (BinaryData::key_dn_png, BinaryData::key_dn_pngSize);
    calUp  = png (BinaryData::cal_up_png, BinaryData::cal_up_pngSize);
    calDn  = png (BinaryData::cal_dn_png, BinaryData::cal_dn_pngSize);
    boldFace = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    medFace  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
    if (auto xml = XmlDocument::parse (String::fromUTF8 (BinaryData::NineHandsLogoWhite_svg, BinaryData::NineHandsLogoWhite_svgSize)))
        logo = Drawable::createFromSVG (*xml);
    menuLnf.f = { medFace, medFace, boldFace };
    setLookAndFeel (&menuLnf);
    glowPercent = NineHandsGlow::percent (JucePlugin_Name);
    buildPrint();

    nh::Knob::Layers L;
    L.shadow    = png (BinaryData::knob_shadow_png, BinaryData::knob_shadow_pngSize);
    L.crown     = png (BinaryData::knob_crown_png, BinaryData::knob_crown_pngSize);
    L.cap       = png (BinaryData::knob_cap_png, BinaryData::knob_cap_pngSize);
    L.marker    = png (BinaryData::knob_marker_png, BinaryData::knob_marker_pngSize);
    L.highlight = png (BinaryData::knob_highlight_png, BinaryData::knob_highlight_pngSize);
    for (const auto& kp : layout::knobs)
    {
        auto* prm = proc.apvts.getParameter (kp.id);
        jassert (prm != nullptr);
        auto k = std::make_unique<nh::Knob> (*prm, L);
        const String pid (kp.id);
        k->onRightClick = [this, pid] (const MouseEvent&) { showContextMenu (CoilminesProcessor::learnIndexOf (pid)); };
        k->onUserChange = [this, pid] { showStatus (pid); };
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
    drum.reset();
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
        const float side = k.r * 2.5f;           // calques 1024 px : couronne de rayon 409,6 px
        knobs[i]->setBounds (scaled ({ k.x - side * 0.5f, k.y - side * 0.5f, side, side }).reduced (1));
    }
    if (drum != nullptr) drum->setBounds (getLocalBounds());
    resizeSettle = 4;
}

void CoilminesEditor::rebuildCaches (float sc)
{
    if (sc <= 0.0f) sc = cacheScale > 0.0f ? cacheScale : physicalScale();
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    if (w == cacheW && h == cacheH && std::abs (sc - cacheScale) < 0.01f && bgScaled.isValid()) return;
    cacheW = w; cacheH = h; cacheScale = sc;
    const int pw = roundToInt ((float) w * sc), ph = roundToInt ((float) h * sc);
    bgScaled = pw >= background.getWidth() ? background : background.rescaled (pw, ph, Graphics::highResamplingQuality);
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

void CoilminesEditor::buildPrint()
{
    print.clear();
    using namespace layout;
    addText ("COILMINES", 36, innerX0 + 24, 58, silk, 0.08f, 1);
    addText ("PICKUP MODELER", 13.5f, innerX0 + 26, 91, copper, 0.30f, 1);
    auto line = [this] (float x0, float y0, float x1, float y1, float w, Colour c)
    {
        Path seg; seg.startNewSubPath (x0, y0); seg.lineTo (x1, y1);
        Path st; PathStrokeType (w, PathStrokeType::mitered, PathStrokeType::butt).createStrokedPath (st, seg);
        for (auto& it : print) if (it.col == c) { it.path.addPath (st); return; }
        print.push_back ({ st, c });
    };
    line (innerX0 + 14, 122, innerX1 - 14, 122, 1.2f, copper2);
    addText ("POSITION", 13.5f, posToggle.x, posToggle.y - 62, silk, 0.10f);
    line (posToggle.x - 70, posToggle.y + 70, posToggle.x + 70, posToggle.y + 70, 1.2f, copper2);
    addText ("MATCH", 11.5f, matchToggle.x, matchToggle.y - 38, silk, 0.08f);
    addText ("PEAK", 11.5f, peakToggle.x, peakToggle.y - 38, silk, 0.08f);
    addText ("LEVEL", 10.5f, matchToggle.x, matchToggle.y + 36, copper, 0.08f);
    addText ("PROTECT", 10.5f, peakToggle.x, peakToggle.y + 36, copper, 0.08f);
    addText ("VOICE", 13.5f, voiceX, voiceY[0] - 44, silk, 0.10f);
    addText ("FLUENCE", 9.5f, voiceX, voiceY[2] + 36, copper, 0.14f);
    addText ("IN", 11, layout::vuIn.x, layout::vuIn.y + vuH * 0.5f + 16, silk, 0.08f);
    addText ("OUT", 11, layout::vuOut.x, layout::vuOut.y + vuH * 0.5f + 16, silk, 0.08f);
    for (int i = 0; i < 5; ++i)
    {
        const auto& k = layout::knobs[i];
        addText (knobLabels[i], 15, k.x, k.y - k.r - 25, silk, 0.08f);
        for (int t = 0; t < 11; ++t)
        {
            const float th = degreesToRadians (-135.0f + 270.0f * (float) t / 10.0f);
            const float r0 = k.r + 5, r1 = k.r + ((t == 0 || t == 10) ? 12.0f : 9.0f);
            line (k.x + r0 * std::sin (th), k.y - r0 * std::cos (th), k.x + r1 * std::sin (th), k.y - r1 * std::cos (th), 1.7f, copper);
        }
        const char* lo = i == 0 ? "0" : (i == 4 ? "-12" : "-");
        const char* hi = i == 0 ? "200%" : (i == 4 ? "+12" : "+");
        addText (lo, 11.5f, k.x - k.r * 0.85f, k.y + k.r + 17, copper, 0.03f);
        addText (hi, 11.5f, k.x + k.r * 0.85f, k.y + k.r + 17, copper, 0.03f);
    }
    addText ("A / B", 13, fsAB.x, fsAB.y - 64, silk, 0.12f);
    addText ("BYPASS", 13, fsBypass.x, fsBypass.y - 64, silk, 0.12f);
    addText ("OUTPUT", 8, (boxX0 + innerX0) * 0.5f - 1, jackY, silk, 0.08f, 0, true, 90.0f);
    addText ("INPUT", 8, (boxX1 + innerX1) * 0.5f + 1, jackY, silk, 0.08f, 0, true, -90.0f);
    addText (String::fromUTF8 ("COIL  \xc2\xb7  MINES"), 10, frameW * 0.5f, fsAB.y + 44, copper2, 0.40f);
    emblem.clear();
    for (int k = 0; k < 9; ++k)
    {
        const float rx = 70.0f - (float) k * 5.2f, ry = 26.0f - (float) k * 1.9f;
        emblem.addEllipse (frameW * 0.5f - rx, fsAB.y - ry, rx * 2, ry * 2);
    }
}

//==============================================================================
// Ecran
//==============================================================================
void CoilminesEditor::drawCurve (Graphics& g, const std::vector<double>& f, const std::vector<double>& db, Rectangle<float> a, float range,
                                 Colour c, bool dashed, bool glow)
{
    if (f.size() < 2) return;
    auto fx = [&] (double fv) { return a.getX() + (float) ((std::log10 (fv) - std::log10 (40.0)) / (std::log10 (20000.0) - std::log10 (40.0))) * a.getWidth(); };
    auto dy = [&] (double d) { return a.getCentreY() - (float) jlimit (-range * 1.0, range * 1.0, d) / range * a.getHeight() * 0.5f; };
    Path p;
    for (size_t i = 0; i < f.size(); ++i) { const float x = fx (f[i]), y = dy (db[i]); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
    if (dashed)
    {
        const float dl[2] = { 4.0f, 4.0f };
        Path d; PathStrokeType (1.3f).createDashedStroke (d, p, dl, 2);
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
    g.setColour (amber); g.setFont (Font (FontOptions (medFace).withPointHeight (17.0f)));
    g.drawFittedText (d.target, Rectangle<float> (cx + 18, top + 36, s.getRight() - 26 - (cx + 18), 24).toNearestInt(), Justification::centredLeft, 1, 0.7f);
    {   // fleche source -> cible
        g.setColour (dim);
        g.drawLine (cx - 16, top + 48, cx + 2, top + 48, 1.6f);
        Path tri; tri.addTriangle (cx + 6, top + 48, cx - 2, top + 43, cx - 2, top + 53); g.fillPath (tri);
    }
    drawText (g, d.position, 10.5f, x0, top + 76, white, 0.14f, 1);
    drawText (g, String::fromUTF8 ("7 STRINGS  \xc2\xb7  DROP G#"), 10.5f, x0 + 84, top + 76, dim, 0.10f, 1);
    {   // badge : micro d'origine estime ou mesure
        const float bw = 104, bx = s.getRight() - 26 - bw;
        const Colour bc = d.calibrated ? Colour (0xff7fe08a) : amber;
        g.setColour (bc.withAlpha (0.8f)); g.drawRoundedRectangle ({ bx, top + 66, bw, 20 }, 10, 1.0f);
        drawText (g, d.sourceState, 9.5f, bx + bw * 0.5f, top + 76.5f, bc, 0.12f, 0);
    }
    {   // bouton CALIBRATE (dans l'ecran, plus de touche sur la facade)
        const auto r = calOpenRect();
        g.setColour (amber.withAlpha (0.10f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (amber); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.2f);
        g.drawEllipse (r.getX() + 12, r.getCentreY() - 4.5f, 9, 9, 1.4f);
        g.fillEllipse (r.getX() + 14.8f, r.getCentreY() - 1.7f, 3.4f, 3.4f);
        drawText (g, "CALIBRATE", 9.5f, r.getCentreX() + 8, r.getCentreY() + 0.5f, amber, 0.16f, 0);
    }
    const auto a = graphArea();
    const bool setB = proc.plain ("setB") > 0.5f;
    {   // legende : jeu actif (trait plein) et l'autre jeu (pointilles)
        g.setColour (amber); g.drawLine (a.getX(), a.getY() - 14, a.getX() + 18, a.getY() - 14, 2.2f);
        g.setFont (Font (FontOptions (boldFace).withPointHeight (10.0f)));
        g.drawText ((setB ? "B  " : "A  ") + d.target.toUpperCase(), Rectangle<float> (a.getX() + 26, a.getY() - 22, 210, 16), Justification::centredLeft, true);
        for (int k = 0; k < 3; ++k) { g.setColour (dim); g.drawLine (a.getX() + 250 + k * 7.0f, a.getY() - 14, a.getX() + 254 + k * 7.0f, a.getY() - 14, 1.6f); }
        g.drawText ((setB ? "A  " : "B  ") + d.other.toUpperCase(), Rectangle<float> (a.getX() + 278, a.getY() - 22, 150, 16), Justification::centredLeft, true);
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
    drawCurve (g, d.freqs, d.dbOther, a, range, dim, true, false);
    drawCurve (g, d.freqs, d.db, a, range, amber, false, true);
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
        safe->askRepaintUnits (layout::screen);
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
    auto after = [safe] (const String& msg) { if (safe != nullptr) { safe->showMessage (msg); safe->askRepaintUnits (layout::screen); } };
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
    const auto r = layout::presetRect;
    const float a = statusAlpha, pa = 1.0f - a;
    g.setColour (Colour (0xff0e0c12)); g.fillRoundedRectangle (r.expanded (1.5f), r.getHeight() * 0.5f + 1.5f);
    g.setColour (Colour (0xff040406)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (Colour (0xff9691a0).withAlpha (hoverPreset != 0 ? 0.85f : 0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    const Font f (FontOptions (medFace).withPointHeight (layout::presetFont));
    const float aw = 34.0f;
    if (pa > 0.0f)
    {
        for (int s = 0; s < 2; ++s)
        {
            const auto ar = s == 0 ? r.withWidth (aw) : r.withTrimmedLeft (r.getWidth() - aw);
            const auto c = ar.getCentre(); const float sz = 5.5f;
            Path p;
            if (s == 0) p.addTriangle (c.x - sz, c.y, c.x + sz, c.y - 6, c.x + sz, c.y + 6);
            else        p.addTriangle (c.x + sz, c.y, c.x - sz, c.y - 6, c.x - sz, c.y + 6);
            g.setColour (Colours::white.withAlpha ((hoverPreset == (s == 0 ? 1 : 3) ? 1.0f : 0.6f) * pa));
            g.fillPath (p);
        }
        g.setFont (f);
        g.setColour ((midiFlash > 0 ? amber : Colour (0xffebebf0)).withAlpha (pa * (hoverPreset == 2 ? 1.0f : 0.94f)));
        g.drawFittedText (presetLine, r.reduced (aw, 0).toNearestInt(), Justification::centred, 1, 0.6f);
    }
    if (a > 0.0f)
    {
        g.setFont (f);
        g.setColour (Colour (0xffebebf0).withAlpha (a));
        g.drawFittedText (statusLine, r.reduced (r.getHeight() * 0.5f, 0).toNearestInt(), Justification::centred, 1, 0.6f);
    }
}

void CoilminesEditor::drawFootRing (Graphics& g, Point<float> c, float lv, bool pressed)
{
    // anneau de lumiere dans la gorge du footswitch (comme Octopus)
    if (lv > 0.003f)
    {
        const Colour col (0xffff9646);
        const float Rr = layout::fsBtnR * 1.0775f, Wr = layout::fsBtnR * 0.0674f, glow = (float) glowPercent / 100.0f;
        for (float w = 20.0f; w > 3.0f; w -= 1.5f)
        {
            const float sw = w * Rr / 33.2f * 0.5f, rr = Rr - sw * 0.5f;
            g.setColour (col.withAlpha (0.075f * 0.75f * glow * lv));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, sw);
        }
        g.setColour (col.withAlpha (0.85f * lv)); g.drawEllipse (c.x - Rr, c.y - Rr, Rr * 2, Rr * 2, Wr);
        g.setColour (col.interpolatedWith (Colours::white, 0.5f).withAlpha (0.9f * lv)); g.drawEllipse (c.x - Rr, c.y - Rr, Rr * 2, Rr * 2, Wr * 0.42f);
    }
    if (pressed)
    {
        const float r = layout::fsBtnR * 0.98f;
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    }
}

void CoilminesEditor::drawControls (Graphics& g)
{
    using namespace layout;
    // inverseur POSITION (suit le selecteur de la guitare) : haut = manche, milieu = les deux, bas = chevalet
    const int pos = roundToInt (proc.plain ("position"));
    g.drawImage (pos == 0 ? togUp : (pos == 1 ? togMid : togDn), centred (posToggle, toggleSpr, toggleSpr));
    const char* posNames[3] = { "NECK", "BOTH", "BRIDGE" };
    for (int i = 0; i < 3; ++i) drawText (g, posNames[i], 11.5f, posToggle.x + 42, posToggle.y - 30 + i * 30.0f, i == pos ? silk : copper, 0.06f, 1);
    g.drawImage (proc.plain ("match") > 0.5f ? togUp : togDn, centred (matchToggle, toggleSpr, toggleSpr));
    g.drawImage (proc.plain ("peak") > 0.5f ? togUp : togDn, centred (peakToggle, toggleSpr, toggleSpr));

    // touches VOICE (actives seulement avec un micro Fishman Fluence)
    const bool vUsed = proc.display().voiceUsed;
    const int voice = roundToInt (proc.plain ("voice"));
    for (int i = 0; i < 3; ++i)
    {
        const bool sel = vUsed && i == voice;
        const Point<float> c (voiceX, voiceY[i]);
        g.setOpacity (vUsed ? 1.0f : 0.55f);
        g.drawImage (sel ? keyDn : keyUp, centred (c, keySprW, keySprH));
        g.setOpacity (1.0f);
        drawText (g, String (i + 1), 15.0f, c.x + (sel ? 1.0f : 0.0f), c.y + (sel ? 1.2f : 0.0f), keyInk.withAlpha (vUsed ? 1.0f : 0.6f), 0.0f, 0);
    }

    // VU-metres IN / OUT
    auto vu = [&] (Point<float> c, float lv)
    {
        const int nseg = 22; const float yTop = c.y - vuH * 0.5f + 5, yBot = c.y + vuH * 0.5f - 5, hs = (yBot - yTop) / nseg;
        const int on = roundToInt (lv * nseg);
        for (int k = 0; k < nseg; ++k)
        {
            const Colour col = k < 15 ? Colour (0xff6ee678) : (k < 19 ? Colour (0xffffc43c) : Colour (0xffff463c));
            const float yb = yBot - (float) k * hs;
            g.setColour (k < on ? col : col.withMultipliedBrightness (0.16f));
            g.fillRoundedRectangle (c.x - 5, yb - hs + 1.6f, 10, hs - 3.2f, 1.0f);
        }
    };
    vu (layout::vuIn, this->vuIn);
    vu (layout::vuOut, this->vuOut);
}

//==============================================================================
void CoilminesEditor::paint (Graphics& g)
{
    lastPaintMs = Time::getMillisecondCounterHiRes();
    repaintAskedMs = 0.0;
    g.fillAll (Colour (0xff111113));
    const Image& bg = bgScaled.isValid() ? bgScaled : background;
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat());

    g.addTransform (AffineTransform::scale (unitScale()));
    for (const auto& it : print) { g.setColour (it.col); g.fillPath (it.path); }
    g.setColour (copper.withAlpha (0.8f));
    g.strokePath (emblem, PathStrokeType (1.1f));
    drawControls (g);
    if (calOpen) drawCalibration (g); else if (pickOpen) drawPicker (g); else drawScreen (g);
    drawPresetBar (g);
    drawFootRing (g, layout::fsAB, abLevel, pressedHit.kind == hFsAB);
    drawFootRing (g, layout::fsBypass, fsLevel, pressedHit.kind == hFsBypass);
    if (logo != nullptr)
    {
        const auto vb = logo->getDrawableBounds();
        const float w = layout::logoW, h = w * vb.getHeight() / jmax (1.0f, vb.getWidth());
        logo->drawWithin (g, centred (layout::logoC, w, h), RectanglePlacement::centred, 1.0f);
    }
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
    if (id == "setB") return prm->getValue() > 0.5f ? String::fromUTF8 ("SET B  \xc2\xb7  ") + proc.display().target.toUpperCase() : String::fromUTF8 ("SET A  \xc2\xb7  ") + proc.display().target.toUpperCase();
    if (id == "position") return "POSITION  " + prm->getCurrentValueAsText().toUpperCase();
    const int li = CoilminesProcessor::learnIndexOf (id);
    const String name = li >= 0 ? CoilminesProcessor::learnDef (li).name : prm->getName (40);
    return (name + "  " + prm->getCurrentValueAsText()).toUpperCase();
}

void CoilminesEditor::showStatus (const String& id) { showMessage (statusText (id)); }
void CoilminesEditor::showMessage (const String& s, double ms) { statusLine = s; statusUntil = Time::getMillisecondCounterHiRes() + ms; }

void CoilminesEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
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
        if (std::abs (v - lastVals[i]) > 1.0e-4f) { lastVals[i] = v; changed = i; ++nChanged; }
    }
    const int pc = proc.presetCounter.load();
    const bool presetChanged = pc != lastPresetCounter;
    if (presetChanged)
    {
        lastPresetCounter = pc;
        presetLine = proc.presetName() + (proc.presetIsModified() ? " *" : "");
        nChanged = 0; statusUntil = 0;
        askRepaintUnits (layout::presetRect.expanded (60, 4));
    }
    if (nChanged == 1 && ! presetChanged) { showStatus (watchIds[changed]); proc.markModified(); }
    if (nChanged > 0)
    {
        // commandes peintes : seulement les zones concernees
        askRepaintUnits ({ 40, 150, 230, 380 });
        askRepaintUnits ({ 990, 230, 90, 300 });
    }
    // ecran : nouveau modele, ou calibrage en cours
    const auto& d = proc.display();
    const int cs = proc.calState.load();
    if (d.revision != lastDispRev || cs != lastCalState) { lastDispRev = d.revision; lastCalState = cs; askRepaintUnits (layout::screen); askRepaintUnits ({ 990, 230, 90, 300 }); }
    if (calOpen && cs == CoilminesProcessor::calSweeping)
    {
        const float pr = proc.sweepProgress.load();
        if (std::abs (pr - drawnProg) > 0.004f) { drawnProg = pr; askRepaintUnits (layout::screen); }
    }
    if (calOpen && cs == CoilminesProcessor::calListening)
    {
        const int tk = proc.profiler.tick.load();
        const bool blink = ((int) (now / 500.0)) % 2 == 0;
        if (tk != lastProfTick || blink != (drawnProg > 0.5f)) { lastProfTick = tk; drawnProg = blink ? 1.0f : 0.0f; askRepaintUnits (layout::screen); }
    }

    const int lt = proc.learnTarget.load();
    const int learned = proc.lastLearned.exchange (-1);
    if (learned >= 0) showMessage ((String (CoilminesProcessor::learnDef (learned).name) + " = CC " + String (proc.ccMap[learned].load())).toUpperCase(), 2000);
    else if (lt >= 0) showMessage (String::fromUTF8 ("MIDI LEARN \xc2\xb7 ") + String (CoilminesProcessor::learnDef (lt).name).toUpperCase(), 250);
    const int mc = proc.midiCounter.load();
    if (mc != lastMidi) { lastMidi = mc; midiFlash = 6; }
    if (midiFlash > 0 && --midiFlash == 0) askRepaintUnits (layout::presetRect.expanded (3));

    const float target = now < statusUntil ? 1.0f : 0.0f;
    statusAlpha += (target - statusAlpha) * (target > statusAlpha ? 0.45f : 0.25f);
    if (statusAlpha < 0.005f) statusAlpha = 0;
    if (statusAlpha > 0.995f) statusAlpha = 1;
    if (std::abs (statusAlpha - drawnStatus) > 0.003f || (statusAlpha > 0 && nChanged > 0))
    {
        drawnStatus = statusAlpha;
        askRepaintUnits (layout::presetRect.expanded (3));
    }

    // VU-metres et anneaux des footswitchs (fondu 0,45 / 0,28)
    auto meter = [] (float pk) { return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (pk, -80.0f) + 48.0f) / 48.0f); };
    const float ti = meter (proc.inLevel.load()), to = meter (proc.outLevel.load());
    vuIn += (ti - vuIn) * (ti > vuIn ? 0.6f : 0.15f);
    vuOut += (to - vuOut) * (to > vuOut ? 0.6f : 0.15f);
    if (std::abs (vuIn - drawnVuIn) > 0.02f) { drawnVuIn = vuIn; askRepaintUnits (centred (layout::vuIn, 20, layout::vuH + 4)); }
    if (std::abs (vuOut - drawnVuOut) > 0.02f) { drawnVuOut = vuOut; askRepaintUnits (centred (layout::vuOut, 20, layout::vuH + 4)); }
    const float fsT = proc.plain ("footswitch") > 0.5f ? 1.0f : 0.0f, abT = proc.plain ("setB") > 0.5f ? 1.0f : 0.0f;
    fsLevel += (fsT - fsLevel) * (fsT > fsLevel ? 0.45f : 0.28f); if (std::abs (fsLevel - fsT) < 0.003f) fsLevel = fsT;
    abLevel += (abT - abLevel) * (abT > abLevel ? 0.45f : 0.28f); if (std::abs (abLevel - abT) < 0.003f) abLevel = abT;
    if (std::abs (fsLevel - drawnFs) > 0.004f) { drawnFs = fsLevel; askRepaintUnits (centred (layout::fsBypass, 120, 120)); }
    if (std::abs (abLevel - drawnAB) > 0.004f) { drawnAB = abLevel; askRepaintUnits (centred (layout::fsAB, 120, 120)); }
}

//==============================================================================
// Souris
//==============================================================================
CoilminesEditor::Hit CoilminesEditor::hitAt (Point<float> u) const
{
    using namespace layout;
    Hit h;
    if (presetRect.contains (u)) { h.kind = u.x < presetRect.getX() + 34 ? hPresetPrev : (u.x > presetRect.getRight() - 34 ? hPresetNext : hPresetName); return h; }
    if (calOpen && screen.contains (u))
    {
        const auto top = screen.getY();
        if (calCloseRect().contains (u)) { h.kind = hCalClose; return h; }
        if (guitarPillRect().contains (u)) { h.kind = hCalGuitar; return h; }
        if (saveAsRect().contains (u)) { h.kind = hCalSaveAs; return h; }
        const float x0 = screen.getX() + 26;
        const int st = proc.calState.load();
        if (st == CoilminesProcessor::calIdle)
        {
            for (int p = 0; p < 2; ++p) if (Rectangle<float> (x0 + 66 + p * 92.0f, top + 64, 84, 24).contains (u)) { h.kind = hCalPos; h.a = p; return h; }
            for (int m = 0; m < 4; ++m) if (profCardRect (m).contains (u)) { h.kind = hCalMode; h.a = m; return h; }
            if (profButtonRect (0).contains (u)) { h.kind = hCalStart; return h; }
        }
        else if (st == CoilminesProcessor::calSweeping)
        {
            if (profButtonRect (5).contains (u)) { h.kind = hCalCancel; return h; }
        }
        else if (st == CoilminesProcessor::calListening)
        {
            if (profButtonRect (1).contains (u)) { h.kind = hCalNext; return h; }
            if (profButtonRect (2).contains (u)) { h.kind = hCalCancel; return h; }
        }
        else if (st == CoilminesProcessor::calDone || st == CoilminesProcessor::calFailed)
        {
            if (st == CoilminesProcessor::calDone && profButtonRect (3).contains (u)) { h.kind = hCalKeep; return h; }
            if (st == CoilminesProcessor::calDone && profButtonRect (6).contains (u)) { h.kind = hCalKeepAs; return h; }
            if (profButtonRect (4).contains (u)) { h.kind = hCalRetry; return h; }
        }
        return h;
    }
    if (pickOpen && screen.contains (u))
    {
        for (int i = 0; i < 2; ++i) if (pickRect (0, i).contains (u)) { h.kind = hPickSet; h.a = i; return h; }
        for (int i = 0; i < 2; ++i) if (pickRect (1, i).contains (u)) { h.kind = hPickPos; h.a = i; return h; }
        if (pickRect (2).contains (u)) { h.kind = hCalOpen; return h; }
        if (pickRect (5).contains (u)) { h.kind = hPickCancel; return h; }
        if (pickRect (6).contains (u)) { h.kind = hPickSelect; return h; }
        const auto& gr = brandGroups();
        for (int i = 0; i <= (int) gr.size(); ++i) if (pickRect (3, i).contains (u)) { h.kind = hPickBrand; h.a = i; return h; }
        if (pickBrand < (int) gr.size())
            for (int i = 0; i < pickVisibleRows(); ++i)
                if (pickScroll + i < gr[(size_t) pickBrand].items.size() && pickRect (4, i).contains (u)) { h.kind = hPickModel; h.a = gr[(size_t) pickBrand].items[pickScroll + i]; return h; }
        return h;
    }
    if (! calOpen && calOpenRect().contains (u)) { h.kind = hCalOpen; return h; }
    if (! calOpen && Rectangle<float> (frameW * 0.5f + 10, screen.getY() + 30, screen.getRight() - frameW * 0.5f - 20, 34).contains (u)) { h.kind = hTarget; return h; }
    if (centred (posToggle, 60, 80).contains (u)) { h.kind = u.y < posToggle.y ? hPosUp : hPosDown; return h; }
    if (centred (matchToggle, 44, 60).contains (u)) { h.kind = hMatch; return h; }
    if (centred (peakToggle, 44, 60).contains (u))  { h.kind = hPeak; return h; }
    for (int i = 0; i < 3; ++i) if (centred ({ voiceX, voiceY[i] }, keyW + 6, keyH + 8).contains (u)) { h.kind = hVoice; h.a = i; return h; }
    if (u.getDistanceFrom (fsAB) < fsBtnR * 1.45f) { h.kind = hFsAB; return h; }
    if (u.getDistanceFrom (fsBypass) < fsBtnR * 1.45f) { h.kind = hFsBypass; return h; }
    return h;
}

int CoilminesEditor::learnIndexForHit (const Hit& h) const
{
    switch (h.kind)
    {
        case hPosUp: case hPosDown: return CoilminesProcessor::learnIndexOf ("position");
        case hMatch:    return CoilminesProcessor::learnIndexOf ("match");
        case hPeak:     return CoilminesProcessor::learnIndexOf ("peak");
        case hVoice:    return CoilminesProcessor::learnIndexOf ("voice");
        case hFsAB:     return CoilminesProcessor::learnIndexOf ("setB");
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
    const auto h = hitAt (u);
    if (e.mods.isPopupMenu()) { showContextMenu (learnIndexForHit (h)); return; }
    if (statusAlpha > 0.0f && layout::presetRect.contains (u)) statusUntil = 0;
    pressedHit = h;
    const int pos = roundToInt (proc.plain ("position"));
    switch (h.kind)
    {
        case hPresetPrev: proc.stepPreset (-1); break;
        case hPresetNext: proc.stepPreset (1); break;
        case hPresetName: showPresetMenu(); break;
        case hPosUp:      setChoice ("position", jmax (0, pos - 1)); break;
        case hPosDown:    setChoice ("position", jmin (2, pos + 1)); break;
        case hMatch:      toggleParam ("match"); break;
        case hPeak:       toggleParam ("peak"); break;
        case hVoice:      if (proc.display().voiceUsed) setChoice ("voice", h.a); else showMessage ("VOICE : FISHMAN FLUENCE ONLY"); break;
        case hCalOpen:    closePicker (true); openCalibration(); break;
        case hCalClose:   calOpen = false; if (proc.calState.load() == CoilminesProcessor::calListening || proc.calState.load() == CoilminesProcessor::calSweeping) proc.cancelProfile(); repaint(); break;
        case hTarget:     openPicker(); break;
        case hPickSet:
        {
            pickSet = h.a;
            if (auto* p = proc.apvts.getParameter ("setB")) { p->beginChangeGesture(); p->setValueNotifyingHost (h.a == 1 ? 1.0f : 0.0f); p->endChangeGesture(); }
            const int cur = roundToInt (proc.plain (pickSlotId()));
            pickBrand = (int) brandGroups().size(); pickScroll = 0;
            for (size_t b = 0; b < brandGroups().size(); ++b) if (brandGroups()[b].items.contains (cur)) pickBrand = (int) b;
            repaint(); break;
        }
        case hPickPos:
        {
            pickPos = h.a;
            const int cur = roundToInt (proc.plain (pickSlotId()));
            pickBrand = (int) brandGroups().size(); pickScroll = 0;
            for (size_t b = 0; b < brandGroups().size(); ++b) if (brandGroups()[b].items.contains (cur)) pickBrand = (int) b;
            repaint(); break;
        }
        case hPickBrand:
            pickerSelectBrand (h.a);
            if (h.a == (int) brandGroups().size()) setChoice (pickSlotId(), CoilminesProcessor::noneIndex());
            break;
        case hPickModel:  setChoice (pickSlotId(), h.a); repaint(); break;
        case hPickCancel: closePicker (false); break;
        case hPickSelect: closePicker (true); break;
        case hFsAB:       toggleParam ("setB"); repaint (scaled (centred (layout::fsAB, 120, 120))); break;
        case hFsBypass:   toggleParam ("footswitch"); repaint (scaled (centred (layout::fsBypass, 120, 120))); break;
        case hCalGuitar:
            buildGuitarMenu (0).showMenuAsync (PopupMenu::Options().withMousePosition(),
                [safe = Component::SafePointer<CoilminesEditor> (this)] (int r) { if (safe != nullptr && r > 0) safe->handleGuitarMenu (r); });
            break;
        case hCalPos:     calProfPos = h.a; askRepaintUnits (layout::screen); break;
        case hCalMode:    calMode = h.a; askRepaintUnits (layout::screen); break;
        case hCalStart:   proc.startProfile (calProfPos, calMode); askRepaintUnits (layout::screen); break;
        case hCalNext:    proc.nextProfileStep(); askRepaintUnits (layout::screen); break;
        case hCalCancel:  proc.cancelProfile(); askRepaintUnits (layout::screen); break;
        case hCalSaveAs:  askSaveGuitarAs (false); break;
        case hCalKeepAs:  askSaveGuitarAs (true); break;
        case hCalKeep:    proc.acceptProfile(); showMessage (String (calProfPos == 1 ? "BRIDGE" : "NECK") + " PICKUP PROFILED"); askRepaintUnits (layout::screen); break;
        case hCalRetry:   proc.cancelProfile(); proc.calState = CoilminesProcessor::calIdle; askRepaintUnits (layout::screen); break;
        default: break;
    }
}

void CoilminesEditor::mouseUp (const MouseEvent&)
{
    if (pressedHit.kind == hFsAB) repaint (scaled (centred (layout::fsAB, 120, 120)));
    if (pressedHit.kind == hFsBypass) repaint (scaled (centred (layout::fsBypass, 120, 120)));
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
    if (pickOpen && pickBrand < (int) brandGroups().size()
        && pickRect (4, 0).withHeight (24.0f * (float) pickVisibleRows()).contains (e.position / unitScale()))
    {
        const int n = brandGroups()[(size_t) pickBrand].items.size();
        pickScroll = jlimit (0, jmax (0, n - pickVisibleRows()), pickScroll - d);
        askRepaintUnits (layout::screen); return;
    }
    if (h.kind == hPosUp || h.kind == hPosDown) setChoice ("position", jlimit (0, 2, roundToInt (proc.plain ("position")) - d));
    else if (h.kind == hVoice && proc.display().voiceUsed) setChoice ("voice", jlimit (0, 2, roundToInt (proc.plain ("voice")) - d));
}

//==============================================================================
// Ecran de choix du micro cible : marques a gauche, modeles a droite (remplace le tambour)
//==============================================================================
const std::vector<CoilminesEditor::BrandGroup>& CoilminesEditor::brandGroups()
{
    static const std::vector<BrandGroup> groups = []
    {
        std::vector<BrandGroup> gr;
        const auto& l = CoilminesProcessor::targetList();
        for (int i = 0; i < l.size(); ++i)
        {
            const String b (coil::pickups[l[i]].brand);
            BrandGroup* g = nullptr;
            for (auto& x : gr) if (x.name == b) g = &x;
            if (g == nullptr) { gr.push_back ({ b, {} }); g = &gr.back(); }
            g->items.add (i);
        }
        return gr;
    }();
    return groups;
}

Rectangle<float> CoilminesEditor::calOpenRect() const
{
    const auto s = layout::screen;
    return { s.getRight() - 26 - 104 - 10 - 112, s.getY() + 64, 112, 24 };
}

Rectangle<float> CoilminesEditor::calCloseRect() const
{
    const auto s = layout::screen;
    return { s.getRight() - 26 - 88, s.getY() + 16, 88, 24 };
}

int CoilminesEditor::pickVisibleRows() const { return 11; }

Rectangle<float> CoilminesEditor::pickRect (int part, int i) const
{
    const auto s = layout::screen;
    const float x0 = s.getX() + 20, top = s.getY(), split = 192;
    switch (part)
    {
        case 0:  return { x0 + i * 40.0f, top + 10, 34, 22 };                    // A / B
        case 1:  return { x0 + 94 + i * 80.0f, top + 10, 74, 22 };               // NECK / BRIDGE
        case 2:  return { s.getRight() - 20 - 112, top + 9, 112, 24 };           // CALIBRATE
        case 3:  return { s.getX(), top + 60 + i * 24.0f, split, 24 };           // marque
        case 4:  return { s.getX() + split + 1, top + 60 + i * 24.0f, s.getWidth() - split - 1, 24 };   // modele
        case 5:  return { s.getRight() - 20 - 96 - 10 - 88, s.getBottom() - 37, 88, 26 };   // CANCEL
        case 6:  return { s.getRight() - 20 - 96, s.getBottom() - 37, 96, 26 };   // SELECT
        default: return {};
    }
}

const char* CoilminesEditor::pickSlotId() const
{
    return pickSet == 1 ? (pickPos == 0 ? "bNeck" : "bBridge") : (pickPos == 0 ? "aNeck" : "aBridge");
}

void CoilminesEditor::openPicker()
{
    const char* ids[4] = { "aBridge", "aNeck", "bBridge", "bNeck" };
    for (int i = 0; i < 4; ++i) pickSaved[i] = roundToInt (proc.plain (ids[i]));
    pickSaved[4] = proc.plain ("setB") > 0.5f ? 1 : 0;
    pickSet = pickSaved[4];
    pickPos = roundToInt (proc.plain ("position")) == 0 ? 0 : 1;
    const int cur = roundToInt (proc.plain (pickSlotId()));
    const auto& gr = brandGroups();
    pickBrand = (int) gr.size(); pickScroll = 0;
    for (size_t b = 0; b < gr.size(); ++b)
        if (const int k = gr[b].items.indexOf (cur); k >= 0) { pickBrand = (int) b; pickScroll = jmax (0, k - pickVisibleRows() + 1); }
    calOpen = false; pickOpen = true;
    repaint();
}

void CoilminesEditor::closePicker (bool keep)
{
    if (! pickOpen) return;
    if (! keep)
    {
        const char* ids[4] = { "aBridge", "aNeck", "bBridge", "bNeck" };
        for (int i = 0; i < 4; ++i) if (roundToInt (proc.plain (ids[i])) != pickSaved[i]) setChoice (ids[i], pickSaved[i]);
        if (auto* p = proc.apvts.getParameter ("setB"))
            if ((p->getValue() > 0.5f) != (pickSaved[4] == 1)) { p->beginChangeGesture(); p->setValueNotifyingHost (pickSaved[4] ? 1.0f : 0.0f); p->endChangeGesture(); }
    }
    pickOpen = false;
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
    const auto& gr = brandGroups();
    const int cur = roundToInt (proc.plain (pickSlotId()));
    const bool none = cur >= CoilminesProcessor::noneIndex();

    auto pill = [&] (Rectangle<float> r, const String& t, bool on, float em)
    {
        g.setColour (on ? amber.withAlpha (0.20f) : Colours::transparentBlack); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? amber : amber.withMultipliedBrightness (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, on ? 1.4f : 1.0f);
        drawText (g, t, em, r.getCentreX(), r.getCentreY() + 0.5f, on ? amber : amber.withMultipliedBrightness (0.62f), 0.14f, 0);
    };
    // en-tete : jeu A / B, micro manche / chevalet, CALIBRATE
    for (int i = 0; i < 2; ++i) pill (pickRect (0, i), i == 0 ? "A" : "B", pickSet == i, 10.0f);
    for (int i = 0; i < 2; ++i) pill (pickRect (1, i), i == 0 ? "NECK" : "BRIDGE", pickPos == i, 9.0f);
    {
        const auto r = pickRect (2);
        g.setColour (amber.withAlpha (0.10f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (amber); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.2f);
        g.drawEllipse (r.getX() + 12, r.getCentreY() - 4.5f, 9, 9, 1.4f);
        g.fillEllipse (r.getX() + 14.8f, r.getCentreY() - 1.7f, 3.4f, 3.4f);
        drawText (g, "CALIBRATE", 9.5f, r.getCentreX() + 8, r.getCentreY() + 0.5f, amber, 0.16f, 0);
    }
    g.setColour (dim2);
    g.drawLine (s.getX(), top + 42, s.getRight(), top + 42, 1.0f);
    g.drawLine (s.getX() + split, top + 42, s.getX() + split, s.getBottom() - 46, 1.0f);
    g.drawLine (s.getX(), s.getBottom() - 46, s.getRight(), s.getBottom() - 46, 1.0f);
    drawText (g, "BRAND", 8.0f, s.getX() + 14, top + 52, dim, 0.18f, 1);
    if (pickBrand < (int) gr.size())
        drawText (g, String::fromUTF8 ("MODEL  \xc2\xb7  ") + gr[(size_t) pickBrand].name.toUpperCase(), 8.0f, s.getX() + split + 15, top + 52, dim, 0.18f, 1);

    auto highlight = [&] (Rectangle<float> r)
    {
        g.setGradientFill (ColourGradient (amber.withAlpha (0.22f), r.getX(), 0, amber.withAlpha (0.05f), r.getRight(), 0, false));
        g.fillRect (r);
        g.setColour (amber); g.fillRect (r.withWidth (2.5f));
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
            const bool sel = ti == cur;
            if (sel) highlight (r);
            g.setColour (Colours::white.withAlpha (0.035f)); g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getBottom(), 1.0f);
            g.setColour (sel ? amber : white); g.setFont (Font (FontOptions (medFace).withPointHeight (12.5f)));
            g.drawText (d.model, r.withTrimmedLeft (15).withTrimmedRight (60), Justification::centredLeft, true);
            float cx = r.getRight() - 14;
            auto chip = [&] (const String& t)
            {
                const auto c = Rectangle<float> (cx - 16, r.getCentreY() - 7, 16, 14);
                g.setColour (amber.withAlpha (sel ? 0.75f : 0.45f)); g.drawRoundedRectangle (c.reduced (0.5f), 3.5f, 1.0f);
                drawText (g, t, 7.5f, c.getCentreX(), c.getCentreY() + 0.5f, amber.withAlpha (sel ? 1.0f : 0.8f), 0.0f, 0);
                cx -= 21;
            };
            chip (d.pos == 2 ? "B" : d.pos == 0 ? "N" : "M");
            if (d.strings == 7) chip ("7");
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
        g.drawText ("No target pickup : the source guitar is heard raw.", pickRect (4, 4).withHeight (24), Justification::centred, false);
    }
    // pied : micro choisi + CANCEL / SELECT
    const float x0 = s.getX() + 20;
    if (none)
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
        g.setColour (amber); g.fillRoundedRectangle (o, o.getHeight() * 0.5f);
        drawText (g, "SELECT", 10.0f, o.getCentreX(), o.getCentreY() + 0.5f, Colour (0xff1a0f02), 0.18f, 0);
    }
}

//==============================================================================
// Choix du micro cible : tambour centre sous le nom de la cible (micro de la position du selecteur)
//==============================================================================
void CoilminesEditor::openTargetDrum()
{
    const bool setB = proc.plain ("setB") > 0.5f;
    const int pos = roundToInt (proc.plain ("position"));
    const char* id = setB ? (pos == 0 ? "bNeck" : "bBridge") : (pos == 0 ? "aNeck" : "aBridge");
    auto* c = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id));
    if (c == nullptr) return;
    const float s = unitScale();
    const auto anchor = Rectangle<float> (layout::frameW * 0.5f + 10, layout::screen.getY() + 34, layout::screen.getRight() - layout::frameW * 0.5f - 36, 28)
                            .transformedBy (AffineTransform::scale (s));
    const String idStr (id);
    drum = std::make_unique<DrumSelector> (c->choices, c->getIndex(), anchor, amber, medFace, [this, idStr] (int idx) { setChoice (idStr.toRawUTF8(), idx); });
    drum->unit = s;
    Component::SafePointer<CoilminesEditor> safeEd (this);
    drum->onClose = [safeEd] { MessageManager::callAsync ([safeEd] { if (auto* ed = safeEd.getComponent()) { ed->drum.reset(); ed->repaint(); } }); };
    drum->setBounds (getLocalBounds());
    addAndMakeVisible (*drum);
    drum->grabKeyboardFocus();
    showMessage (String (setB ? "SET B  " : "SET A  ") + (pos == 0 ? "NECK" : "BRIDGE") + " TARGET");
}

void CoilminesEditor::showPresetMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Factory presets");
    for (int i = 0; i < CoilminesProcessor::getNumFactoryPresets(); ++i)
        m.addItem (100 + i, CoilminesProcessor::getFactoryPreset (i).name, true, proc.presetIsFactory() && proc.getCurrentProgram() == i);
    const auto users = proc.userPresetNames();
    if (! users.isEmpty())
    {
        m.addSectionHeader ("User presets");
        for (int i = 0; i < users.size(); ++i) m.addItem (1000 + i, users[i], true, ! proc.presetIsFactory() && proc.presetName() == users[i]);
    }
    m.addSeparator();
    m.addItem (90, "Save preset...");
    m.setLookAndFeel (&menuLnf);
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (scaled (layout::presetRect))),
        [safe = Component::SafePointer<CoilminesEditor> (this), users] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 90) safe->askSavePreset();
            else if (r >= 100 && r < 1000) safe->proc.applyFactoryPreset (r - 100);
            else if (r >= 1000) safe->proc.loadUserPreset (users[r - 1000]);
        });
}

void CoilminesEditor::askSavePreset()
{
    auto* aw = new AlertWindow ("Save preset", "Name of the user preset:", MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", proc.presetIsFactory() ? proc.presetName() + " (user)" : proc.presetName());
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
    PopupMenu factory, load;
    for (int i = 0; i < CoilminesProcessor::getNumFactoryPresets(); ++i)
        factory.addItem (100 + i, String (i + 1) + ". " + CoilminesProcessor::getFactoryPreset (i).name, true, proc.presetIsFactory() && proc.getCurrentProgram() == i);
    menu.addSubMenu ("Factory presets", factory);
    const auto users = proc.userPresetNames();
    for (int i = 0; i < users.size(); ++i) load.addItem (2000 + i, users[i], true, ! proc.presetIsFactory() && proc.presetName() == users[i]);
    if (users.isEmpty()) load.addItem (1999, "(no user preset yet)", false);
    menu.addSubMenu ("Load user preset", load);
    menu.addItem (90, "Save user preset...");
    menu.addSeparator();

    // micros cibles : jeu A / B, chevalet / manche, ranges par marque
    const char* slotIds[4] = { "aBridge", "aNeck", "bBridge", "bNeck" };
    const char* slotNames[4] = { "Set A : bridge pickup", "Set A : neck pickup", "Set B : bridge pickup", "Set B : neck pickup" };
    const auto& l = CoilminesProcessor::targetList();
    for (int s = 0; s < 4; ++s)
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
            const char* slotIds[4] = { "aBridge", "aNeck", "bBridge", "bNeck" };
            if (r == NineHandsWindow::idLatch || r == NineHandsWindow::idMomentary) ed.setChoice ("midiFsMode", r == NineHandsWindow::idMomentary ? 1 : 0);
            else if (r == 90) ed.askSavePreset();
            else if (r == 95) { if (ed.calOpen) { ed.calOpen = false; ed.repaint(); } else ed.openCalibration(); }
            else if (r >= 5000 && r < 5200) ed.handleGuitarMenu (r - 5000);
            else if (r >= 100 && r < 1000) pr.applyFactoryPreset (r - 100);
            else if (r >= 3000 && r < 3800) ed.setChoice (slotIds[(r - 3000) / 200], (r - 3000) % 200);
            else if (r >= 2000 && r < 2000 + users.size()) pr.loadUserPreset (users[r - 2000]);
            else if (r >= 1000 && r < 1000 + CoilminesProcessor::numLearn) pr.learnTarget.store (r - 1000);
            else if (r >= 1100 && r < 1100 + CoilminesProcessor::numLearn) pr.ccMap[r - 1100].store (-1);
            else if (r == 1200) pr.learnTarget.store (-1);
            else if (r == 1201) { pr.learnTarget.store (-1); pr.resetMidiMap(); }
        });
}
