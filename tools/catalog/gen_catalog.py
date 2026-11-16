# -*- coding: utf-8 -*-
"""Genere PickupCatalog.h (racine du depot) a partir de catalogue_coilmines.json (sortie de modele.py).
python3 modele.py out && python3 gen_catalog.py out/catalogue_coilmines.json ../../PickupCatalog.h"""
import json, sys
d = json.load(open(sys.argv[1])); P = d['pickups']; ids = [p['id'] for p in P]
def s(x): return '"' + str(x).replace('\\', '\\\\').replace('"', '\\"') + '"'
TYPE = {'HB': 0, 'SC': 0, 'TB': 0, 'TN': 0, 'P90': 0, 'WR': 0, 'EMG': 1, 'FISH': 2, 'COMBO': 3}
POS = {'neck': 0, 'middle': 1, 'bridge': 2}
rows = []
for p in P:
    t = TYPE[p['type']]; ap = p.get('aperture', {'kind': 'cos', 'd_mm': 18})
    v = p.get('voices', [])
    vv = [(x + [0, 0])[:2] for x in v] + [[0, 0]] * (3 - len(v))
    combo = p.get('combo', [None, None])
    ca = ids.index(combo[0]) if combo[0] else -1; cb = ids.index(combo[1]) if combo[1] else -1
    lvl = p.get('level_db_est', 0.0)
    prov = (p.get('prov') or {}).get('L', (p.get('prov') or {}).get('f', 'derived'))
    rows.append('    { %s, %s, %s, %d, %d, %d, %s, %.4ff, %.4ff, %.2ff, %.1ff, %d, %.4ff, %.2ff, %.3ff, %.3ff, {{%.3ff,%.3ff},{%.3ff,%.3ff},{%.3ff,%.3ff}}, %d, %d, %d, %s, %.3ff }' % (
        s(p['id']), s(p['brand']), s(p['model']), p.get('strings', 6), POS[p['pos']], t, s(p['type']),
        p.get('Rdc_k', 0) * 1e3 if t == 0 else 0, p.get('L_H', 0) if t == 0 else 0, p.get('C_self_pF', 0) if t == 0 else 0,
        p.get('Rp_kohm', 0) * 1e3 if t == 0 else 0, 0 if ap['kind'] == 'cos' else 1, ap['d_mm'] / 1000.0, lvl,
        p.get('f_active', 0) * 1000.0, p.get('Q_est', 0), vv[0][0], vv[0][1], vv[1][0], vv[1][1], vv[2][0], vv[2][1], len(v), ca, cb,
        s(prov), p.get('L_rel_unc', 0) or 0))
with open(sys.argv[2], 'w') as f:
    f.write('#pragma once\n// GENERE par tools/catalog/gen_catalog.py a partir du catalogue chiffre (sources et methodes : tools/catalog/).\n')
    f.write('// Ne pas modifier a la main.\nnamespace coil\n{\n')
    f.write('struct PickupDef\n{\n    const char* id; const char* brand; const char* model; int strings; int pos; int kind; const char* type;\n'
            '    float R, L, C, Rp;          // passif : ohms, henrys, farads (pF ici), ohms\n'
            '    int apKind; float apD;      // ouverture : 0 = deux rangees (cos), 1 = fenetre (sinc) ; largeur en m\n'
            '    float levelDb;              // niveau de sortie estime (dB, relatif)\n'
            '    float fAct, qAct;           // actif : frequence du pic (Hz), Q\n'
            '    float voice[3][2]; int numVoices;   // Fishman : pics publies par voix (kHz)\n'
            '    int comboA, comboB;         // configuration combinee (milieu)\n'
            '    const char* provenance; float lUnc;\n};\n\n')
    f.write('static const PickupDef pickups[] =\n{\n' + ',\n'.join(rows) + '\n};\n')
    f.write('static constexpr int numPickups = (int) (sizeof (pickups) / sizeof (pickups[0]));\n')
    f.write('static constexpr int numSources = 2;   // les deux premiers : micros d\'origine (Spira T-407)\n}\n')
print(len(rows), 'micros')
