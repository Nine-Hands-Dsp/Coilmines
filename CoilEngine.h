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
    double loadR() const { return 1.0 / (1.0 / potVol + 1.0 / potTone + 1.0 / inputZ); }
};

struct PassiveCoil { double R = 12000, L = 6.68, C = 115.5e-12, Rp = 450e3; double levelDb = 0.5; bool valid = true; };

inline PassiveCoil fromDef (const PickupDef& d) { return { d.R, d.L, d.C * 1e-12, d.Rp, d.levelDb, true }; }

// impedance serie d'un micro passif : R_dc + (sL // R_p)
inline cplx zSeries (const PassiveCoil& p, double f)
{
    const cplx sL (0.0, twoPi * f * p.L);
    return p.R + sL * p.Rp / (sL + p.Rp);
}

// un ou deux micros passifs en parallele, charges par la guitare
inline cplx passiveH (const PassiveCoil* coils, int n, const GuitarSetup& g, double f)
{
    cplx Y = 0; double Cs = 0;
    for (int i = 0; i < n; ++i) { Y += 1.0 / zSeries (coils[i], f); Cs += coils[i].C; }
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

inline cplx activeH (const PickupDef& d, int voice, double f)
{
    if (d.kind == 1) return lp2 (d.fAct, d.qAct > 0 ? d.qAct : 1.1, f);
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
            sum += (defs[i] != nullptr && defs[i]->kind != 0) ? activeH (*defs[i], voice, f) : passiveH (&coils[i], 1, g, f);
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

struct Shape
{
    float morph = 1.0f;                  // 0 = DI d'origine, 1 = micro cible
    float bodyDb = 0, chimeDb = 0, magnetDb = 0, outputDb = 0;
    bool matchLevel = true;
};

//------------------------------------------------------------------------------
// Courbe de correction en dB sur une grille de frequences
//------------------------------------------------------------------------------
inline double softLimitDb (double g, double lim) { return g > 0 ? lim * std::tanh (g / lim) : g; }

inline double correctionDb (const Slot& src, const Slot& dst, const GuitarSetup& g, double f)
{
    f = std::clamp (f, 15.0, 20000.0);
    const double hs = std::abs (src.H (g, f)), ht = std::abs (dst.H (g, f));
    const double as = src.A (g, f), at = dst.A (g, f);
    const double apRatio = std::min (at / std::max (as, 1.0e-6), std::pow (10.0, 10.0 / 20.0));
    double db = 20.0 * std::log10 (std::max (1.0e-9, ht / std::max (hs, 1.0e-9) * apRatio));
    // au-dessus du plafond mesure par le profil, on ne remonte plus rien (on remonterait le souffle)
    if (db > 0 && f > g.boostCeilHz) db *= std::clamp (1.0 - std::log2 (f / g.boostCeilHz), 0.0, 1.0);
    return softLimitDb (db, 18.0);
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

// courbe complete (dB) : correction x morph + Body + Chime + niveaux
struct CurveResult { std::vector<double> freqs, db; double levelDb = 0; };

inline CurveResult fullCurve (const Slot& src, const Slot& dst, const GuitarSetup& g, const Shape& sh, const std::vector<double>& freqs)
{
    CurveResult r; r.freqs = freqs; r.db.resize (freqs.size());
    for (size_t i = 0; i < freqs.size(); ++i) r.db[i] = sh.morph * correctionDb (src, dst, g, freqs[i]);
    // niveau : Match Level egalise le niveau moyen ; sinon ecart reel de sortie entre les micros
    double lvl = sh.matchLevel ? -weightedLevelDb (freqs, r.db) : sh.morph * (dst.levelDb() - src.levelDb());
    lvl += sh.magnetDb + sh.outputDb;
    for (size_t i = 0; i < freqs.size(); ++i)
        r.db[i] += lvl + shelfDb (freqs[i], 160.0, sh.bodyDb, false) + shelfDb (freqs[i], 4200.0, sh.chimeDb, true);
    r.levelDb = lvl;
    return r;
}

//------------------------------------------------------------------------------
// Reponse impulsionnelle a phase minimale (cepstre reel), 2048 echantillons
//------------------------------------------------------------------------------
class MinPhaseDesigner
{
public:
    static constexpr int order = 13, N = 1 << order, irLen = 2048;

    juce::AudioBuffer<float> design (const std::function<double (double)>& dbAt, double sr)
    {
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
        const int fade = 256;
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

} // namespace coil
