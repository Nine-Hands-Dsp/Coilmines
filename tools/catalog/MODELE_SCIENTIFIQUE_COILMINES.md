# Coilmines — modèle scientifique et données (v1, 16 novembre 2026)

Remplace `02_DSP/MODELE_SCIENTIFIQUE.md` et `03_Catalogue/` des anciens dossiers PickupMorph.
Chaque valeur du catalogue porte sa provenance : `measured` (mesure publiée), `official_spec` (fabricant),
`derived` (calculée à partir de deux valeurs publiées), `estimated` (loi de calage ou hypothèse de construction).
Les sources sont dans `catalogue_coilmines.json` → `meta.sources`.

## 1. Principe

Coilmines remplace le micro **à la même place** dans la guitare de l'utilisateur. La position choisie sur la pédale
suit le sélecteur de la guitare : chevalet → micro cible chevalet, manche → micro cible manche, milieu → les deux
micros cibles en parallèle. On ne déplace jamais un micro (le filtre en peigne de la position sur la corde n'est pas
inversible).

Correction appliquée à la DI :

T(f) = [H_cible(f) · A_cible(f) · g_cible] / [H_source(f) · A_source(f) · g_source]

- H : réponse électrique du micro chargé par la guitare (§2) ;
- A : effet d'ouverture du micro sur la corde (§3) ;
- g : niveau de sortie relatif (§4).

Gain correctif plafonné en douceur à +12 dB (g' = 12·tanh(g/12)) et correction d'ouverture limitée à +6 dB :
on ne remonte pas le bruit là où la DI n'a presque plus d'énergie. Réalisation en phase minimale (biquads),
coefficients recalculés hors du thread audio, fondu de 25 ms entre deux jeux.

## 2. Circuit équivalent d'un micro passif

Force électromotrice e(t) → R_dc en série avec (L ∥ R_p) → capacité propre C_s en parallèle avec la charge
(potards ∥ entrée de la carte son, câble C_c).

H(s) = Z_l / (R_dc + Z_L + Z_l), Z_L = sL·R_p / (sL + R_p), Z_l = 1 / (1/R_l + s(C_s + C_c))

R_p représente les pertes par courants de Foucault (capot, plaque, pôles) : elles abaissent la bosse de
résonance, parfois jusqu'à la supprimer (Lemme). C'est un terme absent des prototypes v0.9/v1.1, qui
surestimaient la bosse de 6 à 9 dB.

**Charge de la Spira T-407** (à confirmer par la mesure) : potards 500k + 500k, entrée Hi-Z de la SSL 18 supposée
1 MΩ → R_l ≈ 200 kΩ ; câble 3 m ≈ 300 pF.

## 3. Ouverture (humbucker contre simple bobinage)

La vitesse de l'onde est constante sur une corde, quelle que soit la case : v = 2 · diapason · f_corde_à_vide.
Spira 26,5" en Drop G♯ : de 70 m/s (G♯ grave) à 419 m/s (corde aiguë).

- Humbucker (deux rangées de pôles à d ≈ 18 mm) : A = cos(π f d / v), premier creux à v / 2d,
  soit 1,94 kHz sur la corde grave et 11,6 kHz sur la plus aiguë.
- Simple bobinage (fenêtre w) : A = sinc(f w / v) ; w estimé à 12 mm (Strat), 14 mm (Tele chevalet), 16 mm (P-90).

Le signal est polyphonique et mono : on applique la moyenne en puissance sur les 7 cordes. Passer d'un humbucker
à un simple bobinage demande d'annuler en partie ces creux, d'où la limite à +6 dB.

## 4. Données manquantes : comment elles sont calculées

| Donnée | Méthode | Incertitude |
|---|---|---|
| Capacité propre C_s des humbuckers | C = 1 / ((2π f)² L) sur deux micros dont on connaît le pic Duncan **et** l'inductance mesurée (JB : 103,5 pF ; '59 : 127,4 pF) → 115 pF | ±20 % |
| Inductance des Seymour Duncan | Le « pic de résonance » publié par Duncan correspond à la résonance propre presque sans charge (vérifié sur JB et '59) : L = 1 / ((2π f_pic)² · 115 pF) | ±20 % |
| Inductance quand seule la DCR est publiée | Loi de calage L = 0,835 · R^0,837 (R en kΩ) sur 11 humbuckers mesurés ; L = 0,266 · R^1,521 sur 7 P-90 | ±12 % (1 σ) humbuckers, ±4 % P-90 |
| Pertes R_p | Hypothèse par construction : humbucker ouvert 450 k, capoté 250 k, Strat 1,5 M, Tele chevalet 350 k, P-90 300 k | ±50 %, à caler par la mesure |
| Niveau de sortie | Passif : e ∝ N ∝ √L, plus un écart selon l'aimant ; DiMarzio : sortie en mV publiée (ancre Super Distortion) ; EMG : tension publiée | ±2 dB |
| EMG | Passe-bas du 2e ordre dont le pic tombe sur la fréquence publiée, Q ≈ 1,1 (estimé), impédance de sortie 10 k : insensible à la charge | Q à valider |
| Fishman Fluence | Pic publié par voix : < 1,2 kHz → bosse de médiums + coupure douce à 6 kHz ; ≥ 1,2 kHz → résonance ; deux pics → bosse grave + résonance haute | formes estimées |

Limite connue : DCR et inductance ne disent rien du magnétisme fin (traction des cordes sur le sustain,
légère non-linéarité). Le potard Magnet de la pédale agit à part, sans prétendre changer l'aimant.

## 5. Ce que la mesure de la Spira remplacera

Le micro source (Spira Villain, céramique, « 12k ») est aujourd'hui **estimé** : L ≈ 6,7 H ±12 %.
Le mode Calibration (balayage par une petite bobine d'excitation posée sur le micro, enregistrement via la SSL 18)
mesurera directement H_source chevalet, manche et milieu ; il fixera aussi R_p et la charge réelle.
Minimum utile : DCR de chaque micro au multimètre et valeur des potards.

## 6. Fichiers

- `catalogue_coilmines.json` / `.csv` : 58 micros + les deux sources Spira, valeurs, provenance, incertitudes, sources.
- `modele.py` + `catalogue_src.py` : calcul reproductible (`python3 modele.py out`).
- `reponses_chevalet.png`, `transferts.png`, `ouverture.png` : courbes de contrôle.
