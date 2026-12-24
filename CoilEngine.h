#pragma once
//==============================================================================
// COILMINES (NINE HANDS | DSP) - moteur de modelisation de micros.
//
// La DI de la guitare contient deja le micro d'origine. On applique :
//     T(f) = [H_cible(f) A_cible(f) g_cible] / [H_source(f) A_source(f) g_source]
//   H : reponse electrique du micro charge par la guitare (R_dc + (L // R_p), C propre, potards // entree, cable)
//   A : ouverture du micro sur la corde (humbucker : deux rangees de poles ; simple : fenetre), moyennee sur les cordes
//   g : niveau de sortie relatif
// Le gain correctif est plafonne en douceur (+18 dB) et la correction d'ouverture limitee (+10 dB) ; avec un profil,
// aucune remontee au-dessus de la frequence ou la guitare n'a plus que du bruit. La reponse est realisee en phase minimale (cepstre) et
// appliquee par juce::dsp::Convolution (latence nulle, fondu entre deux reponses).
// Details et sources : tools/catalog/MODELE_SCIENTIFIQUE_COILMINES.md
//==============================================================================
#include <juce_dsp/juce_dsp.h>
#include <complex>
#include <vector>
#include "PickupCatalog.h"

namespace coil
{
using cplx = std::complex<double>;
constexpr double twoPi = 6.283185307179586;

//------------------------------------------------------------------------------
// Charge de la guitare et micros d'origine (valeurs du calibrage)
//------------------------------------------------------------------------------
struct GuitarSetup
{
    double potVol = 500e3, potTone = 500e3, inputZ = 1e6, cableC = 300e-12;   // potards, entree Hi-Z, cable
    double scale = 0.6731;                                                    // diapason (26,5")
    double openStrings[8] = { 51.91, 77.78, 103.83, 138.59, 185.00, 233.08, 311.13, 0 };   // Drop G# (7 cordes)
    int numStrings = 7;
    double boostCeilHz = 20000.0;                                             // au-dela : la DI n'a plus que du bruit (profil)
    bool classic = false;                                                     // moteur 1.9 (comparaison, menu Engine)
    double loadR() const { return 1.0 / (1.0 / potVol + 1.0 / potTone + 1.0 / inputZ); }
};

// Pertes a deux etages (v2.0) : l'inductance d'un micro baisse quand la frequence monte (courants de Foucault dans les pieces
// d'acier). Une part k de L est amortie des wEddy, le reste seulement bien plus haut (wCore). Constantes ajustees sur des
// resonances mesurees a vide et en charge ; elles dependent de la construction, pas du bobinage. k = 0 : une seule resistance R_p.
struct PassiveCoil { double R = 12000, L = 6.68, C = 115.5e-12, Rp = 450e3; double levelDb = 0.5; bool valid = true; double k = 0, wEddy = 0, wCore = 0; };

inline PassiveCoil fromDef (const PickupDef& d)
{
    PassiveCoil c { d.R, d.L, d.C * 1e-12, d.Rp, d.levelDb, true };
    const juce::String t (d.type);
    if (t == "HB" || t == "WR") { c.k = 0.261; c.wEddy = 12219.0; c.wCore = 140064.0 * d.Rp / 625e3; }   // deux rangees de poles en acier
    else if (t == "TB")         { c.k = 0.262; c.wEddy = 60623.0; c.wCore = 1.5e6 / d.L; }               // aimants + plaque
    else                        { c.k = 0.262; c.wEddy = 60623.0; c.wCore = (double) d.Rp / d.L; }       // aimants seuls, capot : R_p du catalogue
    return c;
}

// impedance serie d'un micro passif
inline cplx zSeries (const PassiveCoil& p, double f, bool classic = false)
{
    const cplx s (0.0, twoPi * f);
    if (p.k > 0 && ! classic)
        return p.R + s * p.L * ((1.0 - p.k) / (1.0 + s / p.wCore) + p.k / (1.0 + s / p.wEddy));
    const cplx sL = s * p.L;
    return p.R + sL * p.Rp / (sL + p.Rp);
}

// un ou deux micros passifs en parallele, charges par la guitare
inline cplx passiveH (const PassiveCoil* coils, int n, const GuitarSetup& g, double f)
{
    cplx Y = 0; double Cs = 0;
    for (int i = 0; i < n; ++i) { Y += 1.0 / zSeries (coils[i], f, g.classic); Cs += coils[i].C; }
    const cplx Yl = 1.0 / g.loadR() + cplx (0.0, twoPi * f * (Cs + g.cableC));
    return Y / (Y + Yl);
}

// passe-bas resonant du 2e ordre dont le PIC tombe sur fpk (frequence publiee)
inline cplx lp2 (double fpk, double Q, double f)
{
    const double f0 = fpk / std::sqrt (std::max (1.0e-3, 1.0 - 1.0 / (2.0 * Q * Q)));
    const cplx s (0.0, f / f0);
    return 1.0 / (s * s + s / Q + 1.0);
}
inline cplx bell (double fc, double gainDb, double Q, double f)
{
    const cplx s (0.0, f / fc); const double A = std::pow (10.0, gainDb / 40.0);
    return (s * s + s * A / Q + 1.0) / (s * s + s / (A * Q) + 1.0);
}

// Micro actif a preampli differentiel (v2.0) : deux bobines a faible inductance, chacune dans une entree du preampli a travers
// un condensateur de liaison de 22 nF. La premiere voit 30 k, la seconde 68 k : le grave est resserre sous ~240 Hz et l'aigu
// descend en pente douce (pas de resonance puis chute a -12 dB/oct comme un micro passif), d'ou l'attaque nette dans le grave
// et la clarte sous forte saturation. La resonance publiee fixe l'inductance de chaque modele.
inline cplx differentialActiveH (double fPub, double f)
{
    const double Rc = 4180.0, Ra = 30e3, Rb = 68e3, Cc = 22e-9, Cs = 150e-12;
    const double L = (Ra + Rc) / (twoPi * 1.38 * std::max (400.0, fPub));
    auto path = [&] (double Rin, const cplx& s)
    {
        const cplx zin = Rin + 1.0 / (s * Cc), zl = 1.0 / (s * Cs + 1.0 / zin);
        return zl / (Rc + s * L + zl) * Rin / zin;
    };
    auto h = [&] (double fr) { const cplx s (0.0, twoPi * fr); return 0.5 * (path (Ra, s) + path (Rb, s)) / (1.0 + s / (twoPi * 14000.0)); };
    return h (f) / std::abs (h (650.0));                                     // 0 dB au milieu du plateau
}

inline cplx activeH (const PickupDef& d, int voice, double f, bool classic)
{
    if (d.kind == 1) return classic ? lp2 (d.fAct, d.qAct > 0 ? d.qAct : 1.1, f) : differentialActiveH (d.fAct, f);
    const int v = std::clamp (voice, 0, std::max (0, d.numVoices - 1));
    const double p0 = d.voice[v][0] * 1000.0, p1 = d.voice[v][1] * 1000.0;
    if (p1 > 0) return lp2 (p1, 1.0, f) * bell (p0, 5.0, 0.8, f);           // deux pics : bosse grave + resonance haute
    if (p0 < 1200) return lp2 (6000, 0.75, f) * bell (p0, 6.0, 0.9, f);      // voix « metal » : bosse de mediums
    return lp2 (p0, 1.3, f);
}

// ouverture moyennee en puissance sur les cordes (la vitesse de l'onde est constante sur une corde : v = 2 * diapason * f_vide)
inline double aperture (int kind, double d, const GuitarSetup& g, double f)
{
    double acc = 0;
    for (int i = 0; i < g.numStrings; ++i)
    {
        const double v = 2.0 * g.scale * g.openStrings[i];
        const double x = juce::MathConstants<double>::pi * f * d / v;
        // humbucker : deux bobines a d d'entraxe, chacune avec sa fenetre de 12 mm ; simple bobinage : une fenetre de largeur d
        auto sinc = [] (double u) { return std::abs (u) < 1e-9 ? 1.0 : std::sin (u) / u; };
        const double a = kind == 0 ? std::cos (x) * sinc (juce::MathConstants<double>::pi * f * 0.012 / v) : sinc (x);
        acc += a * a;
    }
    return std::sqrt (acc / std::max (1, g.numStrings));
}

//------------------------------------------------------------------------------
// Ce que voit le micro a une position donnee (une ou deux bobines, passif ou actif)
//------------------------------------------------------------------------------
struct Slot
{
    const PickupDef* defs[2] { nullptr, nullptr };
    PassiveCoil coils[2];
    int n = 0, voice = 0;

    cplx H (const GuitarSetup& g, double f) const
    {
        bool allPassive = true;
        for (int i = 0; i < n; ++i) if (defs[i] != nullptr && defs[i]->kind != 0) allPassive = false;
        if (allPassive) return passiveH (coils, n, g, f);
        cplx sum = 0;      // melange actif / actif ou actif / passif en position milieu : moyenne des reponses
        for (int i = 0; i < n; ++i)
            sum += (defs[i] != nullptr && defs[i]->kind != 0) ? activeH (*defs[i], voice, f, g.classic) : passiveH (&coils[i], 1, g, f);
        return sum / (double) n;
    }
    double A (const GuitarSetup& g, double f) const
    {
        double acc = 0;
        for (int i = 0; i < n; ++i) acc += defs[i] != nullptr ? aperture (defs[i]->apKind, defs[i]->apD, g, f) : aperture (0, 0.018, g, f);
        return acc / (double) std::max (1, n);
    }
    double levelDb() const
    {
        double acc = 0;
        for (int i = 0; i < n; ++i) acc += defs[i] != nullptr ? defs[i]->levelDb : coils[i].levelDb;
        return acc / (double) std::max (1, n);
    }
};

//------------------------------------------------------------------------------
// Aimant et hauteur du micro (v2.0)
// Le flux dans la bobine depend de la distance corde - micro par une courbe, pas une droite : la corde qui s'approche compte
// plus que la corde qui s'eloigne. La deformation nait donc du MOUVEMENT de la corde (l'integrale du signal), avant la bobine :
// elle epaissit les notes graves jouees fort et s'efface avec la note. Courbe et constantes d'apres des mesures publiees de
// trois constructions (simple bobinage, double, double a lames).
//------------------------------------------------------------------------------
struct FluxCurve
{
    double Leq = 9.86, req = 1.34;                                           // mm
    double F (double y) const { return (y + Leq) / std::cbrt (req * req + (y + Leq) * (y + Leq)) - y / std::cbrt (req * req + y * y); }
    double slope (double y) const { const double h = 1e-4; return (F (y + h) - F (y - h)) / (2.0 * h); }
};
inline FluxCurve fluxFor (const Slot& s)
{
    FluxCurve c; double L = 0, r = 0; int n = 0;
    for (int i = 0; i < s.n; ++i)
    {
        FluxCurve k;
        if (s.defs[i] != nullptr)
        {
            const juce::String t (s.defs[i]->type);
            if (t == "SC" || t == "TB" || t == "TN" || t == "P90") k = { 12.98, 2.77 };
            else if (t == "EMG" || t == "FISH") k = { 13.11, 1.88 };
        }
        L += k.Leq; r += k.req; ++n;
    }
    if (n > 0) { c.Leq = L / n; c.req = r / n; }
    return c;
}
constexpr double restGapMm = 3.0;                                            // hauteur de reglage du micro d'origine
inline double gapFor (double magnet) { return restGapMm * std::pow (0.6, std::clamp (magnet, -1.0, 1.0)); }     // +1 : 1,8 mm, -1 : 5 mm
inline double gapLevelDb (const Slot& dst, double magnet)
{
    const auto c = fluxFor (dst);
    return 20.0 * std::log10 (c.slope (gapFor (magnet)) / c.slope (restGapMm));
}

// Table : mouvement de la corde (mm, deduit du signal du micro d'origine) -> ecart de flux ajoute par le micro cible (mm equiv.)
struct FluxTable
{
    static constexpr int size = 1024;
    static constexpr float range = 1.6f;                                     // +/- mm
    float v[size + 2] {}; bool active = false;

    void build (const Slot& src, const Slot& dst, double magnet, double morph)
    {
        const auto cs = fluxFor (src), cd = fluxFor (dst);
        const double d0 = restGapMm, d1 = gapFor (magnet), ks = cs.slope (d0), kd = cd.slope (d1);
        const double amount = std::clamp (morph, 0.0, 1.5);
        active = amount > 0 && (std::abs (d1 - d0) > 1e-3 || std::abs (cs.req - cd.req) > 1e-3);
        const double lim = 0.75 * std::min (d0, d1);
        double peak = 0;
        for (int i = 0; i <= size + 1; ++i)
        {
            const double phi = (2.0 * i / size - 1.0) * range;               // flux normalise du micro d'origine
            // inversion de la courbe d'origine (monotone sur la course utile) par dichotomie
            double lo = -0.75 * d0, hi = 0.75 * d0;
            for (int k = 0; k < 40; ++k) { const double m = 0.5 * (lo + hi); if ((cs.F (d0 + m) - cs.F (d0)) / ks < phi) lo = m; else hi = m; }
            const double x = std::clamp (0.5 * (lo + hi), -lim, lim);
            const double lin = std::clamp (phi, -range * 1.0, range * 1.0);
            v[i] = (float) (amount * ((cd.F (d1 + x) - cd.F (d1)) / kd - lin));
            peak = std::max (peak, (double) std::abs (v[i]));
        }
        if (peak < 1e-5) active = false;
    }
    float operator() (float x) const
    {
        const float u = (juce::jlimit (-range, range, x) / range + 1.0f) * 0.5f * (float) size;
        const int i = (int) u; const float t = u - (float) i;
        return v[i] + t * (v[i + 1] - v[i]);
    }
};

struct Shape
{
    float morph = 1.0f;                  // 0 = DI d'origine, 1 = micro cible, 2 = caractere intensifie
    float bodyDb = 0, chimeDb = 0, magnetDb = 0, outputDb = 0;
    bool matchLevel = true;
};

//------------------------------------------------------------------------------
// Courbe de correction en dB sur une grille de frequences
//------------------------------------------------------------------------------
inline double softLimitDb (double g, double lim) { return g > 0 ? lim * std::tanh (g / lim) : g; }

// Brillance des simples bobinages (v1.6, choix de voicing) : le cristal d'une Strat, d'une Tele ou d'un P-90 tient aussi
// a ce que le modele electrique ne porte pas (aimant alnico sans acier, attaque plus franche, compression moindre).
// On l'ajoute en cloche de presence, propre au type de micro : Strat +4 dB a 5,5 kHz, Tele chevalet +3,5 dB a 4,5 kHz,
// Tele manche +3 dB a 5,5 kHz, P-90 +1,5 dB a 4 kHz. La difference cible - source est appliquee.
inline double sparkleDb (const Slot& s, double f)
{
    double acc = 0; int n = 0;
    for (int i = 0; i < s.n; ++i)
    {
        if (s.defs[i] == nullptr) continue;
        const juce::String t (s.defs[i]->type);
        double g = 0, fc = 5000;
        if (t == "SC") { g = 4.0; fc = 5500; } else if (t == "TB") { g = 3.5; fc = 4500; } else if (t == "TN") { g = 3.0; fc = 5500; } else if (t == "P90") { g = 1.5; fc = 4000; }
        if (g > 0) acc += 20.0 * std::log10 (std::abs (bell (fc, g, 0.6, f)));
        ++n;
    }
    return n > 0 ? acc / n : 0.0;
}
inline bool hasSingleCoil (const Slot& s)
{
    for (int i = 0; i < s.n; ++i) if (s.defs[i] != nullptr) { const juce::String t (s.defs[i]->type); if (t == "SC" || t == "TB" || t == "TN" || t == "P90") return true; }
    return false;
}

inline double correctionDb (const Slot& src, const Slot& dst, const GuitarSetup& g, double f)
{
    f = std::clamp (f, 15.0, 20000.0);
    const double hs = std::abs (src.H (g, f)), ht = std::abs (dst.H (g, f));
    const double as = src.A (g, f), at = dst.A (g, f);
    const double apRatio = std::min (at / std::max (as, 1.0e-6), std::pow (10.0, 10.0 / 20.0));
    double db = 20.0 * std::log10 (std::max (1.0e-9, ht / std::max (hs, 1.0e-9) * apRatio));
    db += sparkleDb (dst, f) - sparkleDb (src, f);
    // au-dessus du plafond mesure par le profil, on ne remonte plus rien (on remonterait le souffle)
    if (db > 0 && f > g.boostCeilHz) db *= std::clamp (1.0 - std::log2 (f / g.boostCeilHz), 0.0, 1.0);
    // vers un simple bobinage, l'ecart d'aigus avec un humbucker est grand : plafond doux plus haut (+24 dB)
    return softLimitDb (db, hasSingleCoil (dst) && ! hasSingleCoil (src) ? 24.0 : 18.0);
}

// niveau moyen pondere par un spectre de guitare type (pente -3 dB/oct sous 1 kHz, -9 dB/oct au-dessus)
inline double weightedLevelDb (const std::vector<double>& freqs, const std::vector<double>& db)
{
    double num = 0, den = 0;
    for (size_t i = 0; i < freqs.size(); ++i)
    {
        const double f = freqs[i];
        const double w = f < 80 ? (f / 80.0) * (f / 80.0) : (f < 1000 ? 80.0 / f : (80.0 / 1000.0) * std::pow (1000.0 / f, 3.0));
        num += w * std::pow (10.0, db[i] / 10.0); den += w;
    }
    return 10.0 * std::log10 (std::max (1.0e-12, num / std::max (1.0e-12, den)));
}

inline double shelfDb (double f, double fc, double gainDb, bool high)
{
    const double x = (f / fc) * (f / fc);
    return high ? gainDb * x / (1.0 + x) : gainDb / (1.0 + x);
}

// MORPH : 0 = DI d'origine, 1 = micro cible, jusqu'a 2 = caractere du micro cible intensifie (ecart double, en dB).
// Au-dela de 1, la remontee totale reste plafonnee en douceur a +30 dB (et jamais au-dessus du plafond de bruit du profil).
inline double morphDb (double correction, double morph)
{
    const double d = morph * correction;
    return morph > 1.0 ? softLimitDb (d, 30.0) : d;
}

// courbe complete (dB) : correction x morph + Body + Chime + niveaux
struct CurveResult { std::vector<double> freqs, db; double levelDb = 0; };

inline CurveResult fullCurve (const Slot& src, const Slot& dst, const GuitarSetup& g, const Shape& sh, const std::vector<double>& freqs)
{
    CurveResult r; r.freqs = freqs; r.db.resize (freqs.size());
    for (size_t i = 0; i < freqs.size(); ++i) r.db[i] = morphDb (correctionDb (src, dst, g, freqs[i]), sh.morph);
    // niveau : Match Level egalise le niveau moyen ; sinon ecart reel de sortie entre les micros
    double lvl = sh.matchLevel ? -weightedLevelDb (freqs, r.db) : std::clamp (sh.morph * (dst.levelDb() - src.levelDb()), -12.0, 12.0);
    lvl += sh.magnetDb + sh.outputDb;
    for (size_t i = 0; i < freqs.size(); ++i)
        r.db[i] += lvl + shelfDb (freqs[i], 160.0, sh.bodyDb, false) + shelfDb (freqs[i], 4200.0, sh.chimeDb, true);
    r.levelDb = lvl;
    return r;
}

//------------------------------------------------------------------------------
// Reponse impulsionnelle a phase minimale (cepstre reel), ~85 ms
//------------------------------------------------------------------------------
class MinPhaseDesigner
{
public:
    static constexpr int order = 14, N = 1 << order;

    juce::AudioBuffer<float> design (const std::function<double (double)>& dbAt, double sr)
    {
        const int irLen = sr > 50000.0 ? 8192 : 4096;                          // ~85 ms : le grave des micros actifs est exact
        std::vector<juce::dsp::Complex<float>> a ((size_t) N), b ((size_t) N);
        for (int k = 0; k <= N / 2; ++k)
        {
            const double f = std::max (15.0, (double) k * sr / N);
            const float lnMag = (float) (dbAt (f) * 0.11512925464970228);      // ln(10)/20
            a[(size_t) k] = { lnMag, 0.0f };
            if (k > 0 && k < N / 2) a[(size_t) (N - k)] = { lnMag, 0.0f };
        }
        fft.perform (a.data(), b.data(), true);                                // cepstre reel
        for (int n = 0; n < N; ++n)
        {
            float c = b[(size_t) n].real();
            if (n == 0 || n == N / 2) {} else if (n < N / 2) c *= 2.0f; else c = 0.0f;
            a[(size_t) n] = { c, 0.0f };
        }
        fft.perform (a.data(), b.data(), false);
        for (int k = 0; k < N; ++k) b[(size_t) k] = std::exp (b[(size_t) k]);
        fft.perform (b.data(), a.data(), true);
        juce::AudioBuffer<float> ir (1, irLen);
        const int fade = irLen / 8;
        for (int n = 0; n < irLen; ++n)
        {
            float w = 1.0f;
            if (n > irLen - fade) w = 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * (float) (n - (irLen - fade)) / (float) fade));
            ir.setSample (0, n, a[(size_t) n].real() * w);
        }
        return ir;
    }

private:
    juce::dsp::FFT fft { order };
};

//------------------------------------------------------------------------------
// Minimisation de Nelder-Mead (ajustement du profil de guitare)
//------------------------------------------------------------------------------
template <int D, typename F>
inline double nelderMead (F&& f, const double* start, const double* steps, double* out, int iterations = 800)
{
    double pts[D + 1][D], val[D + 1];
    for (int i = 0; i <= D; ++i) { for (int j = 0; j < D; ++j) pts[i][j] = start[j] + (i == j + 1 ? steps[j] : 0.0); val[i] = f (pts[i]); }
    for (int it = 0; it < iterations; ++it)
    {
        int order[D + 1]; for (int i = 0; i <= D; ++i) order[i] = i;
        std::sort (order, order + D + 1, [&] (int a, int b) { return val[a] < val[b]; });
        const int hi = order[D], lo = order[0];
        double c[D] = {}; for (int i = 0; i < D; ++i) for (int j = 0; j < D; ++j) c[j] += pts[order[i]][j] / D;
        double xr[D]; for (int j = 0; j < D; ++j) xr[j] = c[j] + (c[j] - pts[hi][j]); const double fr = f (xr);
        if (fr < val[lo])
        {
            double xe[D]; for (int j = 0; j < D; ++j) xe[j] = c[j] + 2.0 * (c[j] - pts[hi][j]); const double fe = f (xe);
            if (fe < fr) { std::copy (xe, xe + D, pts[hi]); val[hi] = fe; } else { std::copy (xr, xr + D, pts[hi]); val[hi] = fr; }
        }
        else if (fr < val[order[D - 1]]) { std::copy (xr, xr + D, pts[hi]); val[hi] = fr; }
        else
        {
            double xc[D]; for (int j = 0; j < D; ++j) xc[j] = c[j] + 0.5 * (pts[hi][j] - c[j]); const double fc = f (xc);
            if (fc < val[hi]) { std::copy (xc, xc + D, pts[hi]); val[hi] = fc; }
            else for (int i = 1; i <= D; ++i) { for (int j = 0; j < D; ++j) pts[order[i]][j] = pts[lo][j] + 0.5 * (pts[order[i]][j] - pts[lo][j]); val[order[i]] = f (pts[order[i]]); }
        }
    }
    int b = 0; for (int i = 1; i <= D; ++i) if (val[i] < val[b]) b = i;
    std::copy (pts[b], pts[b] + D, out);
    return val[b];
}

//==============================================================================
// PROFIL « EARBUD » : BALAYAGE PAR UNE OREILLETTE
// Une oreillette filaire, branchee sur la sortie casque de la carte son, est posee a plat sur le micro. Le plugin
// joue un balayage sinus exponentiel ; la bobine du haut-parleur de l'oreillette rayonne un champ magnetique que le
// micro capte comme une corde : tension = jw * I * H_micro(f), le courant I etant plat (impedance quasi resistive).
// On enregistre l'entree, on deconvolue, on divise par f, puis on ajuste L, C (propre + charge) et R_p.
//==============================================================================
struct SweepSpec
{
    double f1 = 20.0, f2 = 20000.0, seconds = 6.0, preSilence = 0.5, tail = 1.5, levelDb = -10.0;
    int totalSamples (double sr) const { return (int) std::ceil ((preSilence + seconds + tail) * sr); }
};

inline float sweepSample (const SweepSpec& s, double sr, int n)
{
    const double t = (double) n / sr - s.preSilence;
    if (t < 0 || t >= s.seconds) return 0.0f;
    const double Lk = s.seconds / std::log (s.f2 / s.f1);
    const double ph = twoPi * s.f1 * Lk * (std::exp (t / Lk) - 1.0);
    double env = 1.0;                                                    // rampes de 20 ms
    if (t < 0.02) env = t / 0.02; else if (s.seconds - t < 0.02) env = (s.seconds - t) / 0.02;
    return (float) (std::pow (10.0, s.levelDb / 20.0) * env * std::sin (ph));
}

struct CalResult
{
    bool ok = false; juce::String message;
    double L = 0, C = 0, Rp = 0, fitDb = 0, snrDb = 0;
    std::vector<double> freqs, measuredDb, fittedDb;      // pour l'affichage (normalises a 0 dB a 200 Hz)
};

class SweepAnalyser
{
public:
    // rec : enregistrement de l'entree (meme longueur que le balayage complet)
    static CalResult analyse (const std::vector<float>& rec, const SweepSpec& s, double sr, double Rdc, const GuitarSetup& g)
    {
        CalResult res;
        const int total = (int) rec.size();
        const int pre = (int) (s.preSilence * sr);
        // rapport signal / bruit : silence initial contre balayage
        double noise = 1e-20, sig = 1e-20;
        for (int i = (int) (0.05 * sr); i < pre - (int) (0.05 * sr); ++i) noise += (double) rec[(size_t) i] * rec[(size_t) i];
        noise /= std::max (1, pre - (int) (0.1 * sr));
        for (int i = pre; i < pre + (int) (s.seconds * sr) && i < total; ++i) sig += (double) rec[(size_t) i] * rec[(size_t) i];
        sig /= std::max (1.0, s.seconds * sr);
        res.snrDb = 10.0 * std::log10 (sig / noise);
        if (sig < 1.0e-10) { res.message = "NO SIGNAL : CHECK THE EARBUD AND THE HEADPHONE OUTPUT"; return res; }
        if (res.snrDb < 20.0) { res.message = "SIGNAL TOO WEAK (" + juce::String (res.snrDb, 0) + " dB)"; return res; }

        // spectres : H = REC / SWEEP (division reguliere), puis lissage 1/12 d'octave sur une grille logarithmique
        int order = 1; while ((1 << order) < total * 2) ++order;
        const int N = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<juce::dsp::Complex<float>> x ((size_t) N), X ((size_t) N), y ((size_t) N), Y ((size_t) N);
        for (int i = 0; i < total; ++i) { x[(size_t) i] = { sweepSample (s, sr, i), 0.0f }; y[(size_t) i] = { rec[(size_t) i], 0.0f }; }
        fft.perform (x.data(), X.data(), false);
        fft.perform (y.data(), Y.data(), false);
        double maxX = 0; for (int k = 0; k < N / 2; ++k) maxX = std::max (maxX, (double) std::norm (X[(size_t) k]));
        auto magAt = [&] (double f0)
        {
            const double lo = f0 * std::pow (2.0, -1.0 / 24.0), hi = f0 * std::pow (2.0, 1.0 / 24.0);
            const int k0 = std::max (1, (int) std::floor (lo * N / sr)), k1 = std::min (N / 2 - 1, (int) std::ceil (hi * N / sr));
            double num = 0, den = 0;
            for (int k = k0; k <= k1; ++k) { num += std::norm (Y[(size_t) k]); den += std::norm (X[(size_t) k]) + 1e-6 * maxX; }
            return std::sqrt (num / std::max (1e-30, den));
        };
        const int nf = 120;
        for (int i = 0; i < nf; ++i)
        {
            const double f = 40.0 * std::pow (16000.0 / 40.0, (double) i / (nf - 1));
            if (f > sr * 0.45) break;
            res.freqs.push_back (f);
            res.measuredDb.push_back (20.0 * std::log10 (std::max (1e-12, magAt (f) / f)));      // / f : derivee du champ
        }

        // ajustement : L, C (propre + cable), R_p et un gain libre ; moindres carres en dB (Nelder-Mead en log)
        auto model = [&] (const double* p, double f)
        {
            PassiveCoil c { Rdc, std::exp (p[0]), std::exp (p[1]), std::exp (p[2]) };
            GuitarSetup gg = g; gg.cableC = 0;                    // C ajustee = C propre + cable
            return 20.0 * std::log10 (std::abs (passiveH (&c, 1, gg, f))) + p[3];
        };
        auto cost = [&] (const double* p)
        {
            double e = 0;
            for (size_t i = 0; i < res.freqs.size(); ++i) { const double d = model (p, res.freqs[i]) - res.measuredDb[i]; e += d * d; }
            // garde-fous physiques
            if (p[0] < std::log (0.5) || p[0] > std::log (30.0)) e += 1e6;
            if (p[1] < std::log (50e-12) || p[1] > std::log (3000e-12)) e += 1e6;
            if (p[2] < std::log (20e3) || p[2] > std::log (20e6)) e += 1e6;
            return e / (double) std::max<size_t> (1, res.freqs.size());
        };
        double best[4] = { 0, 0, 0, 0 }, bestCost = 1e30;
        for (double L0 : { 2.5, 5.0, 9.0 })
            for (double C0 : { 250e-12, 500e-12 })
            {
                double p0[4] = { std::log (L0), std::log (C0), std::log (400e3), 0.0 };
                p0[3] = res.measuredDb[res.freqs.size() / 4] - model (p0, res.freqs[res.freqs.size() / 4]) + p0[3];
                const double steps[4] = { 0.25, 0.3, 0.5, 1.0 };
                double out[4]; const double c = nelderMead<4> (cost, p0, steps, out, 600);
                if (c < bestCost) { bestCost = c; std::copy (out, out + 4, best); }
            }
        res.L = std::exp (best[0]); res.C = std::exp (best[1]); res.Rp = std::exp (best[2]);
        res.fitDb = std::sqrt (bestCost);
        const double ref = res.measuredDb.empty() ? 0.0 : res.measuredDb[(size_t) std::min<size_t> (res.freqs.size() - 1, 40)];
        for (size_t i = 0; i < res.freqs.size(); ++i) { res.fittedDb.push_back (model (best, res.freqs[i]) - ref); res.measuredDb[i] -= ref; }
        res.ok = res.fitDb < 3.0;
        res.message = res.ok ? juce::String ("MEASURED") : juce::String ("FIT TOO POOR : MOVE THE EARBUD AND RETRY");
        return res;
    }
};

} // namespace coil
