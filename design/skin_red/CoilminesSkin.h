#pragma once
// NINE HANDS | DSP - Coilmines : composants JUCE pour animer les sprites du skin rouge.
// Complète NHKnob.h (nh::Knob) sans le modifier. NON COMPILÉ lors de la génération (JUCE absent de l'environnement) :
// API JUCE 8 standard uniquement ; à relire / compiler par le propriétaire du dépôt.
#include <juce_gui_basics/juce_gui_basics.h>
#include "NHKnob.h"      // nh::Knob (déjà dans le dépôt)
#include "LayoutSkin.h"

namespace skin
{
inline juce::Image loadImage (const void* data, int size)
{
    return juce::ImageFileFormat::loadFrom (data, (size_t) size);
}

// Plaque (fond complet : boîtier, bevels, textes, jacks, vis, centres de potards, verre des écrans vide) + reflets des écrans.
struct Plate
{
    juce::Image plate, glass;               // plate.png (2350x1800) et screens_glass_overlay.png (même taille)

    void paintPlate (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (plate, area);
    }
    // à appeler APRES le dessin du contenu des écrans (paintOverChildren de l'éditeur)
    void paintGlass (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (glass, area);
    }
};

// Sprite à états avec fondu enchaîné (sélecteurs, footswitches, boutons) et halo LED optionnel.
// Les coordonnées d'un sprite sont celles de LayoutSkin.h (unités) ; le composant doit être placé avec ces rectangles.
class StateSprite : public juce::Component, private juce::Timer
{
public:
    StateSprite (std::vector<juce::Image> stateImages, juce::Rectangle<float> spriteArea = {})
        : states (std::move (stateImages)), area (spriteArea) {}

    // halo/anneau lumineux (png avec alpha) : ledArea est exprimé dans le repère du composant
    void setLed (juce::Image img, juce::Rectangle<float> ledAreaInComponent) { led = std::move (img); ledArea = ledAreaInComponent; repaint(); }

    void setState (int s, bool animate = true)
    {
        s = juce::jlimit (0, (int) states.size() - 1, s);
        if (s == current) return;
        previous = current; current = s; fade = animate ? 0.0f : 1.0f;
        if (animate) startTimerHz (60); else repaint();
    }
    int getState() const { return current; }

    void setLit (bool on, bool animate = true) { litTarget = on ? 1.0f : 0.0f; if (! animate) litLevel = litTarget; startTimerHz (60); repaint(); }

    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        const auto r = area.isEmpty() ? getLocalBounds().toFloat() : area;
        if (fade < 1.0f && previous != current) { g.setOpacity (1.0f); g.drawImage (states[(size_t) previous], r); }
        g.setOpacity (fade < 1.0f ? fade : 1.0f);
        g.drawImage (states[(size_t) current], r);
        if (led.isValid() && litLevel > 0.001f)
        {
            g.setOpacity (litLevel);
            g.drawImage (led, ledArea.isEmpty() ? getLocalBounds().toFloat() : ledArea);
        }
    }

protected:
    std::vector<juce::Image> states;
    juce::Image led;
    juce::Rectangle<float> area, ledArea;
    int current = 0, previous = 0;
    float fade = 1.0f, litLevel = 0.0f, litTarget = 0.0f;

private:
    void timerCallback() override
    {
        bool busy = false;
        if (fade < 1.0f)            { fade = juce::jmin (1.0f, fade + 0.25f); busy = true; }
        if (litLevel != litTarget)  { litLevel += juce::jlimit (-0.2f, 0.2f, litTarget - litLevel); busy = busy || litLevel != litTarget; }
        repaint();
        if (! busy) stopTimer();
    }
};

// Footswitch : états { up, down } + anneau LED. Cliquer = appuie, relâcher = onClick (la LED est pilotée de l'extérieur : setLit).
class FootSwitchSprite : public StateSprite
{
public:
    using StateSprite::StateSprite;
    std::function<void()> onClick;
    void mouseDown (const juce::MouseEvent&) override { setState (1, false); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        setState (0, false);
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }
};

// Bouton poussoir (MATCH LEVEL / PEAK PROTECT) : états { off, down, on } ; "on" = verrouillé (halo blanc dans la découpe).
class PushButtonSprite : public StateSprite
{
public:
    using StateSprite::StateSprite;
    std::function<void (bool)> onToggle;
    void setOn (bool on) { isOn = on; setState (isOn ? 2 : 0, false); setLit (isOn); }
    bool getOn() const { return isOn; }
    void mouseDown (const juce::MouseEvent&) override { setState (1, false); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition())) { setOn (! isOn); if (onToggle) onToggle (isOn); }
        else setOn (isOn);
    }
private:
    bool isOn = false;
};

// Sélecteur 2 ou 3 positions : images { top, mid, bottom } ; position 0 = haut. Clic = position la plus proche du curseur.
class SelectorSwitch : public StateSprite
{
public:
    SelectorSwitch (std::vector<juce::Image> topMidBottom, int numPositionsIn = 3)
        : StateSprite (std::move (topMidBottom)), numPositions (juce::jlimit (2, 3, numPositionsIn)) {}
    std::function<void (int)> onChange;      // 0 = haut ... numPositions-1 = bas
    void setPosition (int p, bool animate = true) { pos = juce::jlimit (0, numPositions - 1, p); setState (stateFor (pos), animate); }
    int getPosition() const { return pos; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const float t = juce::jlimit (0.0f, 0.999f, e.position.y / (float) juce::jmax (1, getHeight()));
        const int p = juce::jlimit (0, numPositions - 1, (int) (t * (float) numPositions));
        if (p != pos) { setPosition (p); if (onChange) onChange (pos); }
    }
private:
    int stateFor (int p) const { return numPositions == 2 ? (p == 0 ? 0 : 2) : p; }   // 2 positions : top / bottom
    int numPositions, pos = 0;
};

// ---- Potards : brancher sur nh::Knob sans modifier NHKnob.h ----
// Le CENTRE (disque brossé) est fixe et déjà cuit dans plate.png ; la graduation "66%" est à dessiner par le plugin.
// nh::Knob::Layers { shadow, crown, cap, wear, marker, highlight } :
//   crown     = knob_<id>_crown.png (ou @2x)     -> tourne
//   highlight = knob_<id>_highlight.png (ou @2x) -> fixe, dessiné par-dessus
//   shadow / cap / wear / marker : laisser vides (ombre et occlusion sont cuites dans la plaque)
inline nh::Knob::Layers knobLayers (const juce::Image& crown, const juce::Image& highlight)
{
    nh::Knob::Layers l;
    l.crown = crown; l.highlight = highlight;
    return l;
}
} // namespace skin
