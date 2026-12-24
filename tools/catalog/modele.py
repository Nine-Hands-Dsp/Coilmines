# -*- coding: utf-8 -*-
"""Coilmines - calcul des donnees manquantes et des reponses chargees (guitare de l'utilisateur).
Sorties : catalogue_coilmines.json / .csv, courbes PNG, resume.txt"""
import json, csv, math, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from catalogue_src import P, S, CAL_HB, CAL_P90, CAL_DUNCAN_C

OUT = sys.argv[1] if len(sys.argv) > 1 else 'out'
os.makedirs(OUT, exist_ok=True)
TAU = 2 * math.pi

# ---------------------------------------------------------------- 1. charge reelle de la guitare (Spira T-407)
POT_VOL, POT_TONE, R_IN = 500e3, 500e3, 1e6       # potards estimes (HH ceramique) ; entree Hi-Z SSL 18 supposee 1 MOhm
C_CABLE = 300e-12                                  # 3 m de cable a ~100 pF/m (estime)
R_LOAD = 1 / (1 / POT_VOL + 1 / POT_TONE + 1 / R_IN)

# ---------------------------------------------------------------- 2. lois de calage
# a) capacite propre deduite des pics Duncan et des L mesurees : C = 1 / ((2 pi f)^2 L)
c_vals = [1 / ((TAU * f * 1e3) ** 2 * L) for f, L in CAL_DUNCAN_C]
C_HB = float(np.mean(c_vals)); C_HB_REL = max(0.15, float(np.std(c_vals) / C_HB + 0.10))
# b) loi puissance L = a R^b (humbuckers passifs), intervalle de prediction a 1 sigma en log
def fit(pairs):
    R = np.log([p[0] for p in pairs]); L = np.log([p[1] for p in pairs])
    b, a = np.polyfit(R, L, 1); res = L - (a + b * R)
    return float(np.exp(a)), float(b), float(np.std(res, ddof=2))
A_HB, B_HB, SIG_HB = fit(CAL_HB)
A_P90, B_P90, SIG_P90 = fit(CAL_P90)

# ---------------------------------------------------------------- 3. hypotheses de construction (estimees, a calibrer)
C_SELF = {'HB': C_HB, 'SC': 110e-12, 'TB': 120e-12, 'TN': 120e-12, 'P90': 120e-12, 'WR': 130e-12}
# pertes par courants de Foucault, en resistance parallele (v1.2, voir MODELE_SCIENTIFIQUE §2) :
#  humbucker ouvert alnico 700 k (Sulzer : 875 k ajustes sur un humbucker mesure) ; ouvert ceramique 550 k (poles et barre
#  d'acier) ; capote maillechort 300 k (Lemme, plage 150-470 k des modeles SPICE) ; Strat alnico 1,5 M (Lawing : Q a vide
#  5,9, 2,5 avec un potard de 250 k, retrouves par le modele avec le cable) ; Tele chevalet (plaque d'acier) 400 k ;
#  Tele manche capote 300 k ; P-90 400 k ; Wide Range (capot) 300 k
RP = {'HB': 700e3, 'HBcer': 550e3, 'HBc': 300e3, 'SC': 1.5e6, 'TB': 1.5e6, 'TN': 300e3, 'P90': 400e3, 'WR': 300e3}
APERT = {'HB': ('cos', 0.018), 'WR': ('cos', 0.018), 'SC': ('sinc', 0.012), 'TB': ('sinc', 0.014), 'TN': ('sinc', 0.012), 'P90': ('sinc', 0.016),
         'EMG': ('cos', 0.018), 'FISH': ('cos', 0.018)}
MAG_DB = {'Ceramic': 0.0, 'Alnico 5': -0.8, 'Alnico 5 + Ceramic': -0.4, 'Alnico 2': -2.0, 'CuNiFe': -1.5}    # ecart de flux estime

f = np.logspace(np.log10(20), np.log10(20000), 1200)

def passive_H(R, L, C, Rp, Rl=R_LOAD, Cc=C_CABLE):
    s = 1j * TAU * f
    Zl = 1 / (1 / Rl + s * (C + Cc))
    ZL = s * L * Rp / (s * L + Rp)
    return Zl / (R + ZL + Zl)

def lp2(fpk, Q):
    f0 = fpk / math.sqrt(1 - 1 / (2 * Q * Q))          # la frequence publiee est celle du pic
    s = 1j * f / f0
    return 1 / (s * s + s / Q + 1)

def bell(fc, gain_db, Q):
    s = 1j * f / fc; A = 10 ** (gain_db / 40)
    return (s * s + s * A / Q + 1) / (s * s + s / (A * Q) + 1)

# ---------------------------------------------------------------- 4. ouverture du micro (effet humbucker / simple bobinage)
SCALE = 26.5 * 0.0254                                   # Spira T-407
F_OPEN = [51.91, 77.78, 103.83, 138.59, 185.00, 233.08, 311.13]   # Drop G#
V = [2 * SCALE * f0 for f0 in F_OPEN]                   # vitesse de l'onde sur chaque corde (constante sur toute la corde)
HB_COIL_W = 0.012
def aperture(kind, d):
    acc = np.zeros_like(f)
    for v in V:
        x = math.pi * f * d / v
        # humbucker : deux bobines a d d'entraxe, chacune avec sa propre fenetre de 12 mm ; simple bobinage : une fenetre
        a = np.cos(x) * np.sinc(math.pi * f * HB_COIL_W / v / math.pi) if kind == 'cos' else np.sinc(x / math.pi)
        acc += a ** 2
    return np.sqrt(acc / len(V))                        # moyenne en puissance sur les 7 cordes

# ---------------------------------------------------------------- 5. estimation de chaque micro
def estimate(p):
    t = p['type']; e = dict(p); prov = {}
    if t in ('HB', 'SC', 'TB', 'TN', 'P90', 'WR'):
        prov['Rdc'] = 'official_spec'
        C = C_SELF[t]; cprov = 'estimated'
        if p.get('L_H'):
            L = p['L_H']; prov['L'] = p.get('L_kind', 'official_spec'); Lrel = 0.06 if prov['L'] == 'measured' else 0.10
            if p.get('f0_k'):
                C = 1 / ((TAU * p['f0_k'] * 1e3) ** 2 * L); cprov = 'derived'
        elif p.get('f0_k'):
            L = 1 / ((TAU * p['f0_k'] * 1e3) ** 2 * C); prov['L'] = 'derived'; Lrel = C_HB_REL
        else:
            a, b, sg = (A_P90, B_P90, SIG_P90) if t == 'P90' else (A_HB, B_HB, SIG_HB)
            L = a * p['Rdc_k'] ** b; prov['L'] = 'estimated'; Lrel = math.expm1(sg)
        rp = RP['HBc'] if (t == 'HB' and p.get('covered')) else (RP['HBcer'] if (t == 'HB' and 'Ceramic' in p.get('magnet', '')) else RP[t])
        H = passive_H(p['Rdc_k'] * 1e3, L, C, rp)
        lvl = 10 * math.log10(L / 6.0) + MAG_DB.get(p.get('magnet', ''), -0.8)
        if p.get('mV'): lvl = 20 * math.log10(p['mV'] / 425) + 10 * math.log10(6.48 / 6.0)   # ancre : Super Distortion
        e.update(L_H=round(L, 3), L_rel_unc=round(Lrel, 3), C_self_pF=round(C * 1e12, 1), C_prov=cprov, Rp_kohm=rp / 1e3, Rp_prov='estimated',
                 f_self_kHz=round(1 / (TAU * math.sqrt(L * C)) / 1e3, 2))
        e['level_db_est'] = round(lvl, 1)
    elif t == 'EMG':
        H = lp2(p['f_active'] * 1e3, 1.1) * 10 ** (20 * math.log10(p['Vstring'] / 3.0) / 20)
        e.update(Q_est=1.1, level_db_est=round(20 * math.log10(p['Vstring'] / 3.0) + 6.0, 1))
        prov['f'] = 'official_spec'
    elif t == 'FISH':
        Hs = []
        for v in p['voices']:
            # pic < 1.2 kHz : bosse de mediums (voix actives « metal ») + coupure douce estimee a 6 kHz ;
            # pic >= 1.2 kHz : resonance de type micro passif ; deux pics : bosse grave + resonance haute
            pk = [x * 1e3 for x in v]
            if len(pk) == 1 and pk[0] < 1200: Hs.append(lp2(6000, 0.75) * bell(pk[0], 6.0, 0.9))
            elif len(pk) == 1: Hs.append(lp2(pk[0], 1.3))
            else: Hs.append(lp2(pk[1], 1.0) * bell(pk[0], 5.0, 0.8))
        H = Hs[0]; e['voices_H'] = Hs; e.update(Q_est=1.3, level_db_est=4.0)
        prov['f'] = 'official_spec'
    else:
        return e
    kind, d = APERT[t]; e['aperture'] = {'kind': kind, 'd_mm': d * 1e3}
    e['H'] = H; e['prov'] = prov
    m = 20 * np.log10(np.abs(H)); i = int(np.argmax(m))
    e['peak_loaded_Hz'] = round(float(f[i])); e['peak_loaded_dB'] = round(float(m[i] - m[0]), 2)
    k = np.where((f > f[i]) & (m < m[0] - 3))[0]
    e['f_minus3_Hz'] = round(float(f[k[0]])) if len(k) else None
    return e

E = {p['id']: estimate(p) for p in P}
# combinaison 490R + 498T en parallele (meme emf supposee pour les deux micros)
def combo(ids):
    s = 1j * TAU * f; Ytot = 0
    for i in ids:
        e = E[i]; Z = e['Rdc_k'] * 1e3 + s * e['L_H'] * e['Rp_kohm'] * 1e3 / (s * e['L_H'] + e['Rp_kohm'] * 1e3); Ytot = Ytot + 1 / Z
    Cs = sum(E[i]['C_self_pF'] for i in ids) * 1e-12
    Yl = 1 / R_LOAD + s * (Cs + C_CABLE)
    return Ytot / (Ytot + Yl)
for p in P:
    if p['type'] == 'COMBO':
        e = E[p['id']]; e['H'] = combo(p['combo']); m = 20 * np.log10(np.abs(e['H'])); i = int(np.argmax(m))
        e['peak_loaded_Hz'] = round(float(f[i])); e['peak_loaded_dB'] = round(float(m[i] - m[0]), 2); e['aperture'] = {'kind': 'cos', 'd_mm': 18}
        e['prov'] = {'combo': 'derived'}

# ---------------------------------------------------------------- 6. transfert source -> cible (exemple : Spira chevalet -> chaque cible)
SRC = E['SRC-SPIRA-B']
A_src = aperture('cos', 0.018)
def transfer(tid, lim_db=10.0):
    t = E[tid]; Ht = t['H']
    At = aperture(t['aperture']['kind'], t['aperture']['d_mm'] / 1e3)
    ar = At / np.maximum(A_src, 1e-6); ar = np.minimum(ar, 10 ** (lim_db / 20))      # creux de l'humbucker source : correction limitee
    T = Ht / SRC['H'] * ar
    g = 20 * np.log10(np.abs(T)); LIM = 18.0                               # plafond doux du gain correctif (+18 dB)
    g2 = np.where(g > 0, LIM * np.tanh(g / LIM), g)
    return T * 10 ** ((g2 - g) / 20)

# ---------------------------------------------------------------- 7. sorties
def clean(e):
    return {k: v for k, v in e.items() if k not in ('H', 'voices_H')}
rows = [clean(E[p['id']]) for p in P]
meta = dict(version='coilmines-catalogue-1.0', date='2026-11-16',
            context=dict(guitar='Spira T-407 (7 cordes, 26.5", Drop G#)', R_load_ohm=round(R_LOAD), C_cable_pF=C_CABLE * 1e12,
                         hypotheses='potards 500k/500k et entree Hi-Z 1 MOhm supposes ; cable 3 m ; a remplacer par les mesures'),
            laws=dict(C_self_HB_pF=round(C_HB * 1e12, 1), C_self_rel_unc=round(C_HB_REL, 2),
                      L_vs_R_HB=f'L = {A_HB:.4f} * R_k^{B_HB:.3f}  (sigma log {SIG_HB:.3f}, {len(CAL_HB)} points)',
                      L_vs_R_P90=f'L = {A_P90:.4f} * R_k^{B_P90:.3f}  (sigma log {SIG_P90:.3f}, {len(CAL_P90)} points)'),
            provenance_codes=['measured', 'official_spec', 'derived', 'estimated'], sources=S)
json.dump(dict(meta=meta, pickups=rows), open(os.path.join(OUT, 'catalogue_coilmines.json'), 'w'), indent=1, ensure_ascii=False)
cols = ['id', 'brand', 'model', 'strings', 'pos', 'type', 'magnet', 'Rdc_k', 'L_H', 'L_rel_unc', 'C_self_pF', 'Rp_kohm', 'f_self_kHz', 'f0_k', 'mV',
        'f_active', 'Vstring', 'peak_loaded_Hz', 'peak_loaded_dB', 'f_minus3_Hz', 'level_db_est', 'note']
with open(os.path.join(OUT, 'catalogue_coilmines.csv'), 'w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh); w.writerow(cols + ['provenance', 'sources'])
    for r in rows:
        w.writerow([r.get(c, '') for c in cols] + [json.dumps(r.get('prov', {})), ' | '.join(S.get(s, s) for s in r.get('src', []))])

with open(os.path.join(OUT, 'resume.txt'), 'w') as fh:
    fh.write(f'Charge guitare {R_LOAD/1e3:.0f} kOhm, cable {C_CABLE*1e12:.0f} pF\n')
    fh.write(f'C propre HB deduite = {C_HB*1e12:.1f} pF (+/- {C_HB_REL*100:.0f} %) ; pics Duncan -> {[round(c*1e12,1) for c in c_vals]} pF\n')
    fh.write(meta['laws']['L_vs_R_HB'] + '\n' + meta['laws']['L_vs_R_P90'] + '\n\n')
    for r in rows:
        if 'peak_loaded_Hz' in r:
            fh.write(f"{r['id']:<12}{r['brand'][:14]:<15}{r['model'][:30]:<31}{r['pos']:<7} L={r.get('L_H','-')!s:<7} "
                     f"pic {r['peak_loaded_Hz']:>5} Hz {r['peak_loaded_dB']:+5.1f} dB  niv {r.get('level_db_est','-')}\n")
    fh.write('\nOuverture humbucker (d = 18 mm), creux par corde :\n')
    for f0, v in zip(F_OPEN, V): fh.write(f'  corde {f0:7.2f} Hz  v = {v:5.1f} m/s  creux a {v/(2*0.018):6.0f} Hz\n')
np.savez(os.path.join(OUT, 'courbes.npz'), f=f, **{k: E[k]['H'] for k in E if 'H' in E[k]})
print(open(os.path.join(OUT, 'resume.txt')).read())

# ---------------------------------------------------------------- 8. figures
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
plt.rcParams.update({'font.family': 'DejaVu Sans', 'font.size': 10, 'axes.spines.top': False, 'axes.spines.right': False,
                     'axes.edgecolor': '#8a8984', 'axes.labelcolor': '#3d3d3a', 'xtick.color': '#5f5e5a', 'ytick.color': '#5f5e5a'})
SER = ['#2a78d6', '#eb6834', '#1baf7a', '#eda100', '#e87ba4']
def fig(ids, title, fn, transfer_mode=False):
    fg, ax = plt.subplots(figsize=(9, 4.6), dpi=150)
    for c, i in zip(SER, ids):
        y = transfer(i) if transfer_mode else E[i]['H']
        m = 20 * np.log10(np.abs(y)); m -= (m[0] if not transfer_mode else 0)
        lab = f"{E[i]['brand']} {E[i]['model']} ({E[i]['pos']})" if i[:3] != 'SRC' else 'Spira Villain (source, estime)'
        ax.semilogx(f, m, color=c, lw=2, label=lab)
    ax.grid(True, which='major', color='#e6e5e0', lw=0.8); ax.set_xlim(40, 20000)
    ax.set_xlabel('Frequence (Hz)'); ax.set_ylabel('Gain relatif (dB)'); ax.set_title(title, loc='left', fontsize=11, color='#1a1a19')
    ax.legend(frameon=False, fontsize=8, loc='lower left'); fg.tight_layout(); fg.savefig(os.path.join(OUT, fn)); plt.close(fg)
fig(['SRC-SPIRA-B', 'PM-022', 'PM-016', 'PM-026', 'PM-046'], 'Reponses chargees dans la Spira (200 kOhm, 300 pF) - chevalet', 'reponses_chevalet.png')
fig(['PM-022', 'PM-013', 'PM-005', 'PM-008', 'PM-033'], 'Correction appliquee a la DI (Spira chevalet vers cible), ouverture comprise', 'transferts.png', True)
fg, ax = plt.subplots(figsize=(9, 4.0), dpi=150)
for c, (k, d, lab) in zip(SER, [('cos', 0.018, 'Humbucker (2 bobines a 18 mm)'), ('sinc', 0.012, 'Simple bobinage Strat (12 mm)'), ('sinc', 0.016, 'P-90 (16 mm)')]):
    ax.semilogx(f, 20 * np.log10(np.maximum(aperture(k, d), 1e-3)), color=c, lw=2, label=lab)
ax.set_ylim(-24, 2); ax.set_xlim(40, 20000); ax.grid(True, color='#e6e5e0', lw=0.8)
ax.set_xlabel('Frequence (Hz)'); ax.set_ylabel('dB'); ax.set_title('Effet d\'ouverture, moyenne sur les 7 cordes en Drop G# (26,5")', loc='left', fontsize=11)
ax.legend(frameon=False, fontsize=8, loc='lower left'); fg.tight_layout(); fg.savefig(os.path.join(OUT, 'ouverture.png')); plt.close(fg)
