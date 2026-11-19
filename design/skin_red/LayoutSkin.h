#pragma once
// NINE HANDS | DSP - Coilmines : repères de la façade "skin rouge" (v5).
// Unités du plugin = pixels de design / 2 (la plaque fait 2350 x 1800 px = 1175 x 900 unités), comme Layout.h existant.
// Tous les sprites sont à poser EXACTEMENT à ces coordonnées : l'éclairage (dégradé gauche -> droite) est cuit par position.
// Fichier généré à partir de manifest.json (Coilmines_skin_red).
#include <juce_graphics/juce_graphics.h>

namespace skin
{
constexpr float frameW = 1175.00f, frameH = 900.00f;

// ---- potards : centre + rayon (unités), sprites carrés de 70 x 70 unités (couronne tournante + reflet fixe) ----
struct KnobPos { const char* id; float x, y, r; };
const KnobPos knobs[] = { { "morph", 200.00f, 521.93f, 35.00f }, { "magnet", 393.75f, 521.93f, 35.00f }, { "body", 587.50f, 521.93f, 35.00f }, { "chime", 781.25f, 521.93f, 35.00f }, { "output", 975.00f, 521.93f, 35.00f } };
// jauge LCD autour de chaque potard (écran : à dessiner par le plugin) : rayon de l'arc, épaisseur, balayage -135..+135 deg (0 = haut)
constexpr float gaugeR = 42.50f, gaugeW = 4.00f, gaugeStartDeg = -135.0f, gaugeEndDeg = 135.0f;
// graduation (ex. "66%") : texte noir centré sur le centre du potard, police Orbitron Regular ~ 18.4 units
constexpr float knobReadoutFont = 18.40f;

// ---- rectangles des sprites (unités) ----
struct SpriteRect { const char* id; juce::Rectangle<float> r; };
const SpriteRect switches[] = { { "strings", { 277.00f, 712.50f, 33.50f, 67.00f } }, { "coil", { 424.00f, 713.00f, 33.50f, 67.00f } }, { "pickup", { 571.00f, 713.00f, 33.50f, 67.00f } }, { "active", { 718.00f, 713.00f, 33.50f, 67.00f } }, { "voice", { 865.00f, 713.00f, 33.50f, 67.00f } } };
// positions par défaut (ordre top / mid / bottom) : strings=bottom, coil=bottom, pickup=top, active=bottom, voice=mid
const SpriteRect footswitches[] = { { "bypass", { 96.00f, 721.00f, 101.00f, 87.50f } }, { "ab", { 978.00f, 721.00f, 101.00f, 87.50f } } };
const SpriteRect footswitchLeds[] = { { "bypass", { 85.00f, 710.00f, 123.00f, 109.50f } }, { "ab", { 967.00f, 710.00f, 123.00f, 109.50f } } };
// boutons poussoirs MATCH / PEAK : le sprite inclut la découpe noire de 4 px (et le halo en état "on")
const SpriteRect buttons[] = { { "match", { 89.50f, 360.50f, 64.00f, 39.00f } }, { "peak", { 1021.50f, 360.50f, 64.00f, 39.00f } } };
const SpriteRect arrows[] = { { "left", { 399.50f, 616.00f, 30.00f, 30.00f } }, { "right", { 745.50f, 616.00f, 30.00f, 30.00f } } };

// ---- ÉCRANS (contenu à dessiner par le propriétaire du dépôt ; la plaque contient le verre noir vide) ----
struct ScreenRect { const char* id; juce::Rectangle<float> r; float corner; };
const ScreenRect screens[] = {
    { "main",  { 206.00f, 71.00f, 763.00f, 316.00f }, 8.85f },   // grand écran (verre, bevel inversé autour)
    { "preset",{ 390.00f, 606.66f, 395.00f, 49.00f }, 24.50f },   // écran "pill" (cut-out noir de 4 px autour, flush)
    { "vuL",   { 110.50f, 79.00f, 22.00f, 243.00f }, 0.0f },        // fenêtre du VU-mètre gauche (fond 504351)
    { "vuR",   { 1042.50f, 79.00f, 22.00f, 243.00f }, 0.0f },        // fenêtre du VU-mètre droit
};
// VU-mètre : 24 segments, marge 4 u, pas = (486/2 - 8) / 24 u, hauteur de segment = 70 % du pas, 22 x 243 u
constexpr int vuSegments = 24; constexpr float vuPad = 4.0f;
// la fonction qui dessine les écrans doit s'arrêter AVANT screensGlassOverlay (reflets 0.2-0.25 de roughness) peint par-dessus

// ---- couleurs de référence ----
constexpr juce::uint32 vuBackground = 0xff504351, ledWhite = 0xfffaf5ee;
}
