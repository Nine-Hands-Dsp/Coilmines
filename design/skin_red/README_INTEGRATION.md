# Coilmines – skin rouge (v5) : sprites pour le VST JUCE

Sortie préparée pour être intégrée au dépôt `Nine-Hands-Dsp/Coilmines` **par le propriétaire du dépôt** (rien n'est poussé).
Elle suit les conventions du dépôt : JUCE 8, unités du plugin = pixels / 2 (plaque 2350 x 1800 px = 1175 x 900 unités, comme `Layout.h`),
potards via `nh::Knob` (`NHKnob.h`, non modifié).

## Contenu

| Élément | Fichiers |
|---|---|
| Fond complet | `png/plate.png` (2350x1800) : boîtier rouge pailleté, bevels, textes, logo, jacks, vis, **centres fixes des potards**, ombres et occlusion de tous les éléments mobiles, verre noir **vide** des écrans |
| Reflets des écrans | `png/screens_glass_overlay.png` (2350x1800, alpha) : reflets (roughness 0.2-0.25) à peindre **par-dessus** le contenu des écrans |
| Potards x5 | `png/knobs/knob_<id>_crown.png` (140 px) + `@2x` (280 px), `knob_<id>_highlight.png` + `@2x` ; ids : morph, magnet, body, chime, output |
| Sélecteurs x5 | `png/switches/switch_<id>_<top|mid|bottom>.png` (67x134 px) ; ids : strings, coil, pickup, active, voice |
| Footswitches x2 | `png/footswitch/fs_<bypass|ab>_<up|down>.png` (202x175) + `fs_<id>_led.png` (anneau lumineux, 246x219, à superposer) |
| Boutons poussoirs x2 | `png/buttons/btn_<match|peak>_<off|down|on>.png` (128x78, incluent la découpe noire de 4 px) + `btn_<id>_led.png` (halo, même cadre) |
| Flèches du preset | `png/screens/arrow_left.png`, `arrow_right.png` (60x60) |
| Repères | `LayoutSkin.h` (unités), `manifest.json` (pixels **et** unités, un enregistrement par sprite) |
| Composants JUCE | `CoilminesSkin.h` : `StateSprite`, `FootSwitchSprite`, `PushButtonSprite`, `SelectorSwitch`, `Plate`, `knobLayers()` |
| Contrôles | `reference/` : rendu complet, assemblage par défaut, planche des états |

## Règles importantes

1. **Poser chaque sprite exactement à ses coordonnées** (`LayoutSkin.h` / `manifest.json`). L'éclairage (lumière en haut à gauche à 45°, dégradé plus clair à gauche et plus sombre à droite) est **cuit par position** : un même sélecteur n'est donc pas interchangeable d'un emplacement à l'autre.
2. **Ordre de peinture** : `plate` -> contenu des écrans (à faire par le plugin) -> `glass overlay` (dans `paintOverChildren`) ; les sprites sont des composants enfants.
3. **Potards** : le centre (disque brossé) est fixe et déjà dans la plaque. Seule la couronne tourne, le reflet est fixe par-dessus. `nh::Knob::Layers` : `crown` et `highlight` seulement (`shadow`, `cap`, `wear`, `marker` vides : ombre et occlusion sont dans la plaque). Plage `-135..+135 deg`, identique au `KnobStyle` par défaut. La **graduation** (« 66% », texte noir Orbitron Regular ~18,4 u) et la **jauge LCD** (arc r = 42,5 u, épaisseur 4 u) sont à dessiner par le plugin.
4. **Ce qui n'est pas dans la plaque** (écrans : à faire par le propriétaire) : grand écran, écran « pill » (preset), fenêtres des deux VU-mètres (fond 504351, 24 segments), jauges LCD des potards, flèches du preset (sprites fournis à part), graduations des potards.
5. Les plans `@2x` sont fournis pour les potards (tournent dans `nh::Knob`, qui re-échantillonne à l'échelle du composant). Les autres sprites sont au pixel de design (1x).

## États fournis

* **Sélecteurs** : 3 images (haut / milieu / bas). Les sélecteurs 2 positions (strings, coil, active) utilisent haut et bas ; `pickup` (Pickup 1 / 1+2 / Pickup 2) et `voice` (Voice 1 / 2 / Voice 3) utilisent les 3. Positions par défaut du mockup : strings = bas, coil = bas, pickup = haut, active = bas, voice = milieu. Fondu enchaîné fourni (`StateSprite`).
* **Footswitch** : `up`, `down` (touche enfoncée) et anneau LED blanc en overlay (`setLit`). **L'état `down` est dérivé par calcul** de l'image fournie (cuvette plus petite de 3 % et plus sombre) : pas une photo.
* **Boutons poussoirs** : `off`, `down` (touche enfoncée, ombre interne) et `on` (verrouillé : halo blanc dans la découpe de 4 px). Les états `down` et `on` sont **des propositions de design** (le mockup ne montre que `off`) ; couleur de halo à valider.

## Exemple d'intégration (PluginEditor)

```cpp
#include "CoilminesSkin.h"            // après NHKnob.h
// BinaryData : juce_add_binary_data (NomCible SOURCES png/**/*.png) -> BinaryData::knob_morph_crown_png, etc.

skin::Plate plate { skin::loadImage (BinaryData::plate_png, BinaryData::plate_pngSize),
                    skin::loadImage (BinaryData::screens_glass_overlay_png, BinaryData::screens_glass_overlay_pngSize) };

// potard (couronne tournante + reflet fixe)
auto layers = skin::knobLayers (skin::loadImage (BinaryData::knob_morph_crown_png,     BinaryData::knob_morph_crown_pngSize),
                                skin::loadImage (BinaryData::knob_morph_highlight_png, BinaryData::knob_morph_highlight_pngSize));
morph = std::make_unique<nh::Knob> (*apvts.getParameter ("morph"), layers);
morph->setBounds (juce::Rectangle<float> (skin::knobs[0].x - 35, skin::knobs[0].y - 35, 70, 70).toNearestInt());

// footswitch BYPASS
auto up   = skin::loadImage (BinaryData::fs_bypass_up_png,   BinaryData::fs_bypass_up_pngSize);
auto down = skin::loadImage (BinaryData::fs_bypass_down_png, BinaryData::fs_bypass_down_pngSize);
auto led  = skin::loadImage (BinaryData::fs_bypass_led_png,  BinaryData::fs_bypass_led_pngSize);
bypass = std::make_unique<skin::FootSwitchSprite> (std::vector<juce::Image> { up, down }, juce::Rectangle<float> (11, 11, 101, 87.5f));
bypass->setLed (led, { 0, 0, 123, 109.5f });
bypass->setBounds (skin::footswitchLeds[0].r.toNearestInt());      // le composant couvre l'anneau LED ; le sprite est décalé de 11 u
bypass->onClick = [this] { /* basculer le bypass */ bypass->setLit (/* effet actif ? */ true); };

// éditeur
void paint (juce::Graphics& g) override              { plate.paintPlate (g, getLocalBounds().toFloat()); /* + écrans */ }
void paintOverChildren (juce::Graphics& g) override  { plate.paintGlass (g, getLocalBounds().toFloat()); }
```

(L'éditeur est supposé dessiné à l'échelle 1 ; avec `setScaleFactor`/redimensionnement, appliquer le même facteur aux rectangles.)

## Réserves

* **Non compilé** : JUCE n'est pas disponible dans l'environnement de génération ; `CoilminesSkin.h` n'utilise que l'API JUCE 8 standard et doit être relu et compilé par le propriétaire.
* Vérification faite : plaque + sprites assemblés par défaut = rendu complet du design (écart moyen 0,23 / 255 ; seules les zones dynamiques diffèrent : segments VU, arcs LCD, graduations).
* Le dépôt génère son `Layout.h` via `tools/art/make_art.py` ; `LayoutSkin.h` est un fichier séparé (namespace `skin`) pour éviter tout conflit.
* Coloris fourni : rouge (v5). Les autres coloris (violet, vert, noir, orange, bleu, turquoise, rose, camouflages) peuvent être exportés de la même façon.
