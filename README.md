# Coilmines

**Coilmines** (NINE HANDS | DSP) remplace le micro de ta guitare par un autre, **à la même place** : chevalet, manche ou les deux, selon la position choisie sur la guitare. Le plugin part de la DI, retire la signature électrique du micro d'origine (Spira T-407, Villain céramique) et applique celle du micro choisi parmi 69 modèles chiffrés (Seymour Duncan, DiMarzio, EMG, Fishman Fluence, Bare Knuckle, Gibson, Fender). Le bouton **CALIBRATE**, dans l'écran, écoute la guitare qui entre et en fait le **profil** du micro d'origine, pour un rendu plus juste.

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
| Sélecteur **Pickup 1 / 1+2 / Pickup 2** | À régler comme le sélecteur de la guitare (Pickup 1 = chevalet, Pickup 2 = manche) : le micro cible prend la place de celui qui joue. 1+2 = les deux micros cibles en parallèle. |
| Écran : **TARGET** | Clic sur le nom : écran de choix du micro cible, marques à gauche, modèles à droite (étiquettes BRIDGE / NECK, type HB / SC / TELE / P-90 / WR / EMG / FLUENCE, 7 STR), SELECT ou CANCEL. Clic droit : les six emplacements (jeux A / B / C, chevalet / manche), rangés par marque. |
| Sélecteurs **6 / 7 Strings**, **Single Coil / Humbucker**, **Passive / Active** | Filtres de la liste des micros dans l'écran de choix (ne changent pas le son), bouger l'un d'eux ouvre l'écran de choix déjà filtré ; ALL PICKUPS les coupe ; un filtre qui viderait la liste est ignoré (affiché en rouge). |
| **MORPH** | 0 % = DI d'origine, 100 % = micro cible (centre), jusqu'à 200 % = caractère du micro cible intensifié. |
| **MAGNET** | Aimant plus fort : un peu plus de niveau et une légère saturation paire. |
| **BODY / CHIME** | Graves (160 Hz) et brillance (4,2 kHz), ± 6 dB. |
| **OUTPUT** | Niveau de sortie, ± 12 dB. |
| Bouton **Level / Match** | Level allumé (au départ) : l'écart réel de sortie entre micros est conservé. Match allumé : niveau perçu égalisé, pour comparer les timbres seuls. |
| Bouton **Peak / Protect** | Protect allumé : limite douce à -1 dBFS ; Peak allumé : pas de limite. |
| Sélecteur **Voice 1 / 2 / 3** | Voix des Fishman Fluence (sans effet sur les autres micros). |
| Écran : **CALIBRATE** | Ouvre le calibrage et le profil par écoute (voir plus bas) ; CLOSE pour revenir. Rouge tant que le micro n'est pas calibré, vert ensuite. |
| **Presets** | Pas de presets d'usine : Default (guitare brute) au départ, puis presets utilisateur (Save, Delete, Load) ; VU-mètres ambre près de 0 dBFS et rouges à la saturation. |
| Footswitch **A / B / C** | Passe au jeu suivant : trois micros à comparer en basculant, on garde celui sur lequel on s'arrête (seule la lettre du jeu actif s'allume ; l'anneau s'allume à chaque changement). |
| Footswitch **BYPASS** | Coupe l'effet (fondu de 20 ms) ; l'inscription BYPASS est allumée quand Coilmines est actif. |

Tout se pilote en MIDI Learn (clic droit sur une commande), aucun CC n'est assigné d'usine. Fenêtre 60 / 75 / 100 % (jusqu'à 150 %), réglage Glow 25 à 100 %.

## Calibrage (bouton CALIBRATE)

**Guitares enregistrées** : en haut du calibrage, clic sur le nom de la guitare (ou clic droit > Guitar) : choisir une guitare, **Save**, **Save as** (aussi le bouton SAVE AS à côté du nom, et KEEP AS sur le résultat d'un profil), la renommer, en créer une nouvelle ou la supprimer. Le calibrage et le profil sont enregistrés dans la guitare active (`Nine Hands DSP/Coilmines/Guitars/<nom>.coilguitar`), et le projet recharge sa guitare à l'ouverture.

**Profil** (aucune mesure au multimètre, tout passe par l'audio). Deux façons :

**Par le jeu** : Coilmines écoute la guitare qui entre et en déduit le micro d'origine.
- Choisir NECK ou BRIDGE, sélectionner le même micro sur la guitare (volume à fond), puis un mode :
  - **QUICK** (environ 30 s) : jeu libre ; estimation rapide.
  - **STANDARD** (environ 90 s) : 21 notes seules sur tout le manche, puis 10 accords.
  - **EXPERT** (environ 3 min) : cordes à vide deux fois, milieu du manche, haut du manche, puis accords.
- START : 2,5 s de silence (cordes étouffées, mesure du souffle), puis l'écran guide étape par étape et compte les notes reconnues ; le son passe normalement.
- Analyse : pour chaque attaque (la corde y a encore tous ses aigus), souffle retiré et niveau ramené à 0 dB vers 1 kHz ; médiane de toutes les attaques bande par bande ; puis ajustement de la résonance et des pertes du micro. La confiance compare deux profils faits chacun sur la moitié des attaques. L'écran montre la réponse déduite du jeu et le modèle, le pic, la confiance et la zone de bruit (au-dessus, Coilmines ne remonte jamais le son).
- Limite : le jeu mélange le micro et l'attaque (médiator, doigts), inconnue ; précision de 2 à 4 dB sur jeu simulé. « VERY DARK DI » signale une DI plus sombre que tout micro de ce type (entrée non Hi-Z, tonalité baissée ?).

**EARBUD** (le plus précis, 10 s) : une oreillette filaire branchée sur la sortie casque de la carte son, posée à plat sur le micro, cordes étouffées. La bobine de son haut-parleur rayonne un champ que le micro capte comme une corde ; Coilmines joue un balayage 20 Hz – 20 kHz et mesure la vraie réponse du micro dans la guitare (potards, câble, carte son compris).

**KEEP** adopte le profil : le bouton CALIBRATE de l'écran passe du rouge au vert.

## Modèle

- Circuit équivalent de chaque micro : R_dc, inductance L avec pertes par courants de Foucault (R_p), capacité propre, chargé par les potards, l'entrée et le câble.
- Effet d'ouverture (humbucker à deux rangées de pôles, simple bobinage, P-90) calculé corde par corde pour une 7 cordes 26,5" en Drop G♯.
- Pertes par courants de Foucault par construction (humbucker ouvert alnico / céramique, capoté, simple bobinage, Tele, P-90), sources dans `tools/catalog/MODELE_SCIENTIFIQUE_COILMINES.md`.
- Ouverture du humbucker : deux bobines espacées de 18 mm, chacune avec sa propre fenêtre.
- Gain correctif plafonné en douceur (+18 dB), et jamais de remontée au-dessus de la zone de bruit mesurée par le profil.
- Filtre à phase minimale (convolution, latence nulle), recalculé à chaque réglage.
- Catalogue, sources et méthodes de calcul : `tools/catalog/` (`MODELE_SCIENTIFIQUE_COILMINES.md`, `catalogue_src.py`, `modele.py`). `PickupCatalog.h` est généré par `gen_catalog.py`.

## Développement

JUCE 8.0.15, CMake, VST3 Windows et macOS (build GitHub Actions, Release publiée à chaque version). Anti-gel v2 appliqué (rendu logiciel sous Windows, caches reconstruits par le timer, aucun appel à l'hôte depuis le thread audio).

`tools/render` compile le processeur et la fenêtre sous Linux : test du filtre contre le modèle (écart < 0,05 dB), test du profil par écoute sur un jeu simulé passé dans trois micros connus (quatre micros, du humbucker chargé au simple bobinage : réponse retrouvée à 1,6 dB près), captures dans `design/`. `tools/hosttest` charge le VST3 compilé comme un DAW et mesure l'effet de chaque micro sur une DI. La façade « skin rouge » (plaque, sprites, reflets des écrans) et ses repères sont dans `assets/` et `design/skin_red/` ; `Layout.h` reprend `LayoutSkin.h`. Police Orbitron (OFL) pour les graduations et l'écran des presets.

## Historique

- **1.9.11** : CALIBRATE (et CLOSE du calibrage) à la même place sur tous les écrans ; chaque jeu a sa couleur sur la courbe : A rouge, B ambre, C bleu.
- **1.9.10** : dans l'écran de choix, les boutons A / B / C du haut placent aussi le curseur sur la première marque.
- **1.9.9** : le sélecteur Pickup garde la marque parcourue dans l'écran de choix (liste des modèles remise en haut) ; en Pickup 1+2, chaque marque liste ses micros chevalet puis manche, un clic règle l'emplacement correspondant, et la courbe et le bas de l'écran montrent les deux.
- **1.9.8** : le sélecteur Pickup ramène aussi le curseur de l'écran de choix sur la première marque ; en bypass, l'écran de choix des micros et le calibrage s'éteignent aussi (seul BYPASS reste allumé).
- **1.9.7** : ligne d'état sans tremblement : chiffres à chasse fixe et police réduite proprement au lieu d'un écrasement qui variait à chaque valeur ; le texte se met à jour à chaque message.
- **1.9.6** : footswitch BYPASS : l'anneau et l'inscription BYPASS s'allument quand le bypass est engagé (tout le reste s'éteint) et s'éteignent quand Coilmines est actif.
- **1.9.5** : quand un sélecteur de filtre ouvre ou filtre l'écran de choix, le curseur se place toujours sur la première marque (plus sur None).
- **1.9.4** : nouvel identifiant de plugin (code `WgCl`) : Coilmines partageait celui de CompMix, et Reaper comme Octopus n'en montraient qu'un des deux. Après la mise à jour, refaire un scan dans Reaper (Options > Preferences > Plug-ins > VST > Re-scan) ; dans un projet déjà enregistré, Coilmines peut devoir être réinséré.
- **1.9.3** : l'écran de choix ne montre que les micros de la position (chevalet avec Pickup 1, manche avec Pickup 2) et suit le sélecteur ; texte de la pastille des presets et de la ligne d'état plus petit ; CALIBRATE un peu plus bas ; en bypass, tout s'éteint (inscriptions, lettres, jauges, VU-mètres, écran assombri).
- **1.9.2** : Level ou Match, Peak ou Protect : un seul mot allumé selon le mode ; CALIBRATE en haut à droite de l'écran ; inscription BYPASS allumée quand l'effet est actif ; A / B / C : seule la lettre du jeu actif s'allume (plus de trait).
- **1.9.1** : les inscriptions des sélecteurs et des boutons s'allumaient à moitié (seule la zone de la commande était repeinte) : la zone repeinte couvre maintenant les textes.
- **1.9.0** : Pickup 1 = chevalet, Pickup 2 = manche ; presets d'usine retirés (Default + presets utilisateur, avec Delete) ; Level Match et Peak Protect sans lumière, leurs inscriptions s'allument quand le mode est actif, comme celles des sélecteurs ; VU-mètres ambre puis rouges à la saturation ; badge PROFILED retiré, CALIBRATE à sa place, rouge puis vert une fois calibré.
- **1.8.5** : Bare Knuckle en 7 cordes (Aftermath, Juggernaut, Nailbomb, Painkiller, Warpig, Ragnarok) et Painkiller manche ; courbe du micro choisi comparée à la tienne en bas à droite de l'écran de choix ; anciens projets et presets : « None » conservé malgré le catalogue agrandi.
- **1.8.4** : un sélecteur filtre ouvre l'écran de choix des micros, déjà filtré ; ligne d'état réparée (elle s'effaçait aussitôt qu'un réglage marquait le preset modifié) et textes clairs pour les sélecteurs, boutons et filtres.
- **1.8.3** : sélecteurs et footswitches qui pouvaient devenir transparents (opacité héritée de la ligne d'état) corrigés ; écran de choix : tous les micros à l'ouverture, filtres actifs dès qu'on bouge un sélecteur, bouton ALL PICKUPS ; étiquettes complètes en bout de ligne (BRIDGE / NECK, type, 7 STR).
- **1.8.2** : calibrage revérifié par de vrais clics dans l'écran du nouveau skin (CALIBRATE, NECK / BRIDGE, modes, START, NEXT STEP, KEEP, EARBUD, CANCEL, CLOSE) ; profil par le jeu plus fiable : stabilité mesurée sur quatre partages des notes (un bon profil EXPERT n'est plus refusé), micros très amortis acceptés quand l'ajustement est bon, messages adaptés au mode.
- **1.8.1** : retours de l'auto-analyse : halo des footswitches et des boutons façon Octopus, LED sous la lettre du jeu A / B / C, jauges ± depuis le centre, graduations dans le disque (OUTPUT en dB), VU-mètres sans fond peint, filtres qui ne vident plus la liste, liste resynchronisée quand on bouge un filtre, sélecteurs cliquables sur leurs inscriptions et à faire glisser, écran blanc et rouge.
- **1.8.0** : nouvelle façade rouge pailletée (plaque, sprites des potards, sélecteurs, boutons et footswitches, écran des presets, VU-mètres) ; trois jeux A / B / C ; sélecteurs 6 / 7 cordes, simple / humbucker, passif / actif qui filtrent l'écran de choix des micros.
- **1.7.0** : choix du micro cible sur un écran séparé (marques / modèles) à la place du tambour ; bouton CALIBRATE dans l'écran, la touche CAL quitte la façade.
- **1.6.0** : plus de brillance pour les simples bobinages (bosse de présence par type : Strat, Tele, P-90 ; plafond de correction porté à +24 dB vers un simple bobinage).
- **1.5.0** : ouverture sur le preset Default, sans micro cible (la guitare passe brute) ; choix « None (source) » pour chaque emplacement.
- **1.4.0** : MORPH jusqu'à 200 % pour intensifier le caractère du micro cible ; Save / Save as dans le menu des guitares, bouton SAVE AS et KEEP AS.
- **1.3.0** : plus aucune mesure au multimètre (onglet GUITAR retiré) ; nouveau profil EARBUD par balayage dans une oreillette posée sur le micro ; profil par le jeu plus long et recalé sur une vraie DI (pente d'attaque réelle, bornes physiques, alerte « VERY DARK DI »).
- **1.2.0** : guitares enregistrées et nommées (calibrage et profil) ; profil revu (silence mesuré, médiane des attaques, confiance par demi-jeux) ; moteur revu : pertes des micros selon leur construction, ouverture réelle du humbucker, correction plafonnée à +18 dB au lieu de +12 dB (l'écart humbucker / simple bobinage n'est plus écrasé).
- **1.1.0** : la touche CAL fait le profil du micro en écoutant la guitare (QUICK, STANDARD, EXPERT) à la place du balayage ; plus de remontée du souffle au-dessus de la zone de bruit ; MATCH LEVEL coupé dans les presets d'usine (l'écart de sortie entre micros s'entend).
- **1.0.0** : première version. 58 micros, positions NECK / BOTH / BRIDGE, jeux A / B, calibrage par multimètre et par balayage.
