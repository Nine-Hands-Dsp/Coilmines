# -*- coding: utf-8 -*-
"""Coilmines (NINE HANDS | DSP) - quatre propositions de facade, format double plein cadre 2350 x 1800 (repere 1175 x 900, AS = 2).
Lumiere unique en haut a gauche a 45 deg. Pieces photo du kit (jacks, footswitch, inverseurs), potards en calques (Synthetika).
Usage : make_design.py <1|2|3|4>"""
import os, sys, math
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import photo_controls as pc
import toggle_photo as tp

STYLE = 1   # design 1 « Noir & cuivre » valide (16 nov. 2026)
AS = 2; FW, FH = 1175.0, 900.0; W, H = int(FW * AS), int(FH * AS)
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
ROOT = os.path.dirname(os.path.dirname(HERE)); SYN = os.path.join(ROOT, 'assets')
FB = os.path.join(SYN, 'Poppins-Bold.ttf'); FM = os.path.join(SYN, 'Poppins-Medium.ttf')
FSB = '/usr/share/fonts/truetype/google-fonts/Poppins-SemiBold.ttf'
if not os.path.exists(FSB): FSB = FB

# ------------------------------------------------------------------ styles
ST = {
 1: dict(name='Noir & cuivre', encl=(24, 23, 24), panel=(30, 29, 30), ink=(205, 140, 92), ink2=(150, 104, 72), silk=(226, 214, 200),
         scr=(255, 168, 64), logo='white', ring=(255, 150, 70), plates='hairline', grain=0.05, metal=False),
 2: dict(name='Creme & orange', encl=(232, 226, 212), panel=(236, 230, 216), ink=(30, 28, 30), ink2=(90, 86, 80), silk=(30, 28, 30),
         band=(226, 104, 44), scr=(255, 130, 54), logo='black', ring=(255, 120, 40), plates='band', grain=0.035, metal=False),
 3: dict(name='Bobine', encl=(42, 44, 48), panel=(48, 50, 55), ink=(220, 222, 226), ink2=(150, 154, 160), silk=(220, 222, 226),
         scr=(120, 210, 255), logo='white', ring=(90, 190, 255), plates='pickup', grain=0.045, metal=False),
 4: dict(name='Labo', encl=(178, 180, 182), panel=(190, 192, 194), ink=(24, 24, 26), ink2=(70, 72, 76), silk=(24, 24, 26),
         scr=(110, 255, 140), logo='black', ring=(90, 255, 130), plates='alu', grain=0.0, metal=True),
}[STYLE]

# ------------------------------------------------------------------ outils (repris de Synthetika)
def sdf_rrect(x0, y0, x1, y1, r, X=None, Y=None):
    X = xx if X is None else X; Y = yy if Y is None else Y
    x0, y0, x1, y1, r = [v * AS for v in (x0, y0, x1, y1, r)]
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2; hx, hy = (x1 - x0) / 2 - r, (y1 - y0) / 2 - r
    qx = np.abs(X - cx) - hx; qy = np.abs(Y - cy) - hy
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
def sdf_circle(cx, cy, r): return np.hypot(xx - cx * AS, yy - cy * AS) - r * AS
def bandnoise(s1, s2, seed, shape=(H, W)):
    r = np.random.default_rng(seed).standard_normal(shape).astype(np.float32)
    a = cv2.GaussianBlur(r, (0, 0), s1) - cv2.GaussianBlur(r, (0, 0), s2); return a / a.std()
def shade(h, strength, lightK=1.6):
    gx = cv2.Sobel(h, cv2.CV_32F, 1, 0, ksize=3) / 8; gy = cv2.Sobel(h, cv2.CV_32F, 0, 1, ksize=3) / 8
    nx, ny, nz = -gx * strength, -gy * strength, np.ones_like(h)
    nn = np.sqrt(nx * nx + ny * ny + nz * nz); nx /= nn; ny /= nn; nz /= nn
    l = np.array([-1, -1, lightK], np.float32); l /= np.linalg.norm(l)
    diff = nx * l[0] + ny * l[1] + nz * l[2]
    hv = np.array([l[0], l[1], l[2] + 1]); hv /= np.linalg.norm(hv)
    return diff / l[2], np.clip(nx * hv[0] + ny * hv[1] + nz * hv[2], 0, 1) ** 40
def edge_normal(d):
    gx = cv2.Sobel(d, cv2.CV_32F, 1, 0, ksize=3) / 8; gy = cv2.Sobel(d, cv2.CV_32F, 0, 1, ksize=3) / 8
    gn = np.sqrt(gx * gx + gy * gy) + 1e-6; return gx / gn, gy / gn
def shift(img, dx, dy): return cv2.warpAffine(img, np.float32([[1, 0, dx], [0, 1, dy]]), (img.shape[1], img.shape[0]), borderValue=0)
def over(dst, spr, cx_u, cy_u, size_u=None):
    s = spr.astype(np.float32)
    if size_u is not None:
        n_ = int(round(size_u * AS))
        if s.shape[1] != n_:
            pm = s.copy(); pm[..., :3] *= pm[..., 3:4] / 255
            pm = cv2.resize(pm, (n_, int(round(n_ * s.shape[0] / s.shape[1]))), interpolation=cv2.INTER_AREA)
            a_ = pm[..., 3:4] / 255; pm[..., :3] = np.where(a_ > 1e-4, pm[..., :3] / np.maximum(a_, 1e-4), 0); s = pm
    h_, w_ = s.shape[:2]; x0 = int(round(cx_u * AS - w_ / 2)); y0 = int(round(cy_u * AS - h_ / 2))
    xa, ya, xb, yb = max(0, x0), max(0, y0), min(W, x0 + w_), min(H, y0 + h_)
    if xa >= xb or ya >= yb: return
    src = s[ya - y0:yb - y0, xa - x0:xb - x0]; d = dst[ya:yb, xa:xb]
    a_s = src[..., 3:4] / 255; a_d = d[..., 3:4] / 255; a_o = a_s + a_d * (1 - a_s)
    d[..., :3] = np.where(a_o > 1e-4, (src[..., :3] * a_s + d[..., :3] * a_d * (1 - a_s)) / np.maximum(a_o, 1e-4), 0); d[..., 3:4] = a_o * 255
def rot(img, deg):
    h_, w_ = img.shape[:2]; M = cv2.getRotationMatrix2D((w_ / 2, h_ / 2), -deg, 1.0)
    pm = img.copy(); pm[..., :3] *= pm[..., 3:4] / 255
    r = cv2.warpAffine(pm, M, (w_, h_), flags=cv2.INTER_CUBIC, borderValue=0)
    a_ = np.clip(r[..., 3:4], 0, 255) / 255; r[..., :3] = np.where(a_ > 1e-4, r[..., :3] / np.maximum(a_, 1e-4), 0); r[..., 3:4] = a_ * 255
    return r
def loadp(p): return np.asarray(Image.open(p).convert('RGBA')).astype(np.float32)

# ------------------------------------------------------------------ geometrie
JACK_L = 124.0 * 0.8 * 0.8; JACK_P = JACK_L * 108 / 512
BX0, BX1 = JACK_P - 1.5, FW - JACK_P + 1.5
R_OUT = 26.0
IX0, IX1, IY0, IY1 = BX0 + 18, BX1 - 18, 18.0, FH - 18
JACK_Y = 430.0
CX = FW / 2
HEAD = (IX0, IY0, IX1, 122.0)
SCR = (300.0, 150.0, 875.0, 520.0)          # ecran
VU_IN, VU_OUT = (268.0, 335.0), (907.0, 335.0); VU_H = 330.0
if STYLE == 3: VU_IN, VU_OUT = (250.0, 335.0), (925.0, 335.0)
KY = 640.0
KNOBS = [('MORPH', 'morph', 150.0, 40.0, 70), ('MAGNET', 'magnet', 365.0, 31.0, 0), ('BODY', 'body', 587.5, 31.0, 0),
         ('CHIME', 'chime', 810.0, 31.0, 0), ('OUTPUT', 'output', 1025.0, 34.0, -10)]
if STYLE == 3:   # variante : MORPH au centre, plus grand
    KNOBS = [('MAGNET', 'magnet', 170.0, 31.0, 0), ('BODY', 'body', 375.0, 31.0, 0), ('MORPH', 'morph', 587.5, 42.0, 70),
             ('CHIME', 'chime', 800.0, 31.0, 0), ('OUTPUT', 'output', 1005.0, 34.0, -10)]
FS_Y = 806.0; FS_AB, FS_BP = (330.0, FS_Y), (845.0, FS_Y)
POS_T = (150.0, 262.0)                         # inverseur POSITION (suit le selecteur de la guitare)
MATCH_T, PEAK_T = (105.0, 445.0), (195.0, 445.0)
VOICE_X = 1032.0; VOICE_Y = [292.0, 344.0, 396.0]
CAL_C = (1032.0, 484.0); CAL_W, CAL_H = 58.0, 30.0

# ------------------------------------------------------------------ boitier + facade
d_out = sdf_rrect(BX0, 0, BX1, FH, R_OUT)
u = (xx / W + yy / H) / 2
gr_f = np.random.default_rng(21).standard_normal((H, W)).astype(np.float32)
gr_f = 0.7 * cv2.GaussianBlur(gr_f, (0, 0), 0.6) + 0.3 * cv2.GaussianBlur(gr_f, (0, 0), 1.3); gr_f /= gr_f.std()

if ST['metal']:
    # aluminium brosse horizontal : stries longues, fines, sans motif repete
    rng = np.random.default_rng(5)
    n1 = rng.standard_normal((H, W)).astype(np.float32)
    k = cv2.getGaussianKernel(301, 90).T; streak = cv2.filter2D(n1, -1, k)
    streak = cv2.GaussianBlur(streak, (0, 0), sigmaX=0.1, sigmaY=0.45); streak /= streak.std()
    n2 = cv2.filter2D(rng.standard_normal((H, W)).astype(np.float32), -1, cv2.getGaussianKernel(61, 18).T); n2 /= n2.std()
    lowf = cv2.GaussianBlur(rng.standard_normal((H, W)).astype(np.float32), (0, 0), 60); lowf /= lowf.std()
    base = np.array(ST['encl'], np.float32) * (1 + 0.035 * streak + 0.02 * n2 + 0.02 * lowf)[..., None]
    # reflet anisotrope : bande lumineuse horizontale large (brossage horizontal = reflet etire verticalement)
    base *= (1 + 0.06 * np.exp(-((yy / H - 0.32) / 0.22) ** 2))[..., None]
    encl = base
else:
    h_pc = bandnoise(0.8, 1.8, 6) * 0.10 + bandnoise(4, 9, 7) * 0.18
    dpc, spc = shade(h_pc, 3.0)
    encl = np.array(ST['encl'], np.float32) * (0.93 + 0.07 * dpc[..., None]) + spc[..., None] * (6 if STYLE != 2 else 3)
    encl *= (1 + ST['grain'] * gr_f)[..., None]
t = np.clip(-d_out / 14.0, 0, 1); ex, ey = edge_normal(d_out)
slope = np.sqrt(np.clip(1 - t ** 2, 0, 1))
encl *= (1 + slope * 0.40 * np.clip((-ex - ey) / np.sqrt(2), -1, 1) - (1 - t) ** 3 * 0.30)[..., None]
rgb = encl.copy()
inplate = np.zeros((H, W), np.float32)

def paint_plate(x0, y0, x1, y1, col, r=10.0, relief=0.28, grain=0.02, raised=True):
    global rgb, inplate
    d = sdf_rrect(x0, y0, x1, y1, r); a = np.clip(0.5 - d, 0, 1)
    sh = cv2.GaussianBlur(np.clip(0.5 - sdf_rrect(x0 + 1.6, y0 + 2.2, x1 + 1.6, y1 + 2.2, r), 0, 1), (0, 0), 3.0) if raised else 0
    base = np.array(col, np.float32) * np.ones((H, W, 1), np.float32) * (1 + grain * gr_f)[..., None]
    tt = np.clip(-d / 5.0, 0, 1); nx_, ny_ = edge_normal(d)
    sgn = 1 if raised else -1
    base *= (1 + sgn * np.sqrt(np.clip(1 - tt ** 2, 0, 1)) * relief * np.clip((-nx_ - ny_) / np.sqrt(2), -1, 1))[..., None]
    if raised: rgb *= (1 - 0.5 * sh * (1 - a))[..., None]
    rgb = rgb * (1 - a[..., None]) + base * a[..., None]; inplate = np.maximum(inplate, a)

if ST['plates'] == 'band':           # creme : bandeau orange en bas (footswitchs), bandeau haut creme
    paint_plate(IX0, 708.0, IX1, IY1, ST['band'], r=12, relief=0.22)
elif ST['plates'] == 'pickup':       # bobine : facade graphite, ecran dans un capot de micro chrome (rendu plus bas)
    paint_plate(IX0, IY0, IX1, 122.0, (36, 38, 42), r=12, relief=0.22)
    paint_plate(IX0, 568.0, IX1, IY1, (36, 38, 42), r=12, relief=0.22)

alpha = np.clip(0.5 - d_out, 0, 1)
canvas = np.dstack([np.clip(rgb, 0, 255), alpha * 255]).astype(np.float32)

# ------------------------------------------------------------------ couche vectorielle (textes, traits) : dessinee par le plugin
vec = Image.new('RGBA', (W, H), (0, 0, 0, 0)); vd = ImageDraw.Draw(vec)
def text(s, em, x, y, col, font=FB, track=0.04, anchor='mm', layer=None):
    f = ImageFont.truetype(font, int(round(em * AS)))
    widths = [f.getlength(c) for c in s]; tr = track * em * AS; total = sum(widths) + tr * (len(s) - 1)
    hh = int(em * AS * 2); ww = int(total) + 8
    im = Image.new('RGBA', (ww, hh), (0, 0, 0, 0)); d = ImageDraw.Draw(im); x0 = 4
    for c, w_ in zip(s, widths): d.text((x0, hh / 2), c, font=f, fill=tuple(col) + (255,), anchor='lm'); x0 += w_ + tr
    left = x * AS - total / 2 if anchor == 'mm' else (x * AS if anchor == 'lm' else x * AS - total)
    (layer or vec).alpha_composite(im, (int(round(left - 4)), int(round(y * AS - hh / 2))))
def vtext(s, em, x, y, deg, col, track=0.08):
    f = ImageFont.truetype(FB, int(round(em * AS))); tw = f.getlength(s) + track * em * AS * (len(s) - 1)
    im = Image.new('RGBA', (int(tw) + 10, int(em * AS * 2)), (0, 0, 0, 0)); d = ImageDraw.Draw(im); x0 = 5
    for c in s: d.text((x0, im.height / 2), c, font=f, fill=tuple(col) + (255,), anchor='lm'); x0 += f.getlength(c) + track * em * AS
    im = im.rotate(deg, expand=True, resample=Image.BICUBIC); im = im.crop(im.getbbox())
    vec.alpha_composite(im, (int(round(x * AS - im.width / 2)), int(round(y * AS - im.height / 2))))
def line(x0, y0, x1, y1, w, col, a=255, layer=None):
    ImageDraw.Draw(layer or vec).line([(x0 * AS, y0 * AS), (x1 * AS, y1 * AS)], fill=tuple(col) + (a,), width=max(1, int(round(w * AS))))
def scale(cx_u, cy_u, R_u, lo, hi, col, n_=11):
    for k in range(n_):
        th = math.radians(-135 + 270 * k / (n_ - 1)); r0, r1 = R_u + 5, R_u + (12 if k in (0, n_ - 1) else 9)
        line(cx_u + r0 * math.sin(th), cy_u - r0 * math.cos(th), cx_u + r1 * math.sin(th), cy_u - r1 * math.cos(th), 1.7, col)
    for s, sg in ((lo, -1), (hi, 1)): text(s, 11.5, cx_u + sg * R_u * 0.85, cy_u + R_u + 17, col, track=0.03)

INK, INK2, SILK = ST['ink'], ST['ink2'], ST['silk']

# ------------------------------------------------------------------ en-tete : nom, pastille presets, logo
NAME_C = INK if STYLE != 1 else SILK
text('COILMINES', 36, IX0 + 24, 58, NAME_C, track=0.08, anchor='lm')
text('PICKUP MODELER', 13.5, IX0 + 26, 91, INK if STYLE == 1 else INK2, track=0.30, anchor='lm')
PRESET = (CX - 200, 51.0, 400.0, 38.0)
LOGO_W = 190.0; LOGO_C = (IX1 - 24 - LOGO_W / 2, 70.0)
if STYLE == 1: line(IX0 + 14, 122, IX1 - 14, 122, 1.2, INK2)

# ------------------------------------------------------------------ ecran
sx0, sy0, sx1, sy1 = SCR
if STYLE == 3:
    # capot de micro humbucker chrome autour de l'ecran : deux rangees de 7 vis de pole (7 cordes)
    cov = (sx0 - 26, sy0 - 46, sx1 + 26, sy1 + 46)
    d = sdf_rrect(*cov, 14.0); a = np.clip(0.5 - d, 0, 1)
    sh = cv2.GaussianBlur(np.clip(0.5 - sdf_rrect(cov[0] + 3, cov[1] + 4.5, cov[2] + 3, cov[3] + 4.5, 14), 0, 1), (0, 0), 6.0)
    canvas[..., :3] *= (1 - 0.6 * sh * (1 - a))[..., None]
    # chrome : degrade d'environnement + biseau large
    tt = np.clip(-d / (9.0 * AS), 0, 1); nx_, ny_ = edge_normal(d); face = np.clip((-nx_ - ny_) / np.sqrt(2), -1, 1)
    env = 150 + 70 * np.cos((yy / AS - cov[1]) / (cov[3] - cov[1]) * math.pi * 1.6 + 0.6) - 30 * ((xx / AS - cov[0]) / (cov[2] - cov[0]))
    env = env + np.sqrt(np.clip(1 - tt ** 2, 0, 1)) * 70 * face * (1 - tt)
    brush = cv2.filter2D(np.random.default_rng(9).standard_normal((H, W)).astype(np.float32), -1, cv2.getGaussianKernel(121, 30).T)
    env = env * (1 + 0.025 * brush / brush.std())
    chrome = np.dstack([env * 0.97, env * 0.99, env * 1.03])
    canvas[..., :3] = canvas[..., :3] * (1 - a[..., None]) + np.clip(chrome, 0, 255) * a[..., None]
    POLES = []
    for row in (sy0 - 23, sy1 + 23):
        for k in range(7):
            POLES.append((sx0 + 40 + k * (sx1 - sx0 - 80) / 6, row))
    for (px, py) in POLES:   # vis de pole : tete bombee nickel + fente
        dd = sdf_circle(px, py, 8.5); aa = np.clip(0.5 - dd, 0, 1)
        r_ = np.hypot(xx - px * AS, yy - py * AS) / (8.5 * AS)
        dome = np.clip(1 - r_ ** 2, 0, 1) ** 0.5
        lx, ly = (xx - px * AS) / (8.5 * AS), (yy - py * AS) / (8.5 * AS)
        lit = np.clip(0.55 - 0.45 * (lx + ly) / 1.0, 0, 1)
        col = 70 + 150 * lit * dome + 40 * np.exp(-((lx + 0.35) ** 2 + (ly + 0.35) ** 2) / 0.04)
        slot = (np.abs((lx - ly) / math.sqrt(2)) < 0.11) & (r_ < 0.8)
        col = np.where(slot, 35, col)
        ring = np.clip(1 - np.abs(r_ - 1.0) / 0.12, 0, 1) * 0.5
        csh = cv2.GaussianBlur(shift(aa, 1.4 * AS, 2.0 * AS), (0, 0), 1.5 * AS) * (1 - aa)
        canvas[..., :3] *= (1 - 0.45 * csh)[..., None]
        canvas[..., :3] = canvas[..., :3] * (1 - aa[..., None]) + np.dstack([col, col, col * 1.02]) * aa[..., None] * (1 - ring[..., None])
# fenetre noire encastree
d_s = sdf_rrect(sx0, sy0, sx1, sy1, 8.0); a_s = np.clip(0.5 - d_s, 0, 1)
d_b = sdf_rrect(sx0 - 6, sy0 - 6, sx1 + 6, sy1 + 6, 12.0); a_b = np.clip(0.5 - d_b, 0, 1)
tb = np.clip(-d_b / (6 * AS), 0, 1); nbx, nby = edge_normal(d_b)
bez = np.array([14, 14, 16], np.float32) * np.ones((H, W, 1), np.float32)
inner_sh = cv2.GaussianBlur(np.clip(0.5 - sdf_rrect(sx0 + 3, sy0 + 4, sx1 + 12, sy1 + 12, 8), 0, 1), (0, 0), 3 * AS)
glass = np.array([5, 6, 8], np.float32) * np.ones((H, W, 1), np.float32)
canvas[..., :3] = canvas[..., :3] * (1 - a_b[..., None]) + (bez * (1 - a_s[..., None]) + glass * a_s[..., None]) * a_b[..., None]
# arete eclairee en bas a droite de la cuvette (paroi tournee vers la lumiere)
rim = np.exp(-np.clip(-d_b, 0, None) / (1.2 * AS)) * a_b * np.clip((nbx + nby) / np.sqrt(2), 0, 1)
canvas[..., :3] += (rim * (60 if not ST['metal'] else 90))[..., None]
canvas[..., :3] *= (1 - 0.5 * (1 - inner_sh) * a_s)[..., None]

# ------------------------------------------------------------------ VU-metres (fentes)
VU = []
for (vx, vy), lab in ((VU_IN, 'IN'), (VU_OUT, 'OUT')):
    x0, y0, x1, y1 = vx - 8, vy - VU_H / 2, vx + 8, vy + VU_H / 2
    d_v = sdf_rrect(x0, y0, x1, y1, 4.0); a_v = np.clip(0.5 - d_v, 0, 1)
    ish = cv2.GaussianBlur(np.clip(0.5 - sdf_rrect(x0 + 2, y0 + 3, x1 + 8, y1 + 8, 4), 0, 1), (0, 0), 2 * AS)
    canvas[..., :3] = canvas[..., :3] * (1 - a_v[..., None]) + (np.array([6, 6, 7], np.float32) * (1 - 0.0 * ish)[..., None]) * a_v[..., None]
    rim_v = np.exp(-np.clip(-d_v, 0, None) / (1.0 * AS)) * a_v * np.clip(edge_normal(d_v)[0] + edge_normal(d_v)[1], 0, 1)
    canvas[..., :3] += (rim_v * 55)[..., None]
    VU.append((vx, vy, lab))

# ------------------------------------------------------------------ occlusion douce autour des pieces + lumiere 45 deg
occ = Image.new('L', (W, H), 0); od = ImageDraw.Draw(occ)
def o_circle(x, y, r): od.ellipse([(x - r) * AS, (y - r) * AS, (x + r) * AS, (y + r) * AS], fill=255)
def o_rect(x, y, w, h, r=4): od.rounded_rectangle([(x - w / 2) * AS, (y - h / 2) * AS, (x + w / 2) * AS, (y + h / 2) * AS], radius=r * AS, fill=255)
for (_, _, x, R, _) in KNOBS: o_circle(x, KY, R * 1.02)
for c in (FS_AB, FS_BP): o_circle(c[0], c[1], 47)
o_rect(CX, PRESET[1] + 19, 404, 42, 21)
for y in VOICE_Y: o_rect(VOICE_X, y, 62, 40)
# touche CAL retiree de la facade (bouton CALIBRATE dans l ecran, v1.7.0)
om = np.asarray(occ).astype(np.float32) / 255; om_s = shift(om, 1.2 * AS, 1.6 * AS)
ao = 1 - 0.38 * cv2.GaussianBlur(om_s, (0, 0), 2.4 * AS) - 0.24 * cv2.GaussianBlur(om_s, (0, 0), 8 * AS)
ao = np.where(om > 0.5, 1.0, ao)
for xj in (BX0, BX1):
    jm = np.zeros((H, W), np.float32)
    cv2.rectangle(jm, (int((xj - 6) * AS), int((JACK_Y - JACK_L / 2) * AS)), (int((xj + 6) * AS), int((JACK_Y + JACK_L / 2) * AS)), 1.0, -1)
    ao *= 1 - 0.25 * cv2.GaussianBlur(jm, (0, 0), 5 * AS) * (alpha > 0.5)
ao *= 1 - 0.22 * cv2.GaussianBlur(inplate, (0, 0), 5 * AS) * (1 - inplate)
canvas[..., :3] *= np.clip(ao, 0.4, 1)[..., None]
# source a 45 deg sur la diagonale du coin haut gauche, fond seulement
SRCL = (-260.0 * AS, -260.0 * AS)
dist = np.hypot(xx - SRCL[0], yy - SRCL[1]) / (FH * AS)
lamb = 1.0 / (1.0 + (dist / 0.95) ** 2); lamb = (lamb - lamb.min()) / (lamb.max() - lamb.min())
diag = (xx + yy) / (W + H); sheen = np.exp(-((diag - 0.30) / 0.10) ** 2)
gain = 0.86 + 0.24 * lamb
canvas[..., :3] = canvas[..., :3] * gain[..., None] + (sheen * 12.0 * (1 - a_b))[..., None]

# ------------------------------------------------------------------ pieces photo et potards
jr, jw, jh = pc.jack_sprite(JACK_L, AS, +1); over(canvas, jr, FW - jw / 2, JACK_Y)
jl, jw, jh = pc.jack_sprite(JACK_L, AS, -1); over(canvas, jl, jw / 2, JACK_Y)
fs_spr, _refl, FSS, FS_BTNR = pc.footswitch_sprite(84.0, AS)
for c in (FS_AB, FS_BP): over(canvas, fs_spr, *c)

# ------------------------------------------------------------------ exports : fond, sprites, repere
out = np.clip(canvas, 0, 255).astype(np.uint8)
A = os.path.join(ROOT, 'assets')
Image.fromarray(out, 'RGBA').save(os.path.join(A, 'background.png'), optimize=True)
names = ('toggle_up', 'toggle_mid', 'toggle_dn')
for nm, fr in zip(names, tp.frames(14.0, 70.0, AS)): Image.fromarray(fr, 'RGBA').save(os.path.join(A, nm + '.png'))

def keycap(w_u, h_u, col, lit=False, pressed=False, bezel=3.0):
    pw, ph = w_u + 2 * bezel + 10, h_u + 2 * bezel + 10; n_w, n_h = int(pw * AS), int(ph * AS)
    Y, X = np.mgrid[0:n_h, 0:n_w].astype(np.float32); ox, oy = 5, 5
    d_bz = sdf_rrect(ox, oy, ox + w_u + 2 * bezel, oy + h_u + 2 * bezel, 4.0, X, Y)
    inset = 1.6 if pressed else 0.3
    d_k = sdf_rrect(ox + bezel + inset, oy + bezel + inset, ox + bezel + w_u - inset, oy + bezel + h_u - inset, 2.5, X, Y)
    a_bz = np.clip(0.5 - d_bz, 0, 1); sh = cv2.GaussianBlur(shift(a_bz, 2.2 * AS, 2.2 * AS), (0, 0), 2.4 * AS) * 0.55
    tb_ = np.clip(-d_bz / (1.6 * AS), 0, 1); nx_, ny_ = edge_normal(d_bz)
    body = np.array([16, 15, 18], np.float32) * np.ones((n_h, n_w, 1), np.float32)
    body = body * (1 + np.sqrt(np.clip(1 - tb_ ** 2, 0, 1)) * 1.6 * np.clip((-nx_ - ny_) / np.sqrt(2), -1, 1))[..., None]
    a_k = np.clip(0.5 - d_k, 0, 1); c = np.array(col, np.float32) * (1 if lit else 0.8)
    tk = np.clip(-d_k / (2.2 * AS), 0, 1); nkx, nky = edge_normal(d_k); facing = np.clip((-nkx - nky) / np.sqrt(2), -1, 1)
    bevel = np.sqrt(np.clip(1 - tk ** 2, 0, 1))
    face = c * (1 + (-0.30 if pressed else 0.38) * bevel * facing)[..., None] * (0.86 if pressed else 1)
    if lit:
        cen = np.exp(-((X - n_w / 2) ** 2 / (0.45 * w_u * AS) ** 2 + (Y - n_h / 2) ** 2 / (0.7 * h_u * AS) ** 2))
        face = face * (1.08 + 0.16 * cen[..., None]) + 16 * cen[..., None]
    rgbk = face * a_k[..., None] + body * (1 - a_k[..., None])
    alpha_ = np.clip(a_bz + sh * (1 - a_bz), 0, 1)
    o = np.zeros((n_h, n_w, 4), np.float32)
    o[..., :3] = np.where(alpha_[..., None] > 1e-4, np.clip(rgbk, 0, 255) * (a_bz / np.maximum(alpha_, 1e-4))[..., None], 0); o[..., 3] = alpha_ * 255
    return o.astype(np.uint8), pw, ph
KEYC = (226, 222, 214); ACC = ST['scr']
for nm, args in (('key_up', (48, 30, KEYC)), ('key_dn', (48, 30, ACC, True, True)), ('cal_up', (CAL_W, CAL_H, KEYC)), ('cal_dn', (CAL_W, CAL_H, ACC, True, True))):
    im, pw, ph = keycap(*args); Image.fromarray(im, 'RGBA').save(os.path.join(A, nm + '.png'))
KEY_SPR = keycap(48, 30, KEYC)[1:]; CAL_SPR = keycap(CAL_W, CAL_H, KEYC)[1:]

# repere commun (unites du plugin, 1175 x 900)
def f(v): return '%.2ff' % v
L = []
L.append('#pragma once\n// GENERE par tools/art/make_art.py : reperes de la facade (unites du plugin, image / 2)\n#include <juce_graphics/juce_graphics.h>\nnamespace layout\n{')
L.append('    constexpr float frameW = %s, frameH = %s;' % (f(FW), f(FH)))
L.append('    constexpr float boxX0 = %s, boxX1 = %s, innerX0 = %s, innerX1 = %s;' % (f(BX0), f(BX1), f(IX0), f(IX1)))
L.append('    const juce::Rectangle<float> presetRect { %s, %s, %s, %s };' % tuple(f(v) for v in PRESET))
L.append('    constexpr float presetFont = 23.0f;')
L.append('    const juce::Rectangle<float> screen { %s, %s, %s, %s };' % (f(SCR[0]), f(SCR[1]), f(SCR[2] - SCR[0]), f(SCR[3] - SCR[1])))
L.append('    const juce::Point<float> vuIn { %s, %s }, vuOut { %s, %s }; constexpr float vuH = %s;' % (f(VU_IN[0]), f(VU_IN[1]), f(VU_OUT[0]), f(VU_OUT[1]), f(VU_H)))
L.append('    struct KnobPos { const char* id; float x, y, r; };')
L.append('    const KnobPos knobs[] = { ' + ', '.join('{ "%s", %s, %s, %s }' % (pid, f(x), f(KY), f(R)) for (_, pid, x, R, _) in KNOBS) + ' };')
L.append('    const juce::Point<float> fsAB { %s, %s }, fsBypass { %s, %s }; constexpr float fsBtnR = %s;' % (f(FS_AB[0]), f(FS_AB[1]), f(FS_BP[0]), f(FS_BP[1]), f(FS_BTNR)))
L.append('    const juce::Point<float> posToggle { %s, %s }, matchToggle { %s, %s }, peakToggle { %s, %s }; constexpr float toggleSpr = 70.0f;' % (f(POS_T[0]), f(POS_T[1]), f(MATCH_T[0]), f(MATCH_T[1]), f(PEAK_T[0]), f(PEAK_T[1])))
L.append('    constexpr float voiceX = %s; const float voiceY[3] = { %s, %s, %s }; constexpr float keyW = 48.0f, keyH = 30.0f, keySprW = %s, keySprH = %s;' % (f(VOICE_X), *[f(v) for v in VOICE_Y], f(KEY_SPR[0]), f(KEY_SPR[1])))
L.append('    const juce::Point<float> calKey { %s, %s }; constexpr float calW = %s, calH = %s, calSprW = %s, calSprH = %s;' % (f(CAL_C[0]), f(CAL_C[1]), f(CAL_W), f(CAL_H), f(CAL_SPR[0]), f(CAL_SPR[1])))
L.append('    const juce::Point<float> logoC { %s, %s }; constexpr float logoW = %s;' % (f(LOGO_C[0]), f(LOGO_C[1]), f(LOGO_W)))
L.append('    constexpr float jackY = %s, knobY = %s;' % (f(JACK_Y), f(KY)))
L.append('}')
open(os.path.join(ROOT, 'Layout.h'), 'w').write('\n'.join(L) + '\n')
print('ok', out.shape, KEY_SPR, CAL_SPR)
