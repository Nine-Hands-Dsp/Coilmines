#pragma once
// Reperes de la facade « skin rouge » v5 (unites du plugin = pixels de l'image / 2 ; plate.png 2350 x 1800 = 1175 x 900 unites).
// Valeurs reprises de design/skin_red/LayoutSkin.h et manifest.json : chaque sprite se pose exactement a ces coordonnees
// (l'eclairage est cuit par position).
#include <juce_graphics/juce_graphics.h>
namespace layout
{
    constexpr float frameW = 1175.00f, frameH = 900.00f;

    // ---- ecrans
    const juce::Rectangle<float> mainScreen { 206.00f, 71.00f, 763.00f, 316.00f };   // grand ecran (verre)
    constexpr float mainCorner = 8.85f;
    // le contenu de l'ecran est dessine dans un repere virtuel de 370 unites de haut (celui des versions 1.x),
    // centre sur l'ecran et reduit a sa hauteur : screen = repere virtuel, screenToReal = passage au vrai ecran
    constexpr float screenK = 316.00f / 370.00f;
    const juce::Rectangle<float> screen { 587.50f - 763.00f / screenK * 0.5f, 150.00f, 763.00f / screenK, 370.00f };
    inline juce::AffineTransform screenToReal()
    {
        return juce::AffineTransform::translation (-screen.getCentreX(), -screen.getCentreY())
                   .scaled (screenK).translated (mainScreen.getCentreX(), mainScreen.getCentreY());
    }
    const juce::Rectangle<float> presetRect { 390.00f, 606.66f, 395.00f, 49.00f };   // ecran « pill » des presets
    constexpr float presetFont = 16.5f;
    const juce::Rectangle<float> arrowLeft { 399.50f, 616.00f, 30.00f, 30.00f }, arrowRight { 745.50f, 616.00f, 30.00f, 30.00f };
    const juce::Rectangle<float> vuL { 110.50f, 79.00f, 22.00f, 243.00f }, vuR { 1042.50f, 79.00f, 22.00f, 243.00f };
    constexpr int vuSegments = 24; constexpr float vuPad = 4.0f;
    constexpr juce::uint32 vuBackground = 0xff504351, ledWhite = 0xfffaf5ee;

    // ---- potards : couronne tournante + reflet fixe (70 x 70 unites), jauge LCD et graduation dessinees par le plugin
    struct KnobPos { const char* id; float x, y, r; };
    const KnobPos knobs[] = { { "morph", 200.00f, 521.93f, 35.00f }, { "magnet", 393.75f, 521.93f, 35.00f }, { "body", 587.50f, 521.93f, 35.00f },
                              { "chime", 781.25f, 521.93f, 35.00f }, { "output", 975.00f, 521.93f, 35.00f } };
    constexpr float gaugeR = 42.50f, gaugeW = 4.00f, knobReadoutFont = 18.40f;

    // ---- selecteurs (haut / milieu / bas)
    struct SpriteRect { const char* id; juce::Rectangle<float> r; };
    const SpriteRect switches[] = { { "strings", { 277.00f, 712.50f, 33.50f, 67.00f } }, { "coil", { 424.00f, 713.00f, 33.50f, 67.00f } },
                                    { "pickup", { 571.00f, 713.00f, 33.50f, 67.00f } }, { "active", { 718.00f, 713.00f, 33.50f, 67.00f } },
                                    { "voice", { 865.00f, 713.00f, 33.50f, 67.00f } } };
    // ---- footswitches : sprite et anneau LED
    const juce::Rectangle<float> fsBypass { 96.00f, 721.00f, 101.00f, 87.50f }, fsBypassLed { 85.00f, 710.00f, 123.00f, 109.50f };
    const juce::Rectangle<float> fsAB { 978.00f, 721.00f, 101.00f, 87.50f }, fsABLed { 967.00f, 710.00f, 123.00f, 109.50f };
    // ---- boutons poussoirs MATCH LEVEL (gauche) / PEAK PROTECT (droite)
    const juce::Rectangle<float> btnMatch { 89.50f, 360.50f, 64.00f, 39.00f }, btnPeak { 1021.50f, 360.50f, 64.00f, 39.00f };
}
