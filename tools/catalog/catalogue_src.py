# -*- coding: utf-8 -*-
"""Coilmines (NINE HANDS | DSP) - donnees publiees ou mesurees, avec leur source.
Chaque valeur chiffree vient d'une source citee ; tout ce qui manque est calcule par modele.py
(et marque 'estimated'). Aucune valeur n'est inventee ici."""

S = {  # sources
 'GIB490': 'https://www.gibson.com/en-US/p/Pickup/PU490RDB4/PU490RDB4',
 'GIB498': 'https://www.gibson.com/en-US/p/Pickup/PU498TDB4/PU498TDB4',
 'LEMME': 'https://www.planetz.com/wp-content/uploads/2026/01/Pickup_Measuring_Techniques.pdf (H. Lemme, mesures L)',
 'LTSP': 'https://ltspiceusers.ch/threads/resonanzfrequenzen-und-spezifikationen-verschiedener-e-gitarren-pickups.145/',
 'PRESS': 'https://www.pressreader.com/australia/guitarist/20240105/283003994607916',
 'LOLLAR': 'https://music-electronics-forum.com/filedata/fetch?id=869566 (tableau Lollar DCR/L)',
 'PV59': 'catalogue partiel fourni (Fender Pure Vintage 59 : 5.8k, 2.2H) + https://stratocasterdesign.com/index.php/more-rare-special-edition-pickups (AV II 57 mesure 5.85k / 2.25H)',
 'TEXMEX': 'https://manualshive.com/en/manual/fender/1/3981727?page=8 (catalogue Fender)',
 'PV64': 'https://fender.com/parts/pickups-preamps/pure-vintage-64-telecaster-pickup-set/0992234000.html',
 'SHAW': 'https://fender.com/products/shaw-hot-50s-telecaster-pickup-set',
 'WR': 'https://fi.fender.com/products/cunife-wide-range-humbucker',
 'SDJB': 'https://reverb.com/item/51564264-seymour-duncan-sh4-jb-model-humbucker-pickup',
 'SDCHART': 'https://music-electronics-forum.com/filedata/fetch?id=837752 (tableau Seymour Duncan)',
 'SDOLD': 'https://forum.seymourduncan.com/threads/pickup-dcrs-over-the-years.6319761 (ancien tableau Duncan)',
 'SDJAZZ': 'https://zzounds.com/item--SEMSH2?siid=27817',
 'SD6': 'https://zzounds.com/item--SEMSH6',
 'SD6S': 'https://vintageguitar.com/17807/seymour-duncan-adds-six-string-nazgul-sentient-and-pegasus-pickups',
 'SDS7': 'https://reverb.com/item/1077214-seymour-duncan-7-string-sentient-passive-mount-with-uncovered-coils-neck-humbucker-pickup',
 'SDJB7': 'https://www.zzounds.com/pagearea--61/item--SEM7SH4',
 'MEAS_JB': 'https://strat-talk.com/threads/pickup-inductance-database.624727/page-2 (JB 8.09H@120Hz, SH-1n 4.30H@120Hz)',
 'MEAS_SD': 'https://www.tonejourney.com/post/vintage-dimarzio-super-distortion-review (Super D moderne 6.48H)',
 'MEAS_JZ': 'https://guitarnuts2.proboards.com/thread/8032 (micro manche mesure 3,9 H ; exemplaire atelier 4,255 H)',
 'MEAS_BW': 'https://guitarnuts2.proboards.com/thread/9890 (chevalet mesure : 16,6 k, 6,891 H, Q 2,02 a 1 kHz)',
 'DMSD': 'https://dimarzio.com/pickups/high-power/super-distortion',
 'DMPAF': 'https://www.gak.co.uk/en/dimarzio-dp103cr-paf-36th-anniversary-pickup-cream/96966',
 'DMEVO': 'https://www.gak.co.uk/en/dimarzio-dp158-evolution-neck-cream/97086',
 'DMTZ': 'https://www.dimarzio.com/pickups/high-power/tone-zone?v=21138',
 'DMAN': 'https://www.zzounds.com/item--DIMDP193',
 'DMDA': 'https://long-mcquade.com/21605/Guitars/Guitar-Accessories-Parts-Tools/DiMarzio/D-Activator-F-Spaced-Bridge-Pickup-Purple.htm',
 'DMLF': 'https://zzounds.com/item--DIMDP227',
 'EMG': 'https://www.emgpickups.com/pub/media/Mageants/7/h/7h_b2450230-0270rb.pdf',
 'EMG7': 'https://www.emgpickups.com/pub/media/Mageants/6/0/60-7_81-7_85-7_0230-0130rc.pdf',
 'EMG707': 'https://www.zikinf.com/manuels/emg-707-instruction-de-montage-en-29250.pdf',
 'FMOD6': 'https://www.americanmusical.com/p/fishman-fluence-modern-hb-6-3-voices-set-blk-plas',
 'FMODC': 'https://www.americanmusical.com/p/fishman-fluence-modern-hb6-3voices-ceramic-blk-pl',
 'FMOD7': 'https://www.americanmusical.com/p/fishman-fluence-modern-hb7-3voices-set-black-plst',
 'FCLA': 'https://zzounds.com/item--FSMCHBSR2',
 'FTH': 'https://www.fishman.com/?p=33552 (Tim Henson)',
 'BKAF': 'https://www.bareknucklepickups.co.uk/pickup/humbucker/aftermath',
 'BKJG': 'https://www.bareknucklepickups.co.uk/pickup/humbucker/juggernaut',
 'BKJGN': 'https://www.bareknucklepickups.co.uk/pickup/p90/juggernaut',
 'BKNB': 'https://www.bareknucklepickups.co.uk/pickup/tele/nailbomb',
 'BKPK': 'https://www.bareknucklepickups.co.uk/painkiller',
 'BKWP': 'https://www.bareknucklepickups.co.uk/pickup/tele/warpig',
 'BKRG': 'https://italy.dijkmansmuziek.eu/products/bare-knuckle-ragnarok-gold-tiger-set',
 'BKAF7': 'https://www.pitbullaudio.com/bare-knuckle-aftermath-7-string-calibrated-humbucker-set-aged-nickel-radiator-covers-nickel-screws.html (7 cordes : 14,7 k / 11,5 k)',
 'BKJG7': 'https://www.pitbullaudio.com/bare-knuckle-juggernaut-7-string-calibrated-humbucker-set-burnt-chrome-battleworn-covers.html (7 cordes : 13,3 k / 8,9 k)',
 'BKPK7': 'https://www.pitbullaudio.com/bare-knuckle-painkiller-7-string-open-humbucker-bridge-position-50mm-short-leg-cream-coil.html (7 cordes : 15,6 k / 13,1 k)',
 'BK7SAME': 'Bare Knuckle publie la meme DCR pour les versions 6 et 7 cordes (Aftermath, Juggernaut, Painkiller verifies) : valeur 6 cordes reprise',
 'SPIRA': 'https://www.kirstein.de/en/Electric-Guitars/Metal-Guitars/Spira-T-407-Satin-Black.html + https://terrycartermusicstore.com/products/spira-t-407-mbk-solid-body-black-t-style-7-string-electric-guitar (Villain ceramique, ~12k)',
}

# type : HB humbucker passif, SC simple Strat, TB Tele chevalet (plaque acier), TN Tele manche (capot), P90, WR Wide Range,
#        EMG actif, FISH actif Fishman
# champs : id, marque, modele, cordes, position, type, aimant, Rdc_k, L_H (mesure/officielle), f_unloaded_kHz (pic Duncan),
#          mV (sortie DiMarzio), Vstring (EMG), f_active (EMG), voices (Fishman), covered, sources, note
P = []
def add(**k): P.append(k)

# --- source : la guitare de l'utilisateur
add(id='SRC-SPIRA-B', brand='Spira', model='Villain (T-407)', strings=7, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=12.0,
    src=['SPIRA'], note='Valeur commerciale « 12k » : a mesurer au multimetre ; inductance inconnue (estimee).', source_pickup=True)
add(id='SRC-SPIRA-N', brand='Spira', model='Villain (T-407)', strings=7, pos='neck', type='HB', magnet='Ceramic', Rdc_k=12.0,
    src=['SPIRA'], note='Meme reference annoncee que le chevalet ; valeur reelle probablement plus basse au manche : a mesurer.', source_pickup=True)

# --- Gibson
add(id='PM-001', brand='Gibson', model='490R Modern Classic', strings=6, pos='neck', type='HB', magnet='Alnico 2', Rdc_k=8.0, L_H=4.2, L_kind='measured', covered=True, src=['GIB490', 'LEMME'])
add(id='PM-002', brand='Gibson', model='498T Hot Alnico', strings=6, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=14.2, L_H=8.0, L_kind='measured', covered=True, src=['GIB498', 'LEMME'])
add(id='PM-003', brand='Gibson', model='490R + 498T (milieu, parallele)', strings=6, pos='middle', type='COMBO', combo=['PM-001', 'PM-002'], src=['GIB490', 'GIB498'],
    note='Configuration combinee : deux micros en parallele, calculee a partir de PM-001 et PM-002.')
add(id='PM-004', brand='Gibson', model='P-90 Soapbar', strings=6, pos='neck', type='P90', magnet='Alnico 5', Rdc_k=7.8, src=['LTSP'],
    note='DCR Gibson P-90 : 7.8 a 9.35k selon les series ; bas de fourchette retenu au manche.')
add(id='PM-005', brand='Gibson', model='P-90 Soapbar', strings=6, pos='bridge', type='P90', magnet='Alnico 5', Rdc_k=8.6, src=['LTSP'],
    note='Milieu de la fourchette 7.8 a 9.35k.')
add(id='PM-055', brand='Gibson', model='Burstbucker Pro (Rhythm)', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=7.8, covered=False, src=['PRESS'])
add(id='PM-056', brand='Gibson', model="'57 Classic", strings=6, pos='neck', type='HB', magnet='Alnico 2', Rdc_k=7.8, covered=True, src=['LTSP'],
    note='DCR 7.44 a 8.5k selon les exemplaires.')

# --- Fender
for i, pos in zip(('006', '007', '008'), ('neck', 'middle', 'bridge')):
    add(id='PM-' + i, brand='Fender', model="Pure Vintage '59 Strat", strings=6, pos=pos, type='SC', magnet='Alnico 5', Rdc_k=5.8, L_H=2.2, L_kind='official', src=['PV59'])
add(id='PM-009', brand='Fender', model='Tex-Mex Strat', strings=6, pos='neck', type='SC', magnet='Alnico 5', Rdc_k=6.4, L_H=2.75, L_kind='official', src=['TEXMEX'])
add(id='PM-010', brand='Fender', model='Tex-Mex Strat', strings=6, pos='middle', type='SC', magnet='Alnico 5', Rdc_k=6.4, L_H=2.75, L_kind='official', src=['TEXMEX'])
add(id='PM-011', brand='Fender', model='Tex-Mex Strat', strings=6, pos='bridge', type='SC', magnet='Alnico 5', Rdc_k=7.4, L_H=3.7, L_kind='official', src=['TEXMEX'])
add(id='PM-012', brand='Fender', model="Pure Vintage '64 Tele", strings=6, pos='neck', type='TN', magnet='Alnico 5', Rdc_k=7.4, L_H=2.1, L_kind='official', src=['PV64'])
add(id='PM-013', brand='Fender', model="Pure Vintage '64 Tele", strings=6, pos='bridge', type='TB', magnet='Alnico 5', Rdc_k=6.0, L_H=2.8, L_kind='official', src=['PV64'])
add(id='PM-014', brand='Fender', model="Shaw Hot 50's Tele", strings=6, pos='neck', type='TN', magnet='Alnico 5', Rdc_k=8.0, L_H=3.16, L_kind='official', src=['SHAW'])
add(id='PM-015', brand='Fender', model="Shaw Hot 50's Tele", strings=6, pos='bridge', type='TB', magnet='Alnico 5', Rdc_k=7.7, L_H=4.03, L_kind='official', src=['SHAW'])
add(id='PM-057', brand='Fender', model='CuNiFe Wide Range', strings=6, pos='bridge', type='WR', magnet='CuNiFe', Rdc_k=10.9, L_H=5.3, L_kind='official', covered=True, src=['WR'],
    note='DCR officielle 10.58 a 11.24k : milieu retenu.')

# --- Seymour Duncan (pic de resonance publie = resonance propre quasi a vide, voir modele.py)
add(id='PM-016', brand='Seymour Duncan', model='JB SH-4', strings=6, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=16.4, f0_k=5.5, L_H=8.09, L_kind='measured', src=['SDJB', 'MEAS_JB'])
add(id='PM-017', brand='Seymour Duncan', model='Jazz SH-2n', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=7.72, f0_k=8.0, L_H=3.90, L_kind='measured', src=['SDJAZZ', 'MEAS_JZ'])
add(id='PM-018', brand='Seymour Duncan', model="'59 SH-1n", strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=7.43, f0_k=6.8, L_H=4.30, L_kind='measured', src=['SDOLD', 'MEAS_JB'])
add(id='PM-019', brand='Seymour Duncan', model='Distortion SH-6b', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=16.6, f0_k=5.5, src=['SD6'])
add(id='PM-020', brand='Seymour Duncan', model='Nazgul', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=13.6, f0_k=4.75, src=['SD6S'])
add(id='PM-021', brand='Seymour Duncan', model='Sentient', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=7.74, f0_k=6.53, src=['SD6S'])
add(id='PM-022', brand='Seymour Duncan', model='Nazgul 7', strings=7, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=16.52, f0_k=4.28, src=['SDCHART'])
add(id='PM-023', brand='Seymour Duncan', model='Sentient 7', strings=7, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=9.2, f0_k=5.57, src=['SDS7', 'SDCHART'])
add(id='PM-024', brand='Seymour Duncan', model='Pegasus 7', strings=7, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=14.92, f0_k=4.44, src=['SDCHART'])
add(id='PM-025', brand='Seymour Duncan', model='Black Winter', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=16.6, L_H=6.891, L_kind='measured', src=['SDCHART', 'MEAS_BW'],
    note='Inductance mesuree 6,89 H (Q 2,02 a 1 kHz) : remplace la valeur deduite du pic publie, trop basse.')
add(id='PM-058', brand='Seymour Duncan', model='JB 7', strings=7, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=16.4, f0_k=5.5, src=['SDJB7'],
    note='Le revendeur reprend les valeurs de la version 6 cordes : a confirmer par Seymour Duncan.')

# --- DiMarzio (sortie en mV publiee : niveau relatif reel dans la marque)
add(id='PM-026', brand='DiMarzio', model='Super Distortion DP100', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=13.68, mV=425, L_H=6.48, L_kind='measured', src=['DMSD', 'MEAS_SD'])
add(id='PM-027', brand='DiMarzio', model='PAF 36th Anniversary DP103', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=7.31, mV=250, src=['DMPAF'])
add(id='PM-028', brand='DiMarzio', model='Evolution Neck DP158', strings=6, pos='neck', type='HB', magnet='Ceramic', Rdc_k=13.04, mV=294, src=['DMEVO'])
add(id='PM-029', brand='DiMarzio', model='The Tone Zone DP155', strings=6, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=17.31, mV=375, src=['DMTZ'])
add(id='PM-030', brand='DiMarzio', model='Air Norton DP193', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=12.58, mV=270, src=['DMAN'],
    note='Structure « Air » : moins d\'acier dans le circuit, inductance probablement plus basse que l\'estimation par la DCR.')
add(id='PM-031', brand='DiMarzio', model='D Activator Bridge DP220', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=11.41, mV=470, src=['DMDA'])
add(id='PM-032', brand='DiMarzio', model='LiquiFire DP227', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=10.75, mV=300, src=['DMLF'])

# --- EMG (actifs : frequence de resonance et tension publiees, impedance de sortie 10k : la charge ne compte plus)
for i, m, f, v, n, srcs in (('033', '81', 1.63, 3.00, 6, 'EMG'), ('034', '85', 1.87, 3.10, 6, 'EMG'), ('035', '60', 2.20, 3.00, 6, 'EMG'),
                            ('036', '81-7', 1.45, 2.00, 7, 'EMG7'), ('037', '85-7', 1.87, 3.10, 7, 'EMG7'), ('038', '707', 1.91, 2.00, 7, 'EMG707')):
    add(id='PM-' + i, brand='EMG', model=m, strings=n, pos='bridge' if m.startswith('81') else 'neck', type='EMG', f_active=f, Vstring=v, src=[srcs])

# --- Fishman Fluence (pics publies par voix)
add(id='PM-039', brand='Fishman', model='Fluence Modern Ceramic', strings=6, pos='bridge', type='FISH', voices=[[0.63], [1.8], [4.5]], src=['FMODC'])
add(id='PM-040', brand='Fishman', model='Fluence Modern Alnico', strings=6, pos='neck', type='FISH', voices=[[0.65], [0.42, 8.0], [4.7]], src=['FMOD6'])
add(id='PM-041', brand='Fishman', model='Fluence Modern Ceramic 7', strings=7, pos='bridge', type='FISH', voices=[[0.72], [1.3], [4.5]], src=['FMOD7'])
add(id='PM-042', brand='Fishman', model='Fluence Modern Alnico 7', strings=7, pos='neck', type='FISH', voices=[[0.63], [0.55, 8.0], [4.7]], src=['FMOD7'])
add(id='PM-043', brand='Fishman', model='Fluence Classic Humbucker', strings=6, pos='neck', type='FISH', voices=[[2.6], [0.35, 4.5], [5.0]], src=['FCLA'])
add(id='PM-044', brand='Fishman', model='Fluence Classic Humbucker', strings=6, pos='bridge', type='FISH', voices=[[2.25], [1.6], [4.0]], src=['FCLA'])
add(id='PM-045', brand='Fishman', model='Fluence Tim Henson (bridge)', strings=6, pos='bridge', type='FISH', voices=[[1.65], [0.48, 2.3], [6.0]], src=['FTH'])

# --- Bare Knuckle (seule la DCR est publiee)
add(id='PM-046', brand='Bare Knuckle', model='Aftermath', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=14.7, src=['BKAF'])
add(id='PM-047', brand='Bare Knuckle', model='Aftermath', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=11.5, src=['BKAF'])
add(id='PM-048', brand='Bare Knuckle', model='Juggernaut', strings=6, pos='bridge', type='HB', magnet='Alnico 5 + Ceramic', Rdc_k=13.3, src=['BKJG'])
add(id='PM-049', brand='Bare Knuckle', model='Juggernaut', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=8.9, src=['BKJGN'])
add(id='PM-050', brand='Bare Knuckle', model='Nailbomb', strings=6, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=15.7, src=['BKNB'])
add(id='PM-051', brand='Bare Knuckle', model='Nailbomb', strings=6, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=9.8, src=['BKNB'])
add(id='PM-052', brand='Bare Knuckle', model='Painkiller', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=15.6, src=['BKPK'])
add(id='PM-053', brand='Bare Knuckle', model='Warpig', strings=6, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=21.5, src=['BKWP'])
add(id='PM-054', brand='Bare Knuckle', model='Ragnarok', strings=6, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=19.0, src=['BKRG'])
add(id='PM-059', brand='Bare Knuckle', model='Painkiller', strings=6, pos='neck', type='HB', magnet='Ceramic', Rdc_k=13.1, src=['BKPK7', 'BK7SAME'])
# --- Bare Knuckle 7 cordes (DCR publiees, identiques aux versions 6 cordes)
add(id='PM-060', brand='Bare Knuckle', model='Aftermath 7', strings=7, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=14.7, src=['BKAF7'])
add(id='PM-061', brand='Bare Knuckle', model='Aftermath 7', strings=7, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=11.5, src=['BKAF7'])
add(id='PM-062', brand='Bare Knuckle', model='Juggernaut 7', strings=7, pos='bridge', type='HB', magnet='Alnico 5 + Ceramic', Rdc_k=13.3, src=['BKJG7'])
add(id='PM-063', brand='Bare Knuckle', model='Juggernaut 7', strings=7, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=8.9, src=['BKJG7'])
add(id='PM-064', brand='Bare Knuckle', model='Nailbomb 7', strings=7, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=15.7, src=['BKNB', 'BK7SAME'])
add(id='PM-065', brand='Bare Knuckle', model='Nailbomb 7', strings=7, pos='neck', type='HB', magnet='Alnico 5', Rdc_k=9.8, src=['BKNB', 'BK7SAME'])
add(id='PM-066', brand='Bare Knuckle', model='Painkiller 7', strings=7, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=15.6, src=['BKPK7'])
add(id='PM-067', brand='Bare Knuckle', model='Painkiller 7', strings=7, pos='neck', type='HB', magnet='Ceramic', Rdc_k=13.1, src=['BKPK7'])
add(id='PM-068', brand='Bare Knuckle', model='Warpig 7', strings=7, pos='bridge', type='HB', magnet='Alnico 5', Rdc_k=21.5, src=['BKWP', 'BK7SAME'])
add(id='PM-069', brand='Bare Knuckle', model='Ragnarok 7', strings=7, pos='bridge', type='HB', magnet='Ceramic', Rdc_k=19.0, src=['BKRG', 'BK7SAME'])

# points de calage de la loi L(R) : humbuckers passifs dont L est mesuree (avec la DCR correspondante)
CAL_HB = [  # (R kOhm, L H, source)
 (16.4, 8.09, 'MEAS_JB'), (16.2, 8.54, 'https://bedlamguitars.wordpress.com/technical-info/pickup-inductance/'),
 (7.43, 4.30, 'MEAS_JB'), (13.68, 6.48, 'MEAS_SD'), (14.0, 9.35, 'https://bedlamguitars.wordpress.com/technical-info/pickup-inductance/'),
 (8.0, 4.2, 'LEMME'), (14.2, 8.0, 'LEMME'), (11.96, 6.2, 'https://www.sweetwater.com/used/listings/407936'),
 (8.88, 5.75, 'https://forums.prsguitars.com/threads/prs-se-humbuckers-specs-and-resonance-curve-comparison.51736/'),
 (8.25, 5.35, 'https://forums.prsguitars.com/threads/prs-se-humbuckers-specs-and-resonance-curve-comparison.51736/'),
 (9.58, 5.56, 'LOLLAR'),
]
CAL_P90 = [(8.2, 6.5), (9.15, 7.4), (7.1, 5.36), (7.4, 5.66), (7.8, 5.9), (9.45, 8.65), (8.73, 7.01)]   # LOLLAR
CAL_DUNCAN_C = [(5.5, 8.09), (6.8, 4.30)]   # (pic Duncan kHz, L mesuree H) : JB, SH-1n
