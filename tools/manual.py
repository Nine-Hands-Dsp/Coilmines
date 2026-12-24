# Notice Coilmines (NINE HANDS | DSP), francais uniquement, couverture noire « minimale » (gabarit commun a toutes les notices).
# Usage : python3 tools/manual.py <dossier des captures (capture_facade.png, capture_cal_*.png)> docs/Coilmines_Notice_FR_v<version>.pdf
import os, sys, json, shutil, subprocess
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, NextPageTemplate, Frame, Paragraph, Spacer, Image as RLImage,
                                Table, TableStyle, PageBreak, KeepTogether)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS = sys.argv[1]
OUT = sys.argv[2]
VERSION = "2.0.0"
TMP = os.path.join(os.path.dirname(os.path.abspath(OUT)), "_notice_tmp"); os.makedirs(TMP, exist_ok=True)
ASSETS = os.path.join(ROOT, "tools", "manual_assets")
FONTS = os.path.join(ASSETS, "fonts")
for n, f in (("Pop", "Poppins-Regular"), ("PopL", "Poppins-Light"), ("PopM", "Poppins-Medium"), ("PopB", "Poppins-Bold"),
             ("Title", "BarlowCondensed-ExtraBold")):
    pdfmetrics.registerFont(TTFont(n, os.path.join(FONTS, f + ".ttf")))

ACC = colors.HexColor("#C8261E"); ACC_L = colors.HexColor("#F0857C")       # rouge pailletee de la facade
DARK = colors.HexColor("#1C1A20"); GREY = colors.HexColor("#5F5A68"); LIGHT = colors.HexColor("#F6EEE8")
LOGO_PNG = os.path.join(ASSETS, "nine_hands_logo_blanc.png")

# catalogue chiffre (meme source que PickupCatalog.h)
CAT = os.path.join(ROOT, "tools", "catalog")
subprocess.run([sys.executable, os.path.join(CAT, "modele.py"), os.path.join(TMP, "cat")], check=True, stdout=subprocess.DEVNULL)
catalogue = json.load(open(os.path.join(TMP, "cat", "catalogue_coilmines.json")))["pickups"]

# ---------------------------------------------------------------- illustrations (rendus reels du plugin)
def shot(name): return Image.open(os.path.join(SHOTS, name)).convert("RGB")
src = shot("capture_facade.png")
k = src.height / 900.0                                         # repere du plugin : 1175 x 900 unites
marks = [(1, 372, 631), (2, 216, 92), (3, 590, 92), (4, 216, 250), (5, 742, 136), (6, 121, 62), (7, 1053, 62), (8, 172, 380),
         (9, 1003, 380), (10, 148, 486), (11, 342, 486), (12, 536, 486), (13, 729, 486), (14, 923, 486), (15, 214, 760),
         (16, 262, 746), (17, 409, 746), (18, 556, 746), (19, 703, 746), (20, 850, 746), (21, 960, 760)]
ann = src.copy(); dr = ImageDraw.Draw(ann)
fnt = ImageFont.truetype(os.path.join(FONTS, "Poppins-Bold.ttf"), int(15 * k))
for n, x, y in marks:
    cx, cy, r = x * k, y * k, 13 * k
    dr.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 255, 255), outline=(205, 140, 92), width=int(2.5 * k))
    dr.text((cx, cy + 1), str(n), font=fnt, fill=(28, 26, 32), anchor="mm")
ann.save(os.path.join(TMP, "annotated.png"))
def crop_u(im, box): kk = im.height / 900.0; return im.crop(tuple(int(v * kk) for v in box))
SCR = (200, 64, 975, 394)
crop_u(shot("capture_cal_earbud.png"), SCR).save(os.path.join(TMP, "cal_earbud.png"))
crop_u(shot("capture_cal_sweep.png"), SCR).save(os.path.join(TMP, "cal_sweep.png"))
crop_u(shot("capture_cal_profile.png"), SCR).save(os.path.join(TMP, "cal_profile.png"))
crop_u(shot("capture_cal_listening.png"), SCR).save(os.path.join(TMP, "cal_listening.png"))
crop_u(shot("capture_cal_result.png"), SCR).save(os.path.join(TMP, "cal_result.png"))
crop_u(shot("capture_picker.png"), SCR).save(os.path.join(TMP, "picker.png"))
crop_u(shot("capture_fluence_both.png"), (95, 60, 1080, 420)).save(os.path.join(TMP, "both.png"))

# couverture : pedale detouree avec le canal alpha de la plaque (boitier + jacks), reflet au sol, halo rouge tres doux
bg_a = Image.open(os.path.join(ROOT, "assets", "plate.png")).split()[3].resize(src.size, Image.LANCZOS)
cut = Image.new("RGBA", src.size, (0, 0, 0, 0)); cut.paste(src, (0, 0), bg_a)
cut = cut.crop(cut.getbbox()); cw, ch = cut.size
pad = int(cw * 0.16)
canvas = Image.new("RGBA", (cw + 2 * pad, int(ch * 1.30) + pad), (0, 0, 0, 255))
yy, xx = np.mgrid[0:canvas.height, 0:canvas.width].astype(np.float64)
gcx, gcy = canvas.width / 2, pad + ch * 0.45
glow = np.exp(-(((xx - gcx) / (cw * 0.62)) ** 2 + ((yy - gcy) / (ch * 0.48)) ** 2)) * 30
edge = np.clip(np.minimum.reduce([xx, canvas.width - 1 - xx, yy, canvas.height - 1 - yy]) / (pad * 0.9), 0, 1)
glow *= edge ** 2
halo = np.dstack([glow * 0.95, glow * 0.22, glow * 0.18, np.full_like(glow, 255)]).astype(np.uint8)
canvas = Image.alpha_composite(canvas, Image.fromarray(halo, "RGBA"))
refl = cut.transpose(Image.FLIP_TOP_BOTTOM); ra = np.array(refl).astype(np.float64)
fade = np.clip(1 - np.arange(refl.height) / (refl.height * 0.22), 0, 1) ** 1.6 * 0.22
ra[..., 3] *= fade[:, None]
canvas.alpha_composite(Image.fromarray(ra.astype(np.uint8), "RGBA"), (pad, pad + ch + 6))
canvas.alpha_composite(cut, (pad, pad))
canvas = canvas.crop((0, 0, canvas.width, pad + int(ch * 1.20)))
cover = os.path.join(TMP, "cover.png"); canvas.convert("RGB").save(cover)

def img(name, width):
    path = os.path.join(TMP, name); im = Image.open(path); return RLImage(path, width=width, height=width * im.height / im.width)

st = {
    "h1": ParagraphStyle("h1", fontName="PopB", fontSize=20, leading=24, textColor=ACC, spaceAfter=8, spaceBefore=4, keepWithNext=1),
    "h2": ParagraphStyle("h2", fontName="PopM", fontSize=13, leading=17, textColor=DARK, spaceAfter=4, spaceBefore=10, keepWithNext=1),
    "p": ParagraphStyle("p", fontName="Pop", fontSize=9.6, leading=14, textColor=DARK, spaceAfter=5),
    "tip": ParagraphStyle("tip", fontName="Pop", fontSize=9.0, leading=12.4, textColor=DARK, spaceAfter=3),
    "small": ParagraphStyle("small", fontName="Pop", fontSize=8.2, leading=11.5, textColor=GREY),
    "cell": ParagraphStyle("cell", fontName="Pop", fontSize=8.4, leading=11, textColor=DARK),
    "cellb": ParagraphStyle("cellb", fontName="PopM", fontSize=8.4, leading=11, textColor=DARK),
    "cells": ParagraphStyle("cells", fontName="Pop", fontSize=7.4, leading=9.4, textColor=DARK),
    "cellbs": ParagraphStyle("cellbs", fontName="PopM", fontSize=7.4, leading=9.4, textColor=DARK),
}
def P(t, s="p"): return Paragraph(t, st[s])
def bullets(items, s="p"): return [P("&bull;&nbsp;&nbsp;" + i, s) for i in items]
def table(rows, widths, header=True, small=False):
    data = [[P(c, ("cellbs" if small else "cellb") if (header and r == 0) else ("cells" if small else "cell")) for c in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.3, colors.HexColor("#E6D8CC")),
             ("TOPPADDING", (0, 0), (-1, -1), 2 if small else 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 2 if small else 3)]
    if header: style += [("BACKGROUND", (0, 0), (-1, 0), LIGHT), ("LINEBELOW", (0, 0), (-1, 0), 0.8, ACC)]
    t.setStyle(TableStyle(style)); return t

# ---------------------------------------------------------------- contenu (identique aux presets de PluginProcessor.cpp)
NAMES = {p["id"]: p["brand"] + " " + p["model"] for p in catalogue}
NAMES["NONE"] = "None (source)"
FACTORY = [
    ("Default", "NONE", "NONE", "NONE", "NONE", "Aucun micro cible : la guitare passe brute. Coilmines s'ouvre sur ce preset."),
    ("Nazgul 7 Metal", "PM-022", "PM-023", "PM-058", "PM-021", "Le duo métal moderne de Seymour Duncan pour 7 cordes ; jeu B : JB 7 au chevalet."),
    ("JB / Jazz", "PM-016", "PM-017", "PM-019", "PM-018", "Le classique rock et hard rock ; jeu B plus saturé (Distortion) avec un '59 au manche."),
    ("Vintage PAF", "PM-002", "PM-001", "PM-056", "PM-055", "Humbuckers Gibson : 498T / 490R, puis '57 Classic et Burstbucker Pro."),
    ("EMG 81 / 85", "PM-033", "PM-034", "PM-035", "PM-034", "Les actifs métal : compression naturelle, aigus serrés."),
    ("EMG 7 Strings", "PM-036", "PM-038", "PM-037", "PM-038", "EMG 81-7, 85-7 et 707 pour 7 cordes."),
    ("Fluence Modern 7", "PM-041", "PM-042", "PM-039", "PM-040", "Fishman Fluence Modern 7 cordes, céramique au chevalet ; VOICE 1 à 3."),
    ("Fluence Classic", "PM-044", "PM-043", "PM-045", "PM-043", "Fluence Classic Humbucker (voix 2 au départ), jeu B : Tim Henson."),
    ("Bare Knuckle Heavy", "PM-046", "PM-047", "PM-050", "PM-051", "Aftermath puis Nailbomb : attaque, grave serré."),
    ("BKP Juggernaut", "PM-048", "PM-049", "PM-052", "PM-051", "Juggernaut, puis Painkiller au chevalet."),
    ("DiMarzio Classic", "PM-026", "PM-027", "PM-029", "PM-030", "Super Distortion / PAF 36th, puis Tone Zone / Air Norton."),
    ("DiMarzio Modern", "PM-031", "PM-032", "PM-029", "PM-028", "D Activator / LiquiFire, puis Tone Zone / Evolution."),
    ("Strat Vintage", "PM-008", "PM-006", "PM-011", "PM-009", "Simples bobinages Fender Pure Vintage '59, puis Tex-Mex."),
    ("Tele", "PM-013", "PM-012", "PM-015", "PM-014", "Pure Vintage '64, puis Shaw Hot 50's."),
    ("P-90 & Wide Range", "PM-005", "PM-004", "PM-057", "PM-004", "Gibson P-90 ; jeu B : Fender CuNiFe Wide Range au chevalet."),
]

W = A4[0] - 36 * mm
def story():
    f = [NextPageTemplate("p"), Spacer(1, 1), PageBreak()]
    f.append(P("1. Présentation", "h1"))
    f.append(P("<b>Coilmines</b> change le micro de votre guitare sans la démonter. Le plugin part de la DI, retire la signature électrique du micro d'origine et applique celle d'un des <b>68 micros</b> de son catalogue : Seymour Duncan, DiMarzio, EMG, Fishman Fluence, Bare Knuckle, Gibson et Fender, versions 7 cordes comprises."))
    f.append(P("Le nouveau micro prend <b>la place exacte</b> de celui qui joue : chevalet, manche, ou les deux en position milieu. Coilmines ne déplace pas un micro sur la corde (cet effet de position n'est pas réversible) ; il remplace le micro, comme si vous l'aviez monté dans votre guitare."))
    f.append(P("Chaque micro est décrit par ses valeurs physiques : résistance, inductance, capacité, pertes dans le métal, type d'aimant, et pour les actifs leur fréquence de résonance. Les valeurs publiées ou mesurées ont été rassemblées avec leurs sources ; celles qui manquaient ont été <b>calculées</b> (voir la section 10). Le micro d'origine de la guitare (Spira T-407, Villain céramique) est <b>estimé</b>, jusqu'à ce que le profil (bouton <b>CALIBRATE</b> de l'écran) l'écoute."))
    f.append(P("2. Installation", "h1"))
    for h, x in [("Windows", "Copiez <i>Coilmines.vst3</i> dans <i>C:\\Program Files\\Common Files\\VST3</i>."),
                 ("macOS", "Copiez <i>Coilmines.vst3</i> dans <i>~/Library/Audio/Plug-Ins/VST3</i>, puis une seule fois dans le Terminal : <i>xattr -cr ~/Library/Audio/Plug-Ins/VST3/Coilmines.vst3</i> (retire la quarantaine du téléchargement)."),
                 ("Reaper", "Options &gt; Preferences &gt; Plug-ins &gt; VST &gt; <b>Re-scan</b>. Le plugin s'appelle <b>Coilmines (Nine Hands DSP)</b>. Placez-le <b>en premier</b> sur la piste guitare : avant les pédales, Ampire et Impulse.")]:
        f.append(P(h, "h2")); f.append(P(x))
    f.append(P("Premiers pas", "h2"))
    f += bullets(["Mettez le sélecteur <b>Pickup 1 / 1+2 / Pickup 2</b> comme le sélecteur de la guitare (Pickup 1 = micro chevalet, Pickup 2 = micro manche).",
                  "Cliquez sur le nom du micro cible et choisissez trois micros dans les jeux A, B et C, puis passez de l'un à l'autre avec le footswitch <b>A / B / C</b> ; enregistrez le résultat en preset utilisateur.",
                  "Bouton <b>CALIBRATE</b>, dans l'écran : faites le profil de chaque micro en jouant (section 7)."])
    f.append(PageBreak())
    f.append(P("3. Vue d'ensemble", "h1"))
    f.append(img("annotated.png", W * 0.78))
    rows = [["N°", "Commande", "Rôle"],
            ["1", "Écran des presets", "preset en cours, flèches précédent / suivant, clic = menu ; valeurs en direct pendant un réglage"],
            ["2", "SOURCE", "micro d'origine de la guitare et sa position"],
            ["3", "TARGET", "micro cible du jeu actif ; clic : écran de choix, marques à gauche, modèles à droite"],
            ["4", "Courbe", "correction du jeu actif (trait plein) et des deux autres jeux (tirets, points), chaque jeu dans sa couleur : A rouge, B ambre, C bleu"],
            ["5", "CALIBRATE", "ouvre le calibrage (CLOSE pour revenir à la courbe) ; rouge tant que le micro n'est pas calibré, vert une fois le profil gardé"],
            ["6", "VU-mètre gauche", "niveau de la DI (entrée) ; ambre près de 0 dBFS, rouge à la saturation"], ["7", "VU-mètre droit", "niveau de sortie, mêmes couleurs"],
            ["8", "Level / Match", "Level allumé (départ) : écart réel de sortie conservé ; Match allumé : niveau perçu égalisé entre micros"],
            ["9", "Peak / Protect", "Protect allumé : limite douce à −1 dBFS ; Peak allumé : pas de limite"],
            ["10", "MORPH", "0 à 200 % : du micro d'origine (0) au micro cible (100 %, potard au centre), puis caractère intensifié"],
            ["11", "MAGNET", "−100 à +100 % : micro plus loin / plus près des cordes (jauge à partir du centre, comme BODY, CHIME et OUTPUT)"], ["12", "BODY", "−6 à +6 dB autour de 160 Hz"],
            ["13", "CHIME", "−6 à +6 dB au-dessus de 4,2 kHz"], ["14", "OUTPUT", "−12 à +12 dB"],
            ["15", "Footswitch BYPASS", "effet / bypass : en bypass, l'anneau et l'inscription BYPASS s'allument et toutes les autres lumières s'éteignent (inscriptions, jauges, VU-mètres), l'écran s'assombrit ; Coilmines actif, BYPASS est éteint"],
            ["16", "6 Strings / 7 Strings", "filtre de la liste des micros : versions 6 ou 7 cordes"],
            ["17", "Single Coil / Humbucker", "filtre : simples bobinages (Strat, Tele, P-90) ou humbuckers"],
            ["18", "Pickup 1 / 1+2 / Pickup 2", "position du sélecteur de la guitare : chevalet, les deux, manche"],
            ["19", "Passive / Active", "filtre : micros passifs ou actifs (EMG, Fishman)"],
            ["20", "Voice 1 / 2 / 3", "voix des Fishman Fluence (sans effet sur les autres micros : la pastille le rappelle)"],
            ["21", "Footswitch A / B / C", "jeu A, B ou C de micros cibles, chaque appui passe au suivant ; seule la lettre du jeu actif s'allume, l'anneau s'allume un instant à chaque changement"]]
    f.append(Spacer(1, 3 * mm)); f.append(table(rows, [10 * mm, 36 * mm, W - 46 * mm], small=True))
    f.append(PageBreak())
    f.append(P("4. Le principe", "h1"))
    f.append(P("Un micro passif est une bobine : une résistance (DCR), une inductance (L) qui fixe surtout la hauteur de sa résonance, une petite capacité propre, et des <b>pertes dans le métal</b> (capot, plaque, pôles) qui arrondissent cette résonance. Il est chargé par les potards, l'entrée de la carte son et le câble. Le tout forme un filtre qui donne au micro son caractère : bosse de présence, chute des aigus."))
    f.append(P("Coilmines calcule ce filtre pour le micro d'origine et pour le micro cible, dans <b>votre</b> guitare (mêmes potards, même câble, même entrée), retire le premier et applique le second. Il ajoute l'<b>ouverture</b> du micro : un humbucker additionne deux rangées de pôles espacées d'environ 18 mm, ce qui creuse les aigus d'une façon qui dépend de la corde (vers 1,9 kHz sur la corde grave en Drop G♯, vers 11,6 kHz sur la plus aiguë). Un simple bobinage ou un P-90 n'a pas ce creux : c'est une grande partie de leur brillance."))
    f += bullets(["<b>Brillance des simples bobinages</b> : le cristal d'une Strat, d'une Tele ou d'un P-90 tient aussi à ce que le circuit électrique ne décrit pas (aimant alnico sans acier, attaque plus franche). Coilmines l'ajoute en bosse de présence propre au type de micro : Strat +4 dB vers 5,5 kHz, Tele chevalet +3,5 dB vers 4,5 kHz, Tele manche +3 dB vers 5,5 kHz, P-90 +1,5 dB vers 4 kHz.",
                  "Le gain de correction est plafonné en douceur à +18 dB (+24 dB vers un simple bobinage) ; avec un profil, rien n'est remonté au-dessus de la fréquence où la DI n'a plus que du souffle.",
                  "Les micros actifs (EMG, Fishman) ont leur préampli : leur réponse ne dépend plus de la charge. Grave resserré, plateau de médiums large, aigus en pente douce : c'est ce qui garde les palm mutes nets sous forte saturation.",
                  "<b>Position 1+2</b> : les deux micros d'origine en parallèle sont remplacés par les deux micros cibles en parallèle, comme le fait le sélecteur.",
                  "Ce que le modèle ne change pas : la place du micro sur la corde, le bois, et la traction de l'aimant sur la corde."], "tip")
    f.append(P("5. Choisir les micros", "h1"))
    f.append(img("both.png", W * 0.86))
    f.append(P("Sélecteur sur 1+2 avec deux Fishman Fluence au jeu B : la courbe montre la correction du jeu actif et celles des deux autres jeux.", "small"))
    f += bullets(["<b>Trois jeux</b> : les jeux A, B et C ont chacun un micro chevalet et un micro manche. Le footswitch <b>A / B / C</b> passe de l'un à l'autre (en MIDI aussi) : choisissez trois micros, écoutez-les en basculant, et gardez celui que vous préférez en laissant le footswitch dessus. Au départ (Default), les trois jeux sont vides (None : guitare brute).",
                  "<b>Clic sur le nom de la cible</b> : l'écran de choix s'ouvre (image ci-dessous).",
                  "<b>Filtres</b> : les sélecteurs <b>6 / 7 Strings</b>, <b>Single Coil / Humbucker</b> et <b>Passive / Active</b> ne changent pas le son : ils filtrent la liste de l'écran de choix (rappel du filtre en haut à droite de la liste). Bouger l'un de ces sélecteurs ouvre l'écran de choix des micros, déjà filtré, et la pastille affiche le filtre (ex. <i>FILTER · 6 STRINGS</i>) ; le bouton <b>ALL PICKUPS</b> de l'écran de choix les coupe et montre tous les micros (c'est l'état à l'ouverture). Un filtre qui viderait la liste est ignoré et s'affiche en rouge (ex. <i>ANY STRINGS</i> : il n'existe pas de simple bobinage 7 cordes).",
                  "<b>Clic droit sur la façade</b> : les six emplacements (Set A / B / C, bridge / neck), micros rangés par marque, avec <b>None</b> en tête.",
                  "<b>Default</b> : Coilmines s'ouvre sans micro cible, la guitare passe brute (écran : <i>NO TARGET (SOURCE)</i>). Choisissez ensuite un micro ou un preset.",
                  "Le suffixe <b>(B)</b> ou <b>(N)</b> indique pour quelle position le micro a été conçu ; vous pouvez le mettre ailleurs.",
                  "<b>Voice 1 / 2 / 3</b> : les Fishman Fluence ont deux ou trois voix (pics publiés par Fishman) ; le sélecteur est sans effet sur les autres micros."])
    f.append(Table([[[P("<b>Écran de choix du micro</b>"), P("En haut : le jeu <b>A</b>, <b>B</b> ou <b>C</b> (il devient le jeu actif, pour entendre ce que vous choisissez) et l'emplacement <b>NECK</b> ou <b>BRIDGE</b> ; il s'ouvre sur le micro de la position en cours (chevalet en BOTH) du jeu actif."),
                       P("À gauche les <b>marques</b> avec leur nombre de modèles, et <b>None (source, raw)</b>, qui laisse le micro d'origine à sa place ; seuls les micros de l'emplacement édité sont listés (chevalet pour Pickup 1, manche pour Pickup 2 ; l'écran suit le sélecteur Pickup) et qui passent les trois filtres de la façade. Quand un sélecteur de filtre ouvre l'écran, ou quand on choisit A, B ou C en haut, le curseur se place sur la première marque ; quand le sélecteur Pickup change d'emplacement, l'écran reste sur la marque parcourue et la liste des modèles revient en haut. En <b>Pickup 1+2</b>, chaque marque liste ses micros chevalet puis manche : un clic sur un modèle règle l'emplacement correspondant, la courbe montre les deux (chevalet en rouge, manche en blanc) et le bas de l'écran les deux choix. En bypass, l'écran s'éteint lui aussi. À droite les <b>modèles</b> de la marque, avec en bout de ligne la position pour laquelle il est conçu (<b>BRIDGE</b>, <b>NECK</b>, <b>MIDDLE</b>), son type (<b>HB</b>, <b>SC</b>, <b>TELE</b>, <b>P-90</b>, <b>WR</b>, <b>EMG</b>, <b>FLUENCE</b>) et <b>7 STR</b> pour les versions 7 cordes ; molette pour faire défiler."),
                       P("Un clic sur un modèle le fait entendre aussitôt ; en bas à droite, sa courbe (trait rouge) se compare à celle de ton micro (tirets), montés dans ta guitare ; la ligne du bas donne sa fiche (type, position, résistance, inductance). <b>SELECT</b> (ou double-clic) valide, <b>CANCEL</b> remet les micros d'avant. <b>CALIBRATE</b> ouvre le calibrage.")],
                      img("picker.png", 84 * mm)]], colWidths=[W - 88 * mm, 88 * mm], style=[("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
    f.append(PageBreak())
    f.append(P("6. Réglages", "h1"))
    for h, x in [("MORPH", "Fondu enchaîné entre la DI d'origine (0 %) et le micro cible (100 %, potard au centre, réglage d'usine). À 50 %, la moitié du chemin en dB : un micro « entre les deux ». Au-delà de 100 %, le <b>caractère du micro cible est intensifié</b> : l'écart avec votre micro est multiplié (jusqu'à deux fois à 200 %), courbe et niveau, pour entendre nettement ce qui distingue un micro d'un autre. La remontée reste plafonnée en douceur à +30 dB et jamais au-dessus de la zone de bruit mesurée par le profil."),
                 ("MAGNET", "Hauteur du micro sous les cordes. Vers la droite : il se rapproche (de 3 à 1,8 mm), jusqu'à +6 dB, et les notes graves jouées fort s'épaississent ; les aigus restent propres. Vers la gauche : il s'éloigne (5 mm), jusqu'à −6 dB, son plus doux et plus dynamique."),
                 ("BODY / CHIME", "Corrections douces : BODY sur le grave (plateau sous 160 Hz), CHIME sur la brillance (plateau au-dessus de 4,2 kHz), ± 6 dB."),
                 ("OUTPUT", "Niveau final, ± 12 dB."),
                 ("LEVEL / MATCH", "Level allumé (au départ) : vous entendez l'écart réel de sortie entre les micros (un EMG 81 sort environ 6 dB plus fort, une Strat 5 dB plus faible), qui change l'attaque de l'ampli : c'est la différence qui s'entend le plus dans un son saturé. Match allumé : Coilmines égalise le niveau perçu, pour comparer les timbres seuls."),
                 ("PEAK / PROTECT", "Protect allumé : limite douce à −1 dBFS, pour que les gros micros ne saturent pas le plugin suivant.")]:
        f.append(P(h, "h2")); f.append(P(x))
    f.append(P("7. Calibrage (bouton CALIBRATE)", "h1"))
    f.append(P("Le bouton <b>CALIBRATE</b>, en haut à droite de l'écran (et de l'écran de choix des micros), ouvre le profil du micro ; <b>CLOSE</b>, en haut à droite, revient à la courbe. Aucune mesure au multimètre : tout se fait par l'audio, et le profil s'enregistre avec la guitare."))
    f.append(P("Guitares enregistrées", "h2"))
    f.append(P("En haut du calibrage, <b>GUITAR</b> affiche la guitare active ; un clic sur son nom ouvre le menu des guitares (aussi dans clic droit &gt; <b>Guitar</b>) : choisir une guitare enregistrée, <b>Save</b> (enregistrer la guitare active), <b>Save as</b> (l'enregistrer sous un nouveau nom ; aussi le bouton <b>SAVE AS</b> à côté du nom), <b>Rename</b>, <b>New guitar</b> (valeurs par défaut, sans profil) et <b>Delete</b>. Chaque profil gardé (KEEP) est enregistré aussitôt dans la guitare active. Le projet retient la guitare utilisée et la recharge à l'ouverture. Les fichiers (<i>.coilguitar</i>) se trouvent dans <i>Nine Hands DSP/Coilmines/Guitars</i> : on peut les copier d'un ordinateur à l'autre."))
    f.append(P("Profil par le jeu : QUICK, STANDARD, EXPERT", "h2"))
    f.append(Table([[[P("Coilmines <b>écoute la guitare qui entre</b> et en déduit votre micro, sans matériel en plus. Choisissez le micro (<b>NECK</b> ou <b>BRIDGE</b>), sélectionnez le même sur la guitare, volume à fond, puis un mode :")] + bullets([
                       "<b>QUICK</b> (environ 30 s) : jouez comme d'habitude, riffs, notes et accords. Estimation rapide, confiance au mieux moyenne.",
                       "<b>STANDARD</b> (environ 90 s) : notes seules sur toutes les cordes et tout le manche (21), puis accords (10).",
                       "<b>EXPERT</b> (environ 3 min) : chaque corde à vide deux fois (14), deux notes par corde vers les cases 5 à 7 (14), deux notes par corde à la case 12 et au-dessus (14), puis accords en bas, au milieu et en haut du manche (12)."], "tip") + [
                       P("Chaque mode commence par 2,5 s de <b>SILENCE</b> : étouffez les cordes avec la main, Coilmines mesure le souffle de votre chaîne. <b>START</b> lance l'écoute ; le son passe normalement pendant ce temps.")],
                      img("cal_profile.png", 78 * mm)]], colWidths=[W - 82 * mm, 82 * mm], style=[("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
    f.append(Table([[[P("Pendant l'écoute, l'écran affiche l'étape, la consigne, le nombre de notes ou d'accords reconnus et la suite des étapes. Coilmines passe seul à l'étape suivante quand il a assez de notes ; <b>NEXT STEP</b> (ou <b>FINISH</b>) passe tout de suite, <b>CANCEL</b> arrête. Un voyant vert indique que la guitare est entendue ; s'il passe au rouge, montez le gain de la carte son."),
                       P("Jouez au médiator, avec une attaque normale, et laissez sonner chaque note : Coilmines analyse surtout le début des notes, là où la corde a encore tous ses aigus.")],
                      img("cal_listening.png", 78 * mm)]], colWidths=[W - 82 * mm, 82 * mm], style=[("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
    f.append(Table([[[P("Pour chaque attaque, Coilmines retire le souffle mesuré, écarte les bandes trop proches du souffle et ramène le niveau à 0 dB entre 500 Hz et 1,5 kHz ; il garde ensuite la médiane de toutes les attaques, bande par bande (une note ratée ou un bruit de médiator ne compte pas). Il sépare enfin ce qui vient de la corde (une pente régulière) de ce qui vient du micro (sa résonance et sa chute dans les aigus). L'écran montre la réponse de votre micro déduite du jeu (points) et le modèle ajusté (trait), le pic du micro chargé, son inductance, ses pertes et l'écart moyen (<b>FIT</b>)."),
                       P("La zone <b>NOISE</b> marque où la DI n'a plus que du souffle : Coilmines n'y remonte plus jamais le son, même vers un micro plus brillant. <b>CONFIDENCE</b> (LOW, MEDIUM, HIGH) compare deux profils faits chacun sur la moitié des attaques : plus ils concordent, plus le résultat est sûr."),
                       P("<b>KEEP</b> adopte le profil dans la guitare active : le bouton <b>CALIBRATE</b> passe au vert et la correction part de votre vrai micro. <b>KEEP AS</b> le garde dans une nouvelle guitare, que vous nommez (la guitare active n'est pas modifiée). <b>RETRY</b> recommence.")],
                      img("cal_result.png", 78 * mm)]], colWidths=[W - 82 * mm, 82 * mm], style=[("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
    f.append(P("Limite du profil par le jeu : il doit séparer ce qui vient du micro de ce qui vient de l'attaque (médiator, doigts), qu'il ne connaît pas. Sur un jeu simulé avec un médiator réaliste, passé dans quatre micros connus, la réponse est retrouvée à 2 à 4 dB près selon le mode. Pour un profil exact, utilisez <b>EARBUD</b>. Si le résultat affiche <b>VERY DARK DI</b>, la DI est plus sombre que tout micro de ce type : vérifiez que la guitare est branchée sur une entrée instrument (Hi-Z), tonalité à fond.", "small"))
    f.append(P("Profil EARBUD : le plus précis", "h2"))
    f.append(Table([[[P("Une <b>oreillette filaire</b> (écouteur) posée sur le micro sert d'émetteur : la bobine de son haut-parleur rayonne un champ magnétique que le micro capte exactement comme une corde. Coilmines y joue un balayage de 20 Hz à 20 kHz et mesure directement la réponse de votre micro, dans votre guitare, avec vos potards, votre câble et votre carte son.")] + bullets([
                       "Branchez l'oreillette sur la sortie casque de la carte son (la sortie qui reçoit la piste de la guitare).",
                       "Posez-la à plat sur le micro choisi, cordes étouffées avec un chiffon ; sélectionnez ce micro sur la guitare, volume et tonalité à fond.",
                       "Choisissez <b>EARBUD</b> puis <b>START</b> : 8 s de balayage, le son de la guitare est coupé pendant la mesure (l'oreillette n'est pas dans vos oreilles).",
                       "L'écran montre la mesure (points) et le modèle ajusté (trait) ; <b>KEEP</b> garde le profil."], "tip"),
                      img("cal_earbud.png", 78 * mm)]], colWidths=[W - 82 * mm, 82 * mm], style=[("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
    f.append(P("Vérifié par simulation : sur un micro de 6,1 H, 425 pF et 380 kΩ de pertes, le balayage retrouve 6,11 H, 424 pF et 381 kΩ.", "small"))
    f.append(P("8. Footswitchs, MIDI et fenêtre", "h1"))
    f += bullets(["<b>BYPASS</b> : clic sur le footswitch de gauche (fondu de 20 ms). <b>A / B / C</b> : clic sur celui de droite, chaque appui passe au jeu suivant. L'anneau blanc et l'inscription BYPASS s'allument quand le bypass est engagé ; celui de A / B / C s'allume un instant à chaque changement, et seule la lettre du jeu actif s'allume au-dessus du footswitch. Le halo des anneaux, des boutons, des jauges et des VU-mètres se règle dans clic droit &gt; <b>Glow intensity</b> (25, 50, 75 ou 100 %).",
                  "<b>MIDI Learn</b> : aucune commande n'a de CC par défaut. Clic droit sur un potard, un sélecteur, un bouton ou un footswitch &gt; <b>MIDI Learn</b>, puis bougez la pédale d'expression ou appuyez sur le bouton MIDI ; la barre confirme (ex. <i>MORPH = CC 11</i>). <b>Clear MIDI</b> retire une assignation.",
                  "Pédale d'expression sans saccades (rampe, course apprise, zones mortes, CC 14 bits). Footswitchs MIDI à accrochage (127 / 0) ou momentanés : clic droit &gt; MIDI ; pour A / B / C, chaque appui passe au jeu suivant.",
                  "<b>Program Change</b> 1 : Default ; 2 et suivants : presets utilisateur, dans l'ordre alphabétique. Tous les paramètres sont automatisables.",
                  "<b>Fenêtre</b> : s'ouvre à 60 % et ne peut pas être plus petite ; clic droit &gt; <b>Plugin size</b> : 60 / 75 / 100 % ; tirer le coin agrandit jusqu'à 150 %.",
                  "<b>Moteur</b> : clic droit &gt; <b>Engine</b> : 2.0 ou 1.9 (son des versions précédentes), pour comparer ou retrouver un ancien mix ; le choix est enregistré avec le projet.",
                  "<b>Ligne d'état</b> : dès qu'un réglage bouge, la pastille de presets affiche la valeur en direct, puis revient au preset 2,5 s plus tard."])
    f.append(P("9. Presets", "h1"))
    f.append(P("Coilmines n'a pas de presets d'usine : il s'ouvre sur <b>Default</b> (aucun micro cible, la guitare passe brute) et vos réglages se gardent en <b>presets utilisateur</b>. Flèches : preset précédent / suivant ; clic sur le nom : liste, <b>Save preset</b> et <b>Delete</b> (supprime le preset affiché, après confirmation) ; clic droit : <b>Load user preset</b>, <b>Save user preset</b>, <b>Delete user preset</b>. Un preset garde les six micros cibles (jeux A, B, C), la voix, les potards et les boutons ; les fichiers (<i>.preset</i>) se trouvent dans <i>Nine Hands DSP/Coilmines/User Presets</i>. Le calibrage, lui, appartient à la guitare et ne change pas avec les presets."))
    f.append(PageBreak())
    f.append(P("10. Catalogue des micros", "h1"))
    f.append(P("<b>Provenance</b> de l'inductance : <i>mesurée</i> (mesure publiée), <i>fabricant</i> (valeur officielle), <i>déduite</i> (du pic de résonance publié par Seymour Duncan, presque sans charge, et d'une capacité propre de 115 pF tirée du JB et du '59), <i>estimée</i> (loi de calage sur des micros mesurés). <b>Pic</b> : résonance une fois le micro monté dans la Spira (potards 500 k, entrée 1 MΩ, 3 m de câble). Sources complètes : dépôt GitHub, dossier <i>tools/catalog</i>.", "small"))
    PROV = {"measured": "mesurée", "official": "fabricant", "official_spec": "fabricant", "derived": "déduite", "estimated": "estimée"}
    rows = [["Marque", "Modèle", "Pos.", "Cord.", "DCR", "L", "Source L", "Pic"]]
    for p in catalogue:
        if p["type"] == "COMBO": continue
        pos = {"bridge": "chevalet", "neck": "manche", "middle": "milieu"}[p["pos"]]
        if p["type"] in ("EMG", "FISH"):
            dcr, L = "actif", "—"
            pk = (str(int(p["f_active"] * 1000)) + " Hz") if p["type"] == "EMG" else " / ".join("+".join(str(x) for x in v) for v in p["voices"]) + " kHz"
            prov = "fabricant"
        else:
            dcr, L = "%.2f k" % p["Rdc_k"], "%.2f H" % p["L_H"]
            prov = PROV.get((p.get("prov") or {}).get("L", "estimated"), "estimée")
            pk = "%d Hz" % p["peak_loaded_Hz"]
        rows.append([p["brand"], p["model"] + (" (origine)" if p["id"].startswith("SRC") else ""), pos, str(p["strings"]), dcr, L, prov, pk])
    f.append(table(rows, [27 * mm, 40 * mm, 16 * mm, 12 * mm, 15 * mm, 14 * mm, 17 * mm, W - 141 * mm], small=True))
    f.append(P("11. Conseils d'utilisation", "h1"))
    f += bullets(["Coilmines doit voir la DI brute : en premier sur la piste, avant tout effet.",
                  "Faites le profil de vos micros, idéalement en EARBUD : c'est lui qui décide de la justesse de toute la correction.",
                  "Pour jouer, laissez Level Match éteint : l'écart de sortie fait partie du caractère du micro. Pour comparer les timbres seuls, allumez-le. Entre deux humbuckers, la différence se joue surtout entre 2 et 5 kHz : comparez-les avec un son peu saturé.",
                  "Le passage d'un humbucker à un simple bobinage est plafonné : un vrai simple bobinage reste un peu plus brillant que sa simulation sur la DI d'un humbucker.",
                  "Sur une 7 cordes accordée très bas, les humbuckers céramique (Nazgul, Aftermath, D Activator) gardent le grave serré ; essayez BODY en négatif pour encore plus de netteté."], "tip")
    tech = [["Format", "VST3 (Windows 64 bits, macOS universel Apple Silicon + Intel)"], ["Canaux", "entrée mono ou stéréo, sortie stéréo (ou mono)"],
            ["Modèle", "circuit équivalent à pertes en deux étages (l'inductance baisse avec la fréquence), préampli différentiel des micros actifs, capacité propre, charge potards // entrée // câble ; ouverture du micro calculée corde par corde (7 cordes 26,5\", Drop G♯)"],
            ["Filtre", "réponse à phase minimale (cepstre), 85 ms, convolution à latence nulle ; écart au modèle inférieur à 0,4 dB ; garde-souffle sur les aigus remontés"],
            ["Micros", "68 micros cibles + le micro d'origine ; presets utilisateur (Default au départ, sans micro cible)"],
            ["Profil", "par le jeu (QUICK, STANDARD, EXPERT) : silence mesuré, médiane des attaques, bruit retiré, ajustement de la résonance et des pertes, plafond de bruit ; EARBUD : balayage 20 Hz – 20 kHz par une oreillette posée sur le micro ; guitares enregistrées par nom ; aucune mesure au multimètre"],
            ["MIDI", "MIDI Learn sur 12 commandes (rien d'assigné par défaut), Program Change (1 = Default, puis presets utilisateur)"],
            ["Fenêtre", "60 % (taille minimale) / 75 % / 100 %, jusqu'à 150 % ; Glow 25 à 100 % ; anti-gel v2 sous Windows"]]
    f.append(KeepTogether([P("12. Caractéristiques techniques", "h1"), table(tech, [26 * mm, W - 26 * mm], header=False, small=True)]))
    return f

def deco(c, doc):
    c.saveState()
    c.setFillColor(DARK); c.rect(0, A4[1] - 6 * mm, A4[0], 6 * mm, stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, A4[1] - 6.8 * mm, A4[0], 0.8 * mm, stroke=0, fill=1)
    c.setFont("Pop", 7.5); c.setFillColor(GREY)
    c.drawString(18 * mm, 10 * mm, "Coilmines (NINE HANDS | DSP) · v" + VERSION)
    c.drawRightString(A4[0] - 18 * mm, 10 * mm, str(doc.page))
    c.restoreState()

# ---- Couverture « minimale » (gabarit fixe commun a toutes les notices)
PEDAL_H, PEDAL_MAXW, PEDAL_TOP = 82 * mm, 115 * mm, 84 * mm
LANG_TOP = 18 * mm; NAME_TOP, NAME_PT = 194 * mm, 30; SUB_TOP, SUB_PT = 208 * mm, 10
LOGO_W, LOGO_BOTTOM = 38 * mm, 22 * mm; BAND_H = 3 * mm
def cover_bg(c, doc):
    c.saveState(); c.setFillColor(colors.black); c.rect(0, 0, A4[0], A4[1], stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, 0, A4[0], BAND_H, stroke=0, fill=1)
    def line(text, top, font, size, cs, col):
        w = pdfmetrics.stringWidth(text, font, size) + cs * (len(text) - 1)
        t = c.beginText((A4[0] - w) / 2, A4[1] - top - size * 0.8); t.setFont(font, size); t.setCharSpace(cs)
        t.setFillColor(col); t.textOut(text); c.drawText(t)
    line("FRANÇAIS", LANG_TOP, "PopM", 8.5, 0, ACC_L)
    ci = Image.open(cover); iw, ih = ci.size
    cw = iw / 1.32; ch = (ih - int(cw * 0.16)) / 1.2; pad = int(cw * 0.16)
    kk = min(PEDAL_H / ch, PEDAL_MAXW / cw)
    dw, dh = iw * kk, ih * kk
    y0 = A4[1] - (PEDAL_TOP + (PEDAL_H - ch * kk) / 2) + pad * kk
    c.drawImage(cover, (A4[0] - dw) / 2, y0 - dh, dw, dh)
    line("COILMINES", NAME_TOP - NAME_PT * 0.02, "Title", NAME_PT, NAME_PT * 0.5, colors.white)
    line("Modélisation de micros", SUB_TOP, "Pop", SUB_PT, 1.5, colors.HexColor("#BDC4B8"))
    lw, lh = Image.open(LOGO_PNG).size
    c.drawImage(LOGO_PNG, (A4[0] - LOGO_W) / 2, LOGO_BOTTOM, LOGO_W, LOGO_W * lh / lw, mask="auto")
    c.restoreState()

doc = BaseDocTemplate(OUT, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=18 * mm,
                      title="COILMINES - Notice v" + VERSION, author="NINE HANDS | DSP")
doc.addPageTemplates([PageTemplate(id="cover", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="fc")], onPage=cover_bg),
                      PageTemplate(id="p", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")], onPage=deco)])
doc.build(story())
shutil.rmtree(TMP, ignore_errors=True)
print(OUT)
