#pragma once
//==============================================================================
// COILMINES (NINE HANDS | DSP) - profil de guitare par ecoute (v1.2).
//
// La touche CAL ecoute la guitare qui entre (aucun materiel en plus) et en deduit le micro d'origine :
//   0) SILENCE (2,5 s, cordes etouffees) : spectre du souffle de la chaine, bande par bande ;
//   1) ATTAQUES : les deux trames (~85 ms) qui suivent chaque note ou accord. A ce moment la corde a encore tous ses
//      aigus : un micro (sensible a la vitesse de la corde) voit des harmoniques en 1/n, soit -6 dB/oct ;
//   2) chaque attaque : souffle retire, bandes a moins de 13 dB du souffle ecartees, niveau ramene a 0 dB entre 500 Hz
//      et 1,5 kHz ; puis MEDIANE bande par bande sur toutes les attaques (robuste aux notes isolees, aux creux de position
//      d'attaque et aux bruits de mediator) ;
//   3) ajustement : spectre = |H_micro(f)| x ouverture(f) x pente du jeu x gain ; inconnues : resonance LC (donc L, la
//      capacite etant connue), pertes R_p, pente (a priori -6 dB/oct) et gain. Aucune mesure au multimetre : la DCR et
//      la charge (potards 500 k, entree 1 M, cable 3 m) sont prises par defaut ; l'ajustement absorbe leurs ecarts ;
//   4) confiance : meme ajustement sur les attaques paires et impaires ; les deux reponses doivent concorder (ecart en dB).
// Le plafond (frequence au-dela de laquelle le jeu ne depasse plus le souffle de 12 dB) interdit ensuite toute remontee.
//==============================================================================
#include "CoilEngine.h"
#include <array>

namespace coil
{
struct ProfileStep { const char* title; const char* hint; int hits; double seconds; };       // hits < 0 : silence
struct ProfileMode { const char* name; const char* desc; const char* duration; int numSteps; ProfileStep steps[5]; };

inline const ProfileMode& profileMode (int m)
{
    static const ProfileStep silence { "SILENCE", "Mute all the strings with your hand, don't play.", -1, 2.5 };
    static const ProfileMode modes[3] = {
        { "QUICK", "Play freely, as usual.", "ABOUT 30 S", 2,
          { silence, { "PLAY FREELY", "Riffs, single notes and chords, as you usually play.", 0, 25.0 } } },
        { "STANDARD", "Single notes, then chords.", "ABOUT 90 S", 3,
          { silence,
            { "SINGLE NOTES", "One note at a time on every string, all over the neck, let each one ring.", 21, 9.0 },
            { "CHORDS", "Strum open and barre chords, let them ring.", 10, 8.0 } } },
        { "EXPERT", "Whole neck, then chords.", "ABOUT 3 MIN", 5,
          { silence,
            { "OPEN STRINGS", "Pick each open string twice, low to high, let it ring.", 14, 8.0 },
            { "MID NECK", "Two notes per string, around frets 5 to 7.", 14, 7.0 },
            { "HIGH NECK", "Two notes per string, at fret 12 and above.", 14, 7.0 },
            { "CHORDS", "Chords low, middle and high on the neck, let them ring.", 12, 8.0 } } } };
    return modes[std::clamp (m, 0, 2)];
}

// mode 3 : balayage par une oreillette (CoilEngine.h, SweepAnalyser)
inline const char* profileModeName (int m) { return m == 3 ? "EARBUD" : profileMode (m).name; }

struct ProfileResult
{
    bool ok = false; juce::String message; int mode = 0, confidence = 0;     // 0 faible, 1 moyenne, 2 haute
    double L = 0, C = 0, Rp = 0, fitDb = 0, ceilHz = 20000, peakHz = 0, slope = 0, stability = 99;  // C = capacite propre + cable ; stabilite en dB (moitie paire contre impaire)
    int frames = 0, attacks = 0;
    bool darkInput = false;                           // DI bien plus sombre que prevu : entree non Hi-Z, tonalite baissee ?
    std::vector<double> rawFreqs, rawDb;               // spectre median des attaques (diagnostic)
    std::vector<double> freqs, measuredDb, fittedDb;   // reponse du micro deduite du jeu (points) et modele (trait), 0 dB a 500 Hz
};

class Profiler
{
public:
    enum State { idle, listening, ready };
    static constexpr int NB = 72;                      // bandes de 1/6 d'octave centrees de 100 Hz a 14 kHz
    using Bands = std::array<float, NB>;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        order = 12; while ((1 << order) < sr * 0.08) ++order;
        N = 1 << order; hop = N / 2;
        fft = std::make_unique<juce::dsp::FFT> (order);
        window.resize ((size_t) N);
        for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N);
        ring.assign ((size_t) (1 << 18), 0.0f);
        fifo.setTotalSize ((int) ring.size());
        work.assign ((size_t) N * 2, 0.0f);
        frame.assign ((size_t) N, 0.0f);
        for (int b = 0; b < NB; ++b)
        {
            fq[(size_t) b] = 100.0 * std::pow (14000.0 / 100.0, (double) b / (NB - 1));
            k0[(size_t) b] = std::max (1, (int) std::floor (fq[(size_t) b] * std::pow (2.0, -1.0 / 12.0) * N / sr));
            k1[(size_t) b] = std::min (N / 2, std::max (k0[(size_t) b], (int) std::ceil (fq[(size_t) b] * std::pow (2.0, 1.0 / 12.0) * N / sr)));
        }
        state = idle;
    }

    // ---- thread audio : copie de l'entree pendant l'ecoute (sans allocation ni verrou)
    void push (const float* x, int n)
    {
        if (state.load (std::memory_order_acquire) != listening) return;
        int s1, n1, s2, n2;
        fifo.prepareToWrite (n, s1, n1, s2, n2);
        if (n1 > 0) std::copy (x, x + n1, ring.data() + s1);
        if (n2 > 0) std::copy (x + n1, x + n1 + n2, ring.data() + s2);
        fifo.finishedWrite (n1 + n2);
    }

    // ---- thread de messages
    void start (int m)
    {
        mode = std::clamp (m, 0, 2);
        attacks.clear(); attacks.reserve (1024); silenceDb.clear();
        noiseBand.fill (0.0); actBand.fill (0.0);
        noiseFrames = actFrames = 0; filled = 0; frameCount = 0; attackLeft = 0;
        noiseDb = -90; prevDb = -200; lastOnset = -10;
        step = 0; hits = 0; activeSec = 0; stepTime = 0; quietFrames = 0; tooQuiet = tooLoud = false;
        fifo.reset();
        ++tick;
        state = listening;
    }
    void cancel() { state = idle; ++tick; }

    void nextStep()                       // NEXT : passe a l'etape suivante (la derniere termine l'ecoute)
    {
        if (state.load() != listening) return;
        finishStep();
        ++tick;
    }

    void pump()
    {
        if (state.load() != listening) return;
        int s1, n1, s2, n2;
        const int avail = fifo.getNumReady();
        if (avail <= 0) return;
        fifo.prepareToRead (avail, s1, n1, s2, n2);
        consume (ring.data() + s1, n1);
        consume (ring.data() + s2, n2);
        fifo.finishedRead (n1 + n2);
    }

    // etat affiche
    std::atomic<int> state { idle }, tick { 0 };
    int mode = 0, step = 0, hits = 0; double activeSec = 0, stepTime = 0; bool tooQuiet = false, tooLoud = false;
    bool isSilenceStep() const { return profileMode (mode).steps[std::min (step, profileMode (mode).numSteps - 1)].hits < 0; }
    double stepProgress() const
    {
        const auto& s = profileMode (mode).steps[std::min (step, profileMode (mode).numSteps - 1)];
        if (s.hits < 0) return std::min (1.0, stepTime / s.seconds);
        const double t = std::min (1.0, activeSec / s.seconds);
        return s.hits > 0 ? 0.8 * std::min (1.0, (double) hits / s.hits) + 0.2 * t : t;
    }
    int attackCount() const { return (int) attacks.size(); }

    // ---- analyse (fil a part, apres l'ecoute : les donnees ne bougent plus)
    ProfileResult analyse (double Rdc, const GuitarSetup& gIn, const PickupDef& srcDef) const
    {
        ProfileResult r; r.mode = mode; r.frames = actFrames; r.attacks = (int) attacks.size();
        if (attacks.size() < 8 || actFrames < 20) { r.message = "NOT ENOUGH NOTES : PLAY LOUDER OR LONGER"; return r; }
        Bands noise {}; for (int b = 0; b < NB; ++b) noise[(size_t) b] = noiseFrames > 0 ? (float) (noiseBand[(size_t) b] / noiseFrames) : 0.0f;

        // plafond : la ou le jeu ne depasse plus le souffle de 12 dB
        r.ceilHz = std::min (16000.0, sr * 0.45);
        if (noiseFrames >= 6)
            for (int b = 0; b < NB; ++b)
            {
                if (fq[(size_t) b] < 1000.0) continue;
                const double snr = 10.0 * std::log10 ((actBand[(size_t) b] / actFrames + 1e-30) / (noise[(size_t) b] + 1e-30));
                if (snr < 12.0) { r.ceilHz = fq[(size_t) b]; break; }
            }

        // spectre median des attaques (toutes, paires, impaires)
        std::vector<double> md, mdE, mdO; std::vector<int> cnt, c2;
        medianSpectrum (noise, 0, md, cnt);

        std::vector<double> fv (fq.begin(), fq.end());
        r.rawFreqs = fv; r.rawDb = md;
        const int need = std::max (5, (int) (0.35 * (double) attacks.size()));
        std::vector<size_t> fitIdx;
        for (int b = 0; b < NB; ++b)
            if (fq[(size_t) b] >= 350.0 && fq[(size_t) b] <= std::min (10000.0, r.ceilHz) && cnt[(size_t) b] >= need) fitIdx.push_back ((size_t) b);
        if (fitIdx.size() < 12) { r.message = "TOO MUCH NOISE ABOVE " + juce::String (r.ceilHz / 1000.0, 1) + " KHZ"; return r; }

        GuitarSetup g = gIn; g.boostCeilHz = 20000.0;
        const Fitter fit { Rdc, g, srcDef };
        const auto best = fit.run (fv, md, fitIdx);
        const auto fitted = fit.coilFor (best.p);
        r.fitDb = best.rms; r.L = fitted.L; r.C = fit.Ctot(); r.Rp = fitted.Rp; r.slope = best.p[3];
        r.peakHz = fit.peakOf (fitted);
        {   // stabilite : ecart maximal (dB) entre les reponses ajustees sur deux moities des attaques ;
            // mediane sur quatre partages (pair / impair, par paires, deux tirages) : une moitie malchanceuse ne fait plus echouer un bon profil
            std::vector<double> worsts;
            for (int k = 0; k < 4; ++k)
            {
                medianSpectrum (noise, 2 + 2 * k, mdE, c2);
                medianSpectrum (noise, 3 + 2 * k, mdO, c2);
                const auto even = fit.run (fv, mdE, fitIdx), odd = fit.run (fv, mdO, fitIdx);
                const auto ce = fit.coilFor (even.p), co = fit.coilFor (odd.p);
                const double re = fit.pickupDb (ce, 500.0), ro = fit.pickupDb (co, 500.0);
                double worst = 0;
                for (double f = 300; f < std::min (8000.0, r.ceilHz); f *= 1.05) worst = std::max (worst, std::abs ((fit.pickupDb (ce, f) - re) - (fit.pickupDb (co, f) - ro)));
                worsts.push_back (worst);
            }
            std::sort (worsts.begin(), worsts.end());
            r.stability = 0.5 * (worsts[1] + worsts[2]);
        }

        // reponse deduite (jeu - pente) et modele, ramenes a 0 dB a 500 Hz
        const double ref = fit.pickupDb (fitted, 500.0);
        for (int b = 0; b < NB; ++b)
        {
            if (fq[(size_t) b] < 300.0 || fq[(size_t) b] > r.ceilHz || cnt[(size_t) b] < need) continue;
            r.freqs.push_back (fq[(size_t) b]);
            r.measuredDb.push_back (md[(size_t) b] - best.p[2] - best.p[3] * std::log2 (fq[(size_t) b] / 1000.0) - ref);
            r.fittedDb.push_back (fit.pickupDb (fitted, fq[(size_t) b]) - ref);
        }
        const bool seesPeak = r.ceilHz > 1.15 * r.peakHz;
        if (r.fitDb < 1.5 && r.stability < 2.0 && r.attacks >= 30 && r.ceilHz > 1.5 * r.peakHz) r.confidence = 2;
        else if (r.fitDb < 2.5 && r.stability < 4.0 && r.attacks >= 12 && seesPeak) r.confidence = 1;
        // micro a resonance tres amortie (pertes elevees) : les moities hesitent sur Rp alors que l'ajustement complet est bon
        else if (r.fitDb < 1.5 && r.stability < 5.0 && r.attacks >= 30 && seesPeak) r.confidence = 1;
        else r.confidence = 0;
        if (mode == 0) r.confidence = std::min (r.confidence, 1);      // QUICK : estimation rapide, jamais « haute »
        {   // resonance collee a la borne basse : la DI est plus sombre que n'importe quel micro de cette DCR sous 500 k / 1 M
            const double Lest = 0.8351 * std::pow (Rdc / 1e3, 0.8371);
            r.darkInput = r.L > 3.5 * Lest;
            if (r.darkInput) r.confidence = std::min (r.confidence, 1);
        }
        r.ok = r.confidence >= 1;
        r.message = r.ok ? juce::String ("PROFILED")
                         : (! seesPeak ? juce::String ("TOO MUCH NOISE : THE PICKUP PEAK IS HIDDEN")
                                       : (r.stability >= 4.0 ? juce::String (mode == 2 ? "UNSTABLE RESULT : PLAY AGAIN WITH STEADY PICKING, OR TRY EARBUD" : "UNSTABLE RESULT : TRY EXPERT OR EARBUD")
                                                            : juce::String (mode == 2 ? "NOT ENOUGH NOTES : PLAY EACH STEP AGAIN" : "NOT ENOUGH NOTES : TRY STANDARD OR EXPERT")));
        return r;
    }

private:
    // ajustement du micro d'origine sur un spectre (dB, 0 dB vers 1 kHz)
    struct Fitter
    {
        double Rdc; GuitarSetup g; const PickupDef& src;
        struct Out { double p[4] {}; double rms = 0; };
        double Ctot() const { return src.C * 1e-12 + g.cableC; }
        PassiveCoil coilFor (const double* p) const
        {
            PassiveCoil c; c.R = Rdc; c.C = src.C * 1e-12; c.Rp = std::exp (p[1]);
            c.L = 1.0 / (std::pow (twoPi * std::exp (p[0]), 2.0) * Ctot());
            return c;
        }
        double pickupDb (const PassiveCoil& c, double f) const
        {
            return 20.0 * std::log10 (std::abs (passiveH (&c, 1, g, f))) + 20.0 * std::log10 (std::max (1e-6, aperture (src.apKind, src.apD, g, f)));
        }
        double peakOf (const PassiveCoil& c) const
        {
            double pk = 0, pkDb = -1e9;
            for (double f = 300; f < 15000; f *= 1.01) { const double d = 20.0 * std::log10 (std::abs (passiveH (&c, 1, g, f))); if (d > pkDb) { pkDb = d; pk = f; } }
            return pk;
        }
        Out run (const std::vector<double>& fq, const std::vector<double>& md, const std::vector<size_t>& idx) const
        {
            const double Lest = 0.8351 * std::pow (Rdc / 1e3, 0.8371);
            const double f0est = 1.0 / (twoPi * std::sqrt (Lest * Ctot()));
            const double rp0 = std::max (100e3, (double) src.Rp);
            auto model = [&] (const double* p, double f) { return pickupDb (coilFor (p), f) + p[2] + p[3] * std::log2 (f / 1000.0); };
            auto cost = [&] (const double* p)
            {
                double e = 0;
                for (auto i : idx) { const double d = model (p, fq[i]) - md[i]; e += d * d; }
                e /= (double) idx.size();
                e += 0.25 * std::pow ((p[0] - std::log (f0est)) / 1.0, 2.0) + 0.25 * std::pow ((p[1] - std::log (rp0)) / 0.5, 2.0)
                   + 0.25 * std::pow ((p[3] + 8.0) / 3.0, 2.0);       // attaque au mediator : -6 dB/oct en theorie, -10 mesure sur une vraie DI
                // bornes : resonance LC entre la moitie et 1,8 fois l estimation (L x0,3 a x4 : charge reelle inconnue), pertes 150 k a 3 M
                if (p[0] < std::log (f0est / std::sqrt (4.0)) || p[0] > std::log (f0est / std::sqrt (0.3))) e += 1e6;
                if (p[1] < std::log (150e3) || p[1] > std::log (3e6)) e += 1e6;
                if (p[3] < -16.0 || p[3] > 0.0) e += 1e6;
                return e;
            };
            Out best; double bestCost = 1e30;
            for (double kf : { 0.7, 1.0, 1.4 })
                for (double rpk : { 0.5, 2.0 })
                {
                    double p0[4] = { std::log (f0est * kf), std::log (rp0 * rpk), 0.0, -8.0 };
                    double m = 0; for (auto i : idx) m += md[i] - model (p0, fq[i]); p0[2] = m / (double) idx.size();
                    const double steps[4] = { 0.3, 0.6, 3.0, 3.0 };
                    double out[4]; const double c = nelderMead<4> (cost, p0, steps, out, 900);
                    if (c < bestCost) { bestCost = c; std::copy (out, out + 4, best.p); }
                }
            double res = 0; for (auto i : idx) { const double d = model (best.p, fq[i]) - md[i]; res += d * d; }
            best.rms = std::sqrt (res / (double) idx.size());
            return best;
        }
    };

    // which : 0 toutes les attaques, 2 paires, 3 impaires
    void medianSpectrum (const Bands& noise, int which, std::vector<double>& md, std::vector<int>& cnt) const
    {
        std::vector<std::vector<float>> col ((size_t) NB);
        for (size_t a = 0; a < attacks.size(); ++a)
        {
            if (which >= 2)
            {   // moitie d'un partage : k = 0 attaques paires / impaires, 1 par paires, 2 et 3 tirages pseudo-aleatoires
                const int k = (which - 2) / 2, side = (which - 2) % 2;
                const unsigned hsh = (unsigned) a * 2654435761u + (unsigned) k * 40503u;
                const int grp = k == 0 ? (int) (a % 2) : k == 1 ? (int) ((a / 2) % 2) : (int) ((hsh >> 13) & 1u);
                if (grp != side) continue;
            }
            const auto& p = attacks[a];
            Bands d {}; bool ok[NB] {};
            double ref = 0; int nref = 0;
            for (int b = 0; b < NB; ++b)
            {
                const double v = (double) p[(size_t) b] - noise[(size_t) b];
                ok[b] = (double) p[(size_t) b] > 20.0 * noise[(size_t) b] && v > 0;
                d[(size_t) b] = ok[b] ? (float) (10.0 * std::log10 (v)) : 0.0f;
                if (ok[b] && fq[(size_t) b] >= 500.0 && fq[(size_t) b] <= 1500.0) { ref += d[(size_t) b]; ++nref; }
            }
            if (nref < 3) continue;
            ref /= nref;
            for (int b = 0; b < NB; ++b) if (ok[b]) col[(size_t) b].push_back (d[(size_t) b] - (float) ref);
        }
        md.assign ((size_t) NB, 0.0); cnt.assign ((size_t) NB, 0);
        for (int b = 0; b < NB; ++b)
        {
            auto& c = col[(size_t) b];
            cnt[(size_t) b] = (int) c.size();
            if (c.empty()) continue;
            std::nth_element (c.begin(), c.begin() + (long) c.size() / 2, c.end());
            md[(size_t) b] = c[c.size() / 2];
        }
    }

    void finishStep()
    {
        const auto& md = profileMode (mode);
        if (md.steps[std::min (step, md.numSteps - 1)].hits < 0 && ! silenceDb.empty())
            noiseDb = silenceDb[silenceDb.size() / 2];
        if (step + 1 >= md.numSteps) { state = ready; return; }
        ++step; hits = 0; activeSec = 0; stepTime = 0; tooLoud = false;
    }

    void consume (const float* x, int n)
    {
        for (int i = 0; i < n && state.load() == listening; ++i)
        {
            frame[(size_t) filled++] = x[i];
            if (filled == N) { analyseFrame(); std::copy (frame.begin() + hop, frame.end(), frame.begin()); filled = N - hop; }
        }
    }

    Bands bandsOfFrame()
    {
        for (int i = 0; i < N; ++i) work[(size_t) i] = frame[(size_t) i] * window[(size_t) i];
        std::fill (work.begin() + N, work.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform (work.data());
        Bands p {};
        for (int b = 0; b < NB; ++b)
        {
            double s = 0;
            for (int k = k0[(size_t) b]; k <= k1[(size_t) b]; ++k) s += (double) work[(size_t) k] * work[(size_t) k];
            p[(size_t) b] = (float) (s / (k1[(size_t) b] - k0[(size_t) b] + 1));
        }
        return p;
    }

    void analyseFrame()
    {
        ++frameCount;
        const double t = frameCount * (double) hop / sr;
        double e = 0; for (int i = 0; i < N; ++i) e += (double) frame[(size_t) i] * frame[(size_t) i];
        const double db = 10.0 * std::log10 (e / N + 1e-20);
        const double dt = hop / sr;
        const auto& s = profileMode (mode).steps[std::min (step, profileMode (mode).numSteps - 1)];

        if (s.hits < 0)                                   // SILENCE : souffle de la chaine
        {
            const double med = silenceDb.empty() ? db : silenceDb[silenceDb.size() / 2];
            tooLoud = ! silenceDb.empty() && db > med + 20.0;
            if (! tooLoud)
            {
                silenceDb.insert (std::upper_bound (silenceDb.begin(), silenceDb.end(), db), db);
                const auto p = bandsOfFrame();
                for (int b = 0; b < NB; ++b) noiseBand[(size_t) b] += p[(size_t) b];
                ++noiseFrames; stepTime += dt;
            }
            prevDb = db;
            if (stepTime >= s.seconds) finishStep();
            ++tick;
            return;
        }

        if (db < noiseDb) noiseDb = db;
        const bool active = db > noiseDb + 15.0 && db > -70.0;
        quietFrames = active ? 0 : quietFrames + 1;
        tooQuiet = quietFrames > (int) (2.0 * sr / hop);
        if (active && db - prevDb > 4.5 && t - lastOnset > 0.15) { ++hits; lastOnset = t; attackLeft = 2; }
        prevDb = db;
        if (active)
        {
            const auto p = bandsOfFrame();
            for (int b = 0; b < NB; ++b) actBand[(size_t) b] += p[(size_t) b];
            ++actFrames; activeSec += dt;
            if (attackLeft > 0) attacks.push_back (p);
        }
        else if (db < noiseDb + 4.0)                     // silences entre les notes : le souffle reste a jour
        {
            const auto p = bandsOfFrame();
            for (int b = 0; b < NB; ++b) noiseBand[(size_t) b] += p[(size_t) b];
            ++noiseFrames;
        }
        if (attackLeft > 0) --attackLeft;
        if ((s.hits == 0 || hits >= s.hits) && activeSec >= s.seconds) finishStep();
        ++tick;
    }

    double sr = 48000; int order = 12, N = 4096, hop = 2048;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, ring, work, frame;
    juce::AbstractFifo fifo { 1 };
    std::array<double, NB> fq {}; std::array<int, NB> k0 {}, k1 {};
    std::array<double, NB> noiseBand {}, actBand {};
    std::vector<Bands> attacks;
    std::vector<double> silenceDb;
    int filled = 0, actFrames = 0, noiseFrames = 0, quietFrames = 0, attackLeft = 0;
    juce::int64 frameCount = 0;
    double noiseDb = -90, prevDb = -200, lastOnset = -10;
};
} // namespace coil
