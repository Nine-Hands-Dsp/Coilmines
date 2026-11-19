# Genere les inscriptions « allumees » / « eteintes » des selecteurs et des boutons a partir de la plaque du skin :
# le texte grave dans plate.png est isole (pixels clairs peu satures), puis redessine en blanc lumineux (on) ou
# assombri (off). Sortie : assets/lbl_<id>_<on|off>.png et LayoutLabels.h (rectangles en unites = pixels / 2).
import os
import numpy as np
from PIL import Image, ImageFilter
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
A = os.path.join(ROOT, 'assets')
plate = np.asarray(Image.open(os.path.join(A, 'plate.png')).convert('RGB')).astype(np.float32)
mx, mn = plate.max(2), plate.min(2)
mask = np.clip((mx - 130) / 70, 0, 1) * np.clip((60 - (mx - mn)) / 25, 0, 1)

TOP, MID, BOT = (1360, 1424), (1466, 1515), (1562, 1626)
BTOP, BBOT = (672, 720), (801, 846)
cx = {'strings': 587.5, 'coil': 881.5, 'pickup': 1175.5, 'active': 1469.5, 'voice': 1763.5}
labels = []
for k, c in cx.items():
    labels.append((k + '_top', c - 135, c + 135, TOP))
    labels.append((k + '_bottom', c - 135, c + 135, BOT))
labels.append(('pickup_mid', 1205, 1275, MID))
labels.append(('voice_mid', 1785, 1830, MID))
labels.append(('bypass', 160, 430, TOP))
for k, (x0, x1) in (('abc_a', (1945, 2003)), ('abc_b', (2028, 2086)), ('abc_c', (2111, 2170))):
    labels.append((k, x0, x1, TOP))
for k, c in (('match', 243), ('peak', 2107)):
    labels.append((k + '_top', c - 110, c + 110, BTOP))
    labels.append((k + '_bottom', c - 110, c + 110, BBOT))

out = []
for name, x0, x1, (y0, y1) in labels:
    x0, x1 = int(x0), int(x1)
    m = mask[y0:y1, x0:x1]
    ys, xs = np.where(m > 0.35)
    if len(xs) == 0:
        print('vide', name); continue
    pad = 14
    bx0, bx1 = max(0, xs.min() - pad), min(m.shape[1], xs.max() + pad + 1)
    by0, by1 = max(0, ys.min() - pad), min(m.shape[0], ys.max() + pad + 1)
    mm = m[by0:by1, bx0:bx1]
    # bord du texte anti-crenele : on couvre aussi le liseré (dilatation douce)
    mi = Image.fromarray((mm * 255).astype(np.uint8))
    cover = np.asarray(mi.filter(ImageFilter.MaxFilter(3))).astype(np.float32) / 255
    glow = np.asarray(mi.filter(ImageFilter.GaussianBlur(5))).astype(np.float32) / 255
    h, w = mm.shape
    on = np.zeros((h, w, 4), np.float32)
    a_glow = np.clip(glow * 1.6, 0, 1) * 0.55
    on[..., :3] = 255; on[..., 3] = np.clip(np.maximum(a_glow, cover), 0, 1) * 255
    off = np.zeros((h, w, 4), np.float32)
    bg = plate[y0 + by0:y0 + by1, x0 + bx0:x0 + bx1]
    off[..., :3] = bg * 0.25 + np.array([92, 70, 74]) * 0.75     # texte eteint : gris rouge sombre
    off[..., 3] = cover * 255
    for nm, arr in (('on', on), ('off', off)):
        Image.fromarray(arr.astype(np.uint8), 'RGBA').save(os.path.join(A, 'lbl_%s_%s.png' % (name, nm)))
    out.append((name, (x0 + bx0) / 2, (y0 + by0) / 2, w / 2, h / 2))
    print(name, w, h)

with open(os.path.join(ROOT, 'LayoutLabels.h'), 'w') as f:
    f.write('#pragma once\n// GENERE par tools/skin/make_labels.py : inscriptions des selecteurs et boutons (unites du plugin)\n')
    f.write('#include <juce_graphics/juce_graphics.h>\nnamespace layout\n{\n    struct LabelRect { const char* id; juce::Rectangle<float> r; };\n    const LabelRect labels[] = {\n')
    for name, x, y, w, h in out:
        f.write('        { "%s", { %.2ff, %.2ff, %.2ff, %.2ff } },\n' % (name, x, y, w, h))
    f.write('    };\n}\n')
