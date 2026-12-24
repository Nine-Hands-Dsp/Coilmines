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

Gain correctif plafonné en douceur à +18 dB (g' = 18·tanh(g/18)) et correction d'ouverture limitée à +10 dB (v1.2 ;
+12 et +6 dB auparavant, ce qui écrasait l'écart entre humbucker et simple bobinage au-dessus de 3 kHz). Quand un profil
existe, aucune remontée au-dessus du plafond de bruit mesuré (§5). Réalisation en phase minimale (biquads),
coefficients recalculés hors du thread audio, fondu de 25 ms entre deux jeux.

## 2. Circuit équivalent d'un micro passif

Force électromotrice e(t) → R_dc en série avec (L ∥ R_p) → capacité propre C_s en parallèle avec la charge
(potards ∥ entrée de la carte son, câble C_c).

H(s) = Z_l / (R_dc + Z_L + Z_l), Z_L = sL·R_p / (sL + R_p), Z_l = 1 / (1/R_l + s(C_s + C_c))

R_p représente les pertes par courants de Foucault (capot, plaque, pôles) : elles abaissent la bosse de
résonance, parfois jusqu'à la supprimer (Lemme). C'est un terme absent des prototypes v0.9/v1.1, qui
surestimaient la bosse de 6 à 9 dB.

Valeurs v1.2 (par construction) et sources :
- humbucker ouvert alnico 700 kΩ : M. Sulzer (Music Electronics Forum, « A new model: the impedance of a humbucker
  compared to measurements ») ajuste 875 kΩ en parallèle sur un humbucker de 4,5 H mesuré ;
- humbucker ouvert céramique 550 kΩ : pôles et barre d'acier, plus de pertes que l'alnico (conductivité) ;
- humbucker capoté (maillechort) 300 kΩ : plage 150-470 kΩ des modèles SPICE de micros capotés (ltspiceusers.ch) ;
- Strat alnico 1,5 MΩ : contrôlé sur les mesures de S. Lawing (Q à vide 5,9 ; 2,5 avec un potard de 250 kΩ ; 1,6 avec
  volume et tonalité 250 kΩ) : avec la capacité du câble, le modèle redonne ces Q ;
- Tele chevalet (plaque d'acier) 400 kΩ, Tele manche capoté 300 kΩ, P-90 400 kΩ, Wide Range capoté 300 kΩ.
Lemme : hauteur du pic de 0 à 12 dB selon le micro et la charge ; au-dessus, pente jusqu'à 18 dB/oct quand les
courants de Foucault dominent.

**Charge de la Spira T-407** (à confirmer par la mesure) : potards 500k + 500k, entrée Hi-Z de la l'interface audio supposée
1 MΩ → R_l ≈ 200 kΩ ; câble 3 m ≈ 300 pF.

Brillance des simples bobinages (v1.6, choix de voicing assumé, hors modèle électrique) : bosse de présence par
type de micro cible (Strat +4 dB à 5,5 kHz, Tele chevalet +3,5 dB à 4,5 kHz, Tele manche +3 dB à 5,5 kHz, P-90 +1,5 dB
à 4 kHz, Q 0,6), et plafond doux porté à +24 dB vers un simple bobinage depuis un humbucker.

## 3. Ouverture (humbucker contre simple bobinage)

La vitesse de l'onde est constante sur une corde, quelle que soit la case : v = 2 · diapason · f_corde_à_vide.
Spira 26,5" en Drop G♯ : de 70 m/s (G♯ grave) à 419 m/s (corde aiguë).

- Humbucker (deux rangées de pôles à d ≈ 18 mm, chaque bobine avec sa propre fenêtre de 12 mm) :
  A = cos(π f d / v) · sinc(f w / v), premier creux à v / 2d, soit 1,94 kHz sur la corde grave et 11,6 kHz sur la
  plus aiguë (Lemme : creux de la corde de mi grave vers 3 kHz sur un humbucker standard en accordage E). La fenêtre
  propre de chaque bobine (ajoutée en v1.2) rend le passage humbucker → simple bobinage plus marqué, comme en vrai.
- Simple bobinage (fenêtre w) : A = sinc(f w / v) ; w estimé à 12 mm (Strat), 14 mm (Tele chevalet), 16 mm (P-90).

Le signal est polyphonique et mono : on applique la moyenne en puissance sur les 7 cordes. Passer d'un humbucker
à un simple bobinage demande d'annuler en partie ces creux, d'où la limite à +6 dB.

## 4. Données manquantes : comment elles sont calculées

| Donnée | Méthode | Incertitude |
|---|---|---|
| Capacité propre C_s des humbuckers | C = 1 / ((2π f)² L) sur deux micros dont on connaît le pic Duncan **et** l'inductance mesurée (JB : 103,5 pF ; '59 : 127,4 pF) → 115 pF | ±20 % |
| Inductance | Le « pic de résonance » publié par Duncan correspond à la résonance propre presque sans charge (vérifié sur JB et '59) : L = 1 / ((2π f_pic)² · 115 pF) | ±20 % |
| Inductance quand seule la DCR est publiée | Loi de calage L = 0,835 · R^0,837 (R en kΩ) sur 11 humbuckers mesurés ; L = 0,266 · R^1,521 sur 7 P-90 | ±12 % (1 σ) humbuckers, ±4 % P-90 |
| Pertes R_p | Hypothèse par construction : humbucker ouvert 450 k, capoté 250 k, Strat 1,5 M, Tele chevalet 350 k, P-90 300 k | ±50 %, à caler par la mesure |
| Niveau de sortie | Passif : e ∝ N ∝ √L, plus un écart selon l'aimant ; : sortie en mV publiée (ancre Super Distortion) ; : tension publiée | ±2 dB |
| | Passe-bas du 2e ordre dont le pic tombe sur la fréquence publiée, Q ≈ 1,1 (estimé), impédance de sortie 10 k : insensible à la charge | Q à valider |
| Fishman Fluence | Pic publié par voix : < 1,2 kHz → bosse de médiums + coupure douce à 6 kHz ; ≥ 1,2 kHz → résonance ; deux pics → bosse grave + résonance haute | formes estimées |

Limite connue : DCR et inductance ne disent rien du magnétisme fin (traction des cordes sur le sustain,
légère non-linéarité). Le potard Magnet de la pédale agit à part, sans prétendre changer l'aimant.

## 5. Profil du micro d'origine par écoute (touche CAL)

Le micro source (Spira Villain, céramique, « 12k ») est **estimé** (L ≈ 6,7 H ±12 %) tant qu'il n'est pas profilé.
Le profil écoute la guitare : 2,5 s de silence (souffle de la chaîne, bande par bande), puis les attaques des notes et
accords. À l'attaque, un micro (sensible à la vitesse de la corde) voit des harmoniques en 1/n (-6 dB/oct) ; après
retrait du souffle, chaque attaque est ramenée à 0 dB entre 500 Hz et 1,5 kHz, et la médiane bande par bande (1/6
d'octave) donne un spectre robuste. On y ajuste la résonance LC, les pertes R_p, la pente du jeu et un gain ; la
confiance compare les ajustements faits sur les attaques paires et impaires.
Vérification sur jeu simulé (cordes pincées, positions d'attaque variables, accords) passé dans quatre micros connus
(pics de 1,7 à 4,5 kHz, du humbucker chargé au simple bobinage) : réponse retrouvée à 1,6 dB près au pire, pic à ±14 %.
v1.3 : essai sur une vraie DI de la Spira (93 s, 107 attaques). L'attaque réelle au médiator descend vers -9 à -11 dB/oct
(et non -6 : relâchement progressif du médiator), et la DI est bien plus sombre que tout humbucker de 12 kΩ chargé par
500 k / 1 M / 3 m (aucune bosse, chute dès 1 kHz) : soit la charge réelle est plus lourde (entrée non Hi-Z, tonalité),
soit le micro est très inductif. Le jeu seul ne peut pas séparer le micro de l'attaque (inconnue) : sur jeu simulé avec un
médiator réaliste, la réponse n'est retrouvée qu'à 2 à 4 dB près. D'où le profil EARBUD : une oreillette filaire posée
sur le micro rayonne un champ (bobine du haut-parleur, courant quasi constant) que le micro capte comme une corde ;
balayage sinus exponentiel 20 Hz - 20 kHz, déconvolution, division par f, ajustement de L, C et R_p : vérifié par
simulation (6,11 H pour 6,1 H, 424 pF pour 425 pF, 381 kΩ pour 380 kΩ).
Aucune mesure au multimètre n'est demandée (DCR 12 kΩ et charge 500 k / 1 M / 3 m par défaut ; le profil absorbe
leurs écarts). Les profils sont enregistrés par guitare
(`Nine Hands DSP/Coilmines/Guitars/<nom>.coilguitar`).

## 6. Fichiers

- `catalogue_coilmines.json` / `.csv` : 58 micros + les deux sources Spira, valeurs, provenance, incertitudes, sources.
- `modele.py` + `catalogue_src.py` : calcul reproductible (`python3 modele.py out`).
- `reponses_chevalet.png`, `transferts.png`, `ouverture.png` : courbes de contrôle.

## 7. Moteur 2.0 (24 décembre 2026)

**Pertes à deux étages.** Z = R + s·L·[(1−k)/(1+s/w_c) + k/(1+s/w_e)]. L'inductance d'un micro baisse avec la fréquence ;
une seule résistance R_p ne peut pas donner à la fois la bonne fréquence et la bonne hauteur du pic en charge. Constantes
ajustées sur cinq doubles et deux simples mesurés à vide et chargés (200 kΩ, 470 pF) : doubles k 0,261, w_e 12 219 rad/s,
w_c 140 064 rad/s ; simples k 0,262, w_e 60 623 rad/s. Pic chargé retrouvé à 2 % près en fréquence et à 1 dB près en niveau.

**Micros actifs à préampli différentiel.** Deux bobines (4,18 kΩ), entrées à travers 22 nF et 30 kΩ / 68 kΩ. La fréquence
publiée fixe l'inductance (2,4 H pour 1,63 kHz). Le modèle donne un plateau large centré vers 650 Hz, −3 dB vers 150 Hz et
3,5 kHz : conforme à la bosse douce relevée vers 630-640 Hz. L'ancien passe-bas résonant tombait 10 dB trop bas à 5 kHz.

**Aimant et hauteur.** Flux = F(distance), F(y) = (y+Leq)/∛(req²+(y+Leq)²) − y/∛(req²+y²), constantes mesurées
(simple 12,98 / 2,77 mm, double 9,86 / 1,34 mm, double à lames 13,11 / 1,88 mm). Le signal est intégré (mouvement de la
corde), la courbe du micro d'origine inversée, celle du micro cible appliquée, puis l'écart est redérivé et repasse par la
bobine. Échelle : 0,5 mm au-dessus du micro pour le jeu fort d'une DI réelle.

**Garde-souffle.** Puissance au-dessus de 4 kHz comparée au minimum des 6 dernières secondes ; la remontée d'aigus se retire
entre 10 et 3 dB au-dessus du souffle. Mesuré : −8 dB de souffle au repos, aucun effet en jeu.
