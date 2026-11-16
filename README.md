# Coilmines

**Coilmines** (NINE HANDS | DSP) remplace le micro de ta guitare par un autre, **à la même place** : chevalet, manche ou les deux, selon la position choisie sur la guitare. Le plugin part de la DI, retire la signature électrique du micro d'origine (Spira T-407, Villain céramique) et applique celle du micro choisi parmi 58 modèles chiffrés (Seymour Duncan, DiMarzio, EMG, Fishman Fluence, Bare Knuckle, Gibson, Fender). Un **calibrage** mesure le vrai micro de la guitare pour un rendu plus juste.

<p align="center">
  <a href="https://github.com/Nine-Hands-Dsp/Coilmines/releases/latest/download/Coilmines-VST3-Windows.zip"><img alt="Télécharger pour Windows" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-Windows-0078D6?style=for-the-badge"></a>
  <a href="https://github.com/Nine-Hands-Dsp/Coilmines/releases/latest/download/Coilmines-VST3-macOS.zip"><img alt="Télécharger pour macOS" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-macOS-111111?style=for-the-badge&logo=apple&logoColor=white"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/Coilmines/releases/latest/download/Coilmines-Notice.pdf"><img alt="Notice (PDF)" src="https://img.shields.io/badge/%F0%9F%93%96%20Notice-PDF%20fran%C3%A7ais-cd8c5c?style=for-the-badge"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/Coilmines/releases/latest"><img alt="Dernière version" src="https://img.shields.io/github/v/release/Nine-Hands-Dsp/Coilmines?label=derni%C3%A8re%20version&color=cd8c5c"></a>
</p>

## Installation

Les boutons ci-dessus téléchargent toujours la dernière version.

- **Windows** : copier `Coilmines.vst3` dans `C:\Program Files\Common Files\VST3\`.
- **macOS** : copier `Coilmines.vst3` dans `~/Library/Audio/Plug-Ins/VST3/`.

Dans Reaper : placer Coilmines en premier sur la piste guitare, avant les pédales, Ampire et Impulse.

## Commandes

| Commande | Rôle |
|---|---|
| **POSITION** (NECK / BOTH / BRIDGE) | À régler comme le sélecteur de la guitare : le micro cible prend la place de celui qui joue. BOTH = les deux micros cibles en parallèle. |
| Écran : **TARGET** | Clic sur le nom : tambour de choix du micro cible pour la position en cours. Clic droit : les quatre emplacements (jeu A / B, chevalet / manche), rangés par marque. |
| **MORPH** | 0 % = DI d'origine, 100 % = micro cible. |
| **MAGNET** | Aimant plus fort : un peu plus de niveau et une légère saturation paire. |
| **BODY / CHIME** | Graves (160 Hz) et brillance (4,2 kHz), ± 6 dB. |
| **OUTPUT** | Niveau de sortie, ± 12 dB. |
| **MATCH LEVEL** | Égalise le niveau perçu entre micros. Coupé : l'écart réel de sortie entre micros est conservé. |
| **PEAK PROTECT** | Limite douce à -1 dBFS. |
| **VOICE 1-2-3** | Voix des Fishman Fluence (actives seulement avec un Fluence). |
| **CAL** | Ouvre le calibrage (voir plus bas). |
| Footswitch **A / B** | Bascule entre les deux jeux de micros cibles (anneau allumé = jeu B). |
| Footswitch **BYPASS** | Coupe l'effet (fondu de 20 ms). |

Tout se pilote en MIDI Learn (clic droit sur une commande), aucun CC n'est assigné d'usine. Fenêtre 60 / 75 / 100 % (jusqu'à 150 %), réglage Glow 25 à 100 %.

## Calibrage (touche CAL)

**Onglet 1 · GUITAR** : valeurs mesurées au multimètre, enregistrées pour tous les projets (`Nine Hands DSP/Coilmines/Guitar calibration.xml`).
- résistance (DCR) du micro chevalet et du micro manche, mesurée au jack de la guitare, volume et tonalité à fond ;
- valeur des potards, impédance d'entrée de la carte son (SSL 18 : 1 MΩ), longueur du câble.

**Onglet 2 · SWEEP** : mesure de la vraie courbe du micro.
1. Bobine d'excitation : une trentaine de tours de fil fin (3 cm de large), une résistance de 1 kΩ en série.
2. La brancher sur une sortie libre de la carte son et envoyer la piste vers cette sortie.
3. Poser la bobine à plat sur le micro, cordes étouffées.
4. Sélectionner ce micro sur la guitare (volume à fond), choisir NECK ou BRIDGE, puis START : balayage de 8 s à -18 dBFS sur la sortie de la piste.
5. Coilmines déconvolue l'enregistrement et ajuste l'inductance, la capacité et les pertes du micro. Résultat affiché (mesure et modèle), puis **KEEP** pour l'adopter.

Sans balayage, le micro d'origine est **estimé** à partir de sa DCR (badge ESTIMATED à l'écran) ; après balayage, le badge passe à CALIBRATED.

## Modèle

- Circuit équivalent de chaque micro : R_dc, inductance L avec pertes par courants de Foucault (R_p), capacité propre, chargé par les potards, l'entrée et le câble.
- Effet d'ouverture (humbucker à deux rangées de pôles, simple bobinage, P-90) calculé corde par corde pour une 7 cordes 26,5" en Drop G♯.
- Gain correctif plafonné en douceur (+12 dB) : pas de bruit remonté dans l'extrême aigu.
- Filtre à phase minimale (convolution, latence nulle), recalculé à chaque réglage.
- Catalogue, sources et méthodes de calcul : `tools/catalog/` (`MODELE_SCIENTIFIQUE_COILMINES.md`, `catalogue_src.py`, `modele.py`). `PickupCatalog.h` est généré par `gen_catalog.py`.

## Développement

JUCE 8.0.15, CMake, VST3 Windows et macOS (build GitHub Actions, Release publiée à chaque version). Anti-gel v2 appliqué (rendu logiciel sous Windows, caches reconstruits par le timer, aucun appel à l'hôte depuis le thread audio).

`tools/render` compile le processeur et la fenêtre sous Linux : test du filtre contre le modèle (écart < 0,05 dB), test du calibrage de bout en bout sur un micro simulé, captures dans `design/`. `tools/art/make_art.py` génère le fond, les pièces photo et `Layout.h`.

## Historique

- **1.0.0** : première version. 58 micros, positions NECK / BOTH / BRIDGE, jeux A / B, calibrage par multimètre et par balayage.
