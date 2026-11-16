#pragma once
//==============================================================================
// COILMINES (NINE HANDS | DSP) - profil de guitare par ecoute.
//
// La touche CAL ecoute la guitare qui entre (aucun materiel en plus) et en deduit le micro d'origine :
//   1) spectre des ATTAQUES (trames qui suivent chaque note ou accord, ~85 ms) : avant que la corde ne perde ses aigus,
//      un micro (sensible a la vitesse de la corde) voit des harmoniques en 1/n, soit -6 dB/oct ; les positions
//      d'attaque et les notes differentes moyennent les creux. Le spectre de tout le jeu sert au plancher de bruit ;
//   2) plancher de bruit pris dans les silences : frequence au-dela de laquelle la DI n'a plus que du souffle ;
//   3) ajustement : spectre = |H_micro(f)| x ouverture(f) x pente du jeu (puissance de f) x gain.
//      Inconnues : resonance LC du micro (donc L, la capacite etant connue), pertes R_p, pente et gain.
// Trois modes : QUICK (jeu libre), STANDARD (notes seules puis accords), EXPERT (cordes a vide, milieu du manche,
// haut du manche, accords). Plus il y a de notes differentes, plus la pente du jeu se moyenne et plus le pic est sur.
//==============================================================================
#include "CoilEngine.h"

namespace coil
{
struct ProfileStep { const char* title; const char* hint; int hits; double activeSec; };
struct ProfileMode { const char* name; const char* desc; const char* duration; int numSteps; ProfileStep steps[4]; };

inline const ProfileMode& profileMode (int m)
{
    static const ProfileMode modes[3] = {
        { "QUICK", "Play freely, as usual.", "ABOUT 20 S", 1,
          { { "PLAY FREELY", "Riffs, single notes and chords, as you usually play.", 0, 18.0 } } },
        { "STANDARD", "Single notes, then chords.", "ABOUT 1 MIN", 2,
          { { "SINGLE NOTES", "One note at a time on every string, let each one ring.", 14, 6.0 },
            { "CHORDS", "Strum open and barre chords, let them ring.", 6, 5.0 } } },
        { "EXPERT", "Whole neck, then chords.", "ABOUT 2 MIN", 4,
          { { "OPEN STRINGS", "Pick each open string, low to high, let it ring.", 7, 5.0 },
            { "MID NECK", "One note per string, around frets 5 to 7.", 7, 4.0 },
            { "HIGH NECK", "One note per string, at fret 12 and above.", 7, 4.0 },
            { "CHORDS", "Chords low, middle and high on the neck, let them ring.", 8, 5.0 } } } };
    return modes[std::clamp (m, 0, 2)];
}

struct ProfileResult
{
    bool ok = false; juce::String message; int mode = 0, confidence = 0;     // 0 faible, 1 moyenne, 2 haute
    double L = 0, C = 0, Rp = 0, fitDb = 0, ceilHz = 20000, peakHz = 0, slope = 0;   // C = capacite propre + cable
    int frames = 0;
    std::vector<double> rawFreqs, rawDb;               // spectre moyen mesure (diagnostic)
    std::vector<double> freqs, measuredDb, fittedDb;   // reponse du micro deduite du jeu (points) et modele (trait), 0 dB a 500 Hz
};

class Profiler
{
public:
    enum State { idle, listening, ready };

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
        const int bins = N / 2 + 1;
        stepLtas.clear(); acc.assign ((size_t) bins, 0.0); atk.assign ((size_t) bins, 0.0); atkAbs.assign ((size_t) bins, 0.0); atkFrames = 0; attackLeft = 0; absAct.assign ((size_t) bins, 0.0); noiseAbs.assign ((size_t) bins, 0.0);
        stepFrames = actFrames = noiseFrames = 0; filled = 0; frameCount = 0;
        noiseDb = 0; prevDb = -200; lastOnset = -10; first = true;
        step = 0; hits = 0; activeSec = 0; quietFrames = 0; tooQuiet = false;
        fifo.reset();
        ++tick;
        state = listening;
    }
    void cancel() { state = idle; ++tick; }

    void nextStep()                       // NEXT : termine l'etape en cours si elle a assez de son
    {
        if (state.load() != listening) return;
        if (stepFrames >= 12) finishStep();
        else if (step + 1 < profileMode (mode).numSteps) { ++step; resetStep(); }
        else if (! stepLtas.empty()) state = ready;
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
    int mode = 0, step = 0, hits = 0; double activeSec = 0; bool tooQuiet = false;
    double stepProgress() const
    {
        const auto& s = profileMode (mode).steps[step];
        const double t = std::min (1.0, activeSec / s.activeSec);
        return s.hits > 0 ? 0.8 * std::min (1.0, (double) hits / s.hits) + 0.2 * t : t;
    }

    // ---- analyse (fil a part, apres l'ecoute : les donnees ne bougent plus)
    ProfileResult analyse (double Rdc, const GuitarSetup& gIn, const PickupDef& srcDef) const
    {
        ProfileResult r; r.mode = mode; r.frames = actFrames;
        if (stepLtas.empty() || actFrames < 30) { r.message = "NOT ENOUGH PLAYING : PLAY LOUDER OR LONGER"; return r; }
        const int bins = N / 2 + 1;
        std::vector<double> ltas ((size_t) bins, 0.0);
        // attaques, bruit de fond retire (mesure dans les silences) ; on garde la trace du rapport signal / bruit
        std::vector<double> snrOk ((size_t) bins, 1.0);
        if (atkFrames >= 8)
            for (int k = 0; k < bins; ++k)
            {
                const double a = atkAbs[(size_t) k] / atkFrames, nz = noiseFrames > 0 ? noiseAbs[(size_t) k] / noiseFrames : 0.0;
                ltas[(size_t) k] = std::max (a - nz, a * 0.05);
                snrOk[(size_t) k] = a > 20.0 * nz ? 1.0 : 0.0;          // 13 dB au-dessus du bruit
            }
        else for (auto& s : stepLtas) for (int k = 0; k < bins; ++k) ltas[(size_t) k] += s[(size_t) k] / (double) stepLtas.size();

        auto band = [&] (const std::vector<double>& v, double f, double halfOct)
        {
            const int k0 = std::max (1, (int) std::floor (f * std::pow (2.0, -halfOct) * N / sr));
            const int k1 = std::min (bins - 1, (int) std::ceil (f * std::pow (2.0, halfOct) * N / sr));
            double s = 0; for (int k = k0; k <= k1; ++k) s += v[(size_t) k];
            return s / std::max (1, k1 - k0 + 1);
        };
        // plafond : la ou le jeu ne depasse plus le bruit de 12 dB
        r.ceilHz = std::min (16000.0, sr * 0.45);
        if (noiseFrames >= 6)
            for (double f = 1000; f < r.ceilHz; f *= std::pow (2.0, 1.0 / 12.0))
            {
                const double snr = 10.0 * std::log10 ((band (absAct, f, 1.0 / 12.0) / actFrames + 1e-30) / (band (noiseAbs, f, 1.0 / 12.0) / noiseFrames + 1e-30));
                if (snr < 12.0) { r.ceilHz = f; break; }
            }

        const int nf = 72;
        std::vector<double> fq, md; std::vector<bool> good;
        for (int i = 0; i < nf; ++i)
        {
            const double f = 100.0 * std::pow (14000.0 / 100.0, (double) i / (nf - 1));
            if (f > r.ceilHz) break;
            fq.push_back (f); md.push_back (10.0 * std::log10 (band (ltas, f, 1.0 / 6.0) + 1e-30)); good.push_back (band (snrOk, f, 1.0 / 12.0) > 0.7);
        }
        r.rawFreqs = fq; r.rawDb = md;
        std::vector<size_t> fitIdx;
        for (size_t i = 0; i < fq.size(); ++i) if (fq[i] >= 350.0 && fq[i] <= std::min (10000.0, r.ceilHz) && good[i]) fitIdx.push_back (i);
        if (fitIdx.size() < 12) { r.message = "TOO MUCH NOISE ABOVE " + juce::String (r.ceilHz / 1000.0, 1) + " KHZ"; return r; }

        GuitarSetup g = gIn; g.boostCeilHz = 20000.0;
        const double Ctot = srcDef.C * 1e-12 + g.cableC;
        const double Lest = 0.8351 * std::pow (Rdc / 1e3, 0.8371);
        const double f0est = 1.0 / (twoPi * std::sqrt (Lest * Ctot));
        auto coilFor = [&] (const double* p)
        {
            PassiveCoil c; c.R = Rdc; c.C = srcDef.C * 1e-12; c.Rp = std::exp (p[1]);
            c.L = 1.0 / (std::pow (twoPi * std::exp (p[0]), 2.0) * Ctot);
            return c;
        };
        auto pickupDb = [&] (const PassiveCoil& c, double f)
        {
            return 20.0 * std::log10 (std::abs (passiveH (&c, 1, g, f))) + 20.0 * std::log10 (std::max (1e-6, aperture (srcDef.apKind, srcDef.apD, g, f)));
        };
        auto model = [&] (const double* p, double f) { const auto c = coilFor (p); return pickupDb (c, f) + p[2] + p[3] * std::log2 (f / 1000.0); };
        auto cost = [&] (const double* p)
        {
            double e = 0;
            for (auto i : fitIdx) { const double d = model (p, fq[i]) - md[i]; e += d * d; }
            e /= (double) fitIdx.size();
            e += 0.25 * std::pow ((p[0] - std::log (f0est)) / 0.6, 2.0) + 0.25 * std::pow ((p[1] - std::log (std::max (100e3, (double) srcDef.Rp))) / 0.5, 2.0)
               + 0.25 * std::pow ((p[3] + 6.0) / 1.5, 2.0);       // corde vue par le micro a l'attaque : -6 dB/oct
            if (p[0] < std::log (700.0) || p[0] > std::log (16000.0)) e += 1e6;
            if (p[1] < std::log (30e3) || p[1] > std::log (10e6)) e += 1e6;
            if (p[3] < -30.0 || p[3] > 6.0) e += 1e6;
            return e;
        };
        double best[4] {}, bestCost = 1e30;
        for (double kf : { 0.6, 1.0, 1.6 })
            for (double rp : { 200e3, 800e3 })
            {
                double p0[4] = { std::log (f0est * kf), std::log (rp), 0.0, -6.0 };
                double m = 0; for (auto i : fitIdx) m += md[i] - model (p0, fq[i]); p0[2] = m / (double) fitIdx.size();
                const double steps[4] = { 0.3, 0.6, 3.0, 3.0 };
                double out[4]; const double c = nelderMead<4> (cost, p0, steps, out, 900);
                if (c < bestCost) { bestCost = c; std::copy (out, out + 4, best); }
            }
        const auto fitted = coilFor (best);
        double res = 0; for (auto i : fitIdx) { const double d = model (best, fq[i]) - md[i]; res += d * d; }
        r.fitDb = std::sqrt (res / (double) fitIdx.size());
        r.L = fitted.L; r.C = Ctot; r.Rp = fitted.Rp; r.slope = best[3];
        double pk = 0, pkDb = -1e9;
        for (double f = 300; f < 15000; f *= 1.01) { const double d = 20.0 * std::log10 (std::abs (passiveH (&fitted, 1, g, f))); if (d > pkDb) { pkDb = d; pk = f; } }
        r.peakHz = pk;

        // reponse deduite (jeu - pente) et modele, ramenes a 0 dB a 500 Hz
        const double ref = pickupDb (fitted, 500.0);
        for (size_t i = 0; i < fq.size(); ++i)
        {
            if (fq[i] < 300.0) continue;
            r.freqs.push_back (fq[i]);
            r.measuredDb.push_back (md[i] - best[2] - best[3] * std::log2 (fq[i] / 1000.0) - ref);
            r.fittedDb.push_back (pickupDb (fitted, fq[i]) - ref);
        }
        const bool seesPeak = r.ceilHz > 1.15 * pk;
        r.confidence = (r.fitDb < 1.3 && r.ceilHz > 1.6 * pk && actFrames >= 150) ? 2 : ((r.fitDb < 2.5 && seesPeak && actFrames >= 60) ? 1 : 0);
        if (mode == 0) r.confidence = std::min (r.confidence, 1);      // QUICK : estimation rapide, jamais « haute »
        r.ok = r.confidence >= 1;
        r.message = r.ok ? juce::String ("PROFILED")
                         : (! seesPeak ? juce::String ("TOO MUCH NOISE : THE PICKUP PEAK IS HIDDEN") : juce::String ("NOT ENOUGH NOTES : TRY STANDARD OR EXPERT"));
        return r;
    }

    int activeFrames() const { return actFrames; }

private:
    void resetStep() { std::fill (acc.begin(), acc.end(), 0.0); stepFrames = 0; hits = 0; activeSec = 0; }

    void finishStep()
    {
        std::vector<double> l (acc.size());
        for (size_t k = 0; k < acc.size(); ++k) l[k] = acc[k] / std::max (1, stepFrames);
        stepLtas.push_back (std::move (l));
        if (step + 1 >= profileMode (mode).numSteps) { state = ready; return; }
        ++step; resetStep();
    }

    void consume (const float* x, int n)
    {
        for (int i = 0; i < n && state.load() == listening; ++i)
        {
            frame[(size_t) filled++] = x[i];
            if (filled == N) { analyseFrame(); std::copy (frame.begin() + hop, frame.end(), frame.begin()); filled = N - hop; }
        }
    }

    void analyseFrame()
    {
        ++frameCount;
        const double t = frameCount * (double) hop / sr;
        double e = 0; for (int i = 0; i < N; ++i) e += (double) frame[(size_t) i] * frame[(size_t) i];
        const double db = 10.0 * std::log10 (e / N + 1e-20);
        if (first) { noiseDb = db; first = false; }
        else if (db < noiseDb) noiseDb = db; else noiseDb += 0.02;
        const bool active = db > noiseDb + 15.0 && db > -66.0;
        quietFrames = active ? 0 : quietFrames + 1;
        tooQuiet = quietFrames > (int) (2.0 * sr / hop);
        const bool quiet = db < noiseDb + 5.0;
        if (active && db - prevDb > 4.5 && t - lastOnset > 0.15) { ++hits; lastOnset = t; attackLeft = 2; }
        prevDb = db;
        if (active || quiet)
        {
            for (int i = 0; i < N; ++i) work[(size_t) i] = frame[(size_t) i] * window[(size_t) i];
            std::fill (work.begin() + N, work.end(), 0.0f);
            fft->performFrequencyOnlyForwardTransform (work.data());
            const int bins = N / 2 + 1;
            if (active)
            {
                const int k0 = (int) (80.0 * N / sr), k1 = std::min (bins - 1, (int) (10000.0 * N / sr));
                double tot = 0; for (int k = k0; k <= k1; ++k) tot += (double) work[(size_t) k] * work[(size_t) k];
                for (int k = 0; k < bins; ++k)
                {
                    const double p = (double) work[(size_t) k] * work[(size_t) k];
                    acc[(size_t) k] += p / (tot + 1e-30); absAct[(size_t) k] += p;
                    if (attackLeft > 0) { atk[(size_t) k] += p / (tot + 1e-30); atkAbs[(size_t) k] += p; }
                }
                if (attackLeft > 0) ++atkFrames;
                ++stepFrames; ++actFrames; activeSec += hop / sr;
            }
            else
            {
                for (int k = 0; k < bins; ++k) noiseAbs[(size_t) k] += (double) work[(size_t) k] * work[(size_t) k];
                ++noiseFrames;
            }
        }
        if (attackLeft > 0) --attackLeft;
        const auto& s = profileMode (mode).steps[step];
        if ((s.hits == 0 || hits >= s.hits) && activeSec >= s.activeSec) finishStep();
        ++tick;
    }

    double sr = 48000; int order = 12, N = 4096, hop = 2048;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, ring, work, frame;
    juce::AbstractFifo fifo { 1 };
    int attackLeft = 0, atkFrames = 0;
    int filled = 0, stepFrames = 0, actFrames = 0, noiseFrames = 0, quietFrames = 0;
    juce::int64 frameCount = 0;
    double noiseDb = 0, prevDb = -200, lastOnset = -10; bool first = true;
    std::vector<double> acc, atk, atkAbs, absAct, noiseAbs;
    std::vector<std::vector<double>> stepLtas;
};
} // namespace coil
