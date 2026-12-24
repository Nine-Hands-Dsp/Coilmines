// Outil hors plugin : tests du moteur de COILMINES + captures PNG de la vraie fenetre (meme code que le plugin).
//  1) la reponse du filtre (phase minimale) suit la courbe du modele ;
//  2) le profil par ecoute retrouve un micro connu a partir d'un jeu simule (bout en bout, par le processeur) ;
//  3) captures : facade, profil (modes, EARBUD, balayage, ecoute, resultat). COIL_QUICK=1 : un seul cas de profil.
#include "BinaryData.h"
#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;

static void pump (int n) { for (int i = 0; i < n; ++i) MessageManager::getInstance()->runDispatchLoopUntil (20); }

static void snap (CoilminesEditor& ed, const File& f)
{
    ed.forceRenderScale (2.0f);
    pump (6);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f);
    f.deleteFile();
    PNGImageFormat png; FileOutputStream os (f);
    png.writeImageToStream (img, os);
    std::cout << "capture " << f.getFileName() << " " << img.getWidth() << "x" << img.getHeight() << std::endl;
}

// jeux de micros de test (les presets d'usine ont ete retires en 1.9.0)
static const CoilPreset testSets[] =
{
    { "Default",          "NONE",   "NONE",   "NONE",   "NONE",   0, 100, 0, 0, 0, 0, false },
    { "Nazgul 7 Metal",   "PM-022", "PM-023", "PM-058", "PM-021", 0, 100, 0, 0, 0, 0, false },
    { "EMG 81 / 85",      "PM-033", "PM-034", "PM-035", "PM-034", 0, 100, 0, 0, 0, 0, false },
    { "Fluence Modern 7", "PM-041", "PM-042", "PM-039", "PM-040", 0, 100, 0, 0, 0, 0, false },
    { "Strat Vintage",    "PM-008", "PM-006", "PM-011", "PM-009", 0, 100, 0, 0, 0, 0, false },
};
static void useSet (CoilminesProcessor& p, int k) { p.applyPreset (testSets[k]); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File out (argc > 1 ? argv[1] : ".");
    const double sr = 48000.0; const int bs = 256;
    int failures = 0;

    // ------------------------------------------------------------------ 0) profil d'une vraie DI : CoilminesRender <dossier> --wav di.wav
    if (argc > 3 && String (argv[2]) == "--wav")
    {
        AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (File (argv[3])));
        if (rd == nullptr) { std::cout << "WAV illisible" << std::endl; return 1; }
        const double fsr = rd->sampleRate; const int n = (int) rd->lengthInSamples;
        AudioBuffer<float> wav ((int) rd->numChannels, n); rd->read (&wav, 0, n, 0, true, true);
        // le debut de la prise (silence) est repete pour l'etape SILENCE (2,5 s)
        int quiet = 0; while (quiet < n && std::abs (wav.getSample (0, quiet)) < 0.003f) ++quiet;
        quiet = jmax (256, quiet - (int) (0.05 * fsr));
        std::vector<float> take;
        while ((int) take.size() < (int) (3.0 * fsr)) for (int i = 0; i < quiet && (int) take.size() < (int) (3.0 * fsr); ++i) take.push_back (wav.getSample (0, i));
        for (int i = 0; i < n; ++i) take.push_back (wav.getSample (0, i));
        std::cout << "DI : " << n / fsr << " s a " << fsr << " Hz, silence de tete " << quiet / fsr << " s" << std::endl;
        const int pos = argc > 4 ? String (argv[4]).getIntValue() : 1;
        CoilminesProcessor p2;
        p2.setPlayConfigDetails (1, 2, fsr, bs);
        p2.prepareToPlay (fsr, bs);
        { CoilminesProcessor::Calibration c; c.name = "DI test"; p2.setCalibration (c); }
        pump (5);
        const char* mn[3] = { "QUICK", "STANDARD", "EXPERT" };
        for (int mode : { 0, 1, 2 })
        {
            p2.startProfile (pos, mode);
            AudioBuffer<float> buf (2, bs); MidiBuffer midi;
            for (size_t q = 0; q + bs <= take.size(); q += bs)
            {
                buf.copyFrom (0, 0, take.data() + q, bs); buf.copyFrom (1, 0, take.data() + q, bs);
                p2.processBlock (buf, midi);
                if ((q / bs) % 4 == 0) pump (1);
            }
            for (int k = 0; k < 6 && p2.calState.load() == CoilminesProcessor::calListening; ++k) { p2.nextProfileStep(); pump (2); }
            for (int k = 0; k < 600 && p2.calState.load() == CoilminesProcessor::calAnalysing; ++k) pump (1);
            const auto r = p2.lastProfile();
            std::cout << mn[mode] << " : " << r.message << "  pic " << (int) r.peakHz << " Hz  L " << String (r.L, 2) << " H  Rp " << (int) (r.Rp / 1e3)
                      << " k  pente " << String (r.slope, 1) << " dB/oct  fit " << String (r.fitDb, 2) << " dB  stab " << String (r.stability, 2)
                      << " dB  attaques " << r.attacks << "  plafond " << (int) r.ceilHz << " Hz  confiance " << r.confidence << std::endl;
            if (mode == 2)
            {
                for (size_t i = 0; i < r.rawFreqs.size(); i += 2) std::cout << "   " << (int) r.rawFreqs[i] << " Hz  " << String (r.rawDb[i], 1) << " dB" << std::endl;
                if (r.ok) p2.acceptProfile();
                std::unique_ptr<AudioProcessorEditor> ed (p2.createEditor());
                auto* ce = dynamic_cast<CoilminesEditor*> (ed.get());
                ce->setScaledHeight (CoilminesEditor::sizeHeight (2));
                p2.calState = r.ok ? CoilminesProcessor::calDone : CoilminesProcessor::calFailed;
                pump (6);
                ce->openCalibration (2);
                snap (*ce, out.getChildFile ("capture_di_profile.png"));
            }
        }
        return 0;
    }

    // ------------------------------------------------------------------ 1) reponse impulsionnelle contre modele
    {
        CoilminesProcessor proc;
        proc.setPlayConfigDetails (1, 2, sr, bs);
        proc.prepareToPlay (sr, bs);
        pump (5);
        for (int preset : { 0, 1, 2, 4 })
        {
            useSet (proc, preset);
            proc.setParamValue ("match", 0.0f);
            proc.guardEnabled = false;                  // une impulsion dans le silence declencherait le garde-souffle
            proc.setParamValue ("peak", 0.0f);          // pas de protection des cretes : on mesure le filtre seul
            pump (8);
            AudioBuffer<float> buf (2, bs); MidiBuffer midi;
            for (int b = 0; b < 200; ++b) { buf.clear(); proc.processBlock (buf, midi); pump (b % 20 == 0 ? 1 : 0); }   // fondu de la convolution termine
            std::vector<float> ir;
            for (int b = 0; b < 32; ++b)
            {
                buf.clear(); if (b == 0) buf.setSample (0, 0, 0.01f);
                proc.processBlock (buf, midi);
                for (int i = 0; i < bs; ++i) ir.push_back (buf.getSample (0, i) / 0.01f);
            }
            // spectre de la reponse mesuree contre la courbe du modele
            const int order = 13, N = 1 << order;
            dsp::FFT fft (order); std::vector<float> d ((size_t) N * 2, 0.0f);
            for (int i = 0; i < jmin (N, (int) ir.size()); ++i) d[(size_t) i] = ir[(size_t) i];
            fft.performFrequencyOnlyForwardTransform (d.data());
            const auto& disp = proc.display();
            double worst = 0;
            for (size_t k = 0; k < disp.freqs.size(); ++k)
            {
                const double fr = disp.freqs[k]; if (fr < 60 || fr > 16000) continue;
                const int bin = (int) std::round (fr * N / sr);
                const double meas = 20.0 * std::log10 (std::max (1e-9f, d[(size_t) bin]));
                worst = std::max (worst, std::abs (meas - disp.db[k]));
            }
            std::cout << "IR " << testSets[preset].name << " : ecart max modele / filtre = " << worst << " dB" << std::endl;
            if (worst > 0.8) ++failures;
            if (preset == 0)
            {
                double mx = 0; for (double v : disp.db) mx = std::max (mx, std::abs (v));
                std::cout << "DEFAULT (aucun micro cible) : ecart max a la DI = " << mx << " dB  cible : " << disp.target << std::endl;
                if (mx > 0.05) ++failures;
            }
        }
    }

    // ------------------------------------------------------------------ 2) profil par ecoute, de bout en bout
    // DI synthetique : cordes pincees (position d'attaque variable), notes puis accords, passees dans un micro CONNU
    // (charge par la guitare, avec son ouverture), plus un souffle a -84 dBFS. Le profil doit retrouver ce micro.
    struct Truth { double L, Rp, R = 12e3; };
    auto makeTake = [&] (const Truth& tr, int mode, unsigned seed)
    {
        Random rnd ((int64) seed);
        const double open[7] = { 51.91, 77.78, 103.83, 138.59, 185.00, 233.08, 311.13 };
        std::vector<float> y ((size_t) (sr * 3.0), 0.0f);           // 3 s de silence au debut (etape SILENCE)
        auto pluck = [&] (std::vector<float>& out, size_t at, double f, double amp, double dur)
        {
            const int P = jmax (2, (int) std::round (sr / f));
            const double pos = 0.08 + 0.22 * rnd.nextDouble();            // position d'attaque (fraction de la corde)
            std::vector<float> line ((size_t) P);
            for (int i = 0; i < P; ++i)
            {
                const double xx = (double) i / P;
                line[(size_t) i] = (float) (xx < pos ? xx / pos : (1.0 - xx) / (1.0 - pos)) * 2.0f - 1.0f + 0.001f * (rnd.nextFloat() * 2 - 1);
            }
            const float bright = 0.04f + 0.16f * rnd.nextFloat();       // pertes de la corde : aigus qui s'eteignent plus vite
            if (out.size() < at + (size_t) (dur * sr)) out.resize (at + (size_t) (dur * sr), 0.0f);
            float prev = line[0], lp = 0.0f;
            // mediator reel : relachement progressif (passe-bas du 1er ordre entre 1,5 et 5 kHz), comme sur une vraie DI
            const float a = (float) std::exp (-2.0 * MathConstants<double>::pi * (1500.0 + 3500.0 * rnd.nextDouble()) / sr);
            for (int i = 0; i < (int) (dur * sr); ++i)
            {
                const int j = i % P, jn = (i + 1) % P; const float o = line[(size_t) j];
                line[(size_t) j] = 0.9985f * ((1.0f - bright * 0.5f) * line[(size_t) j] + bright * 0.5f * line[(size_t) jn]);
                lp = (1.0f - a) * (o - prev) + a * lp;
                out[at + (size_t) i] += (float) amp * 4.0f * lp;      // le micro voit la VITESSE de la corde
                prev = o;
            }
        };
        auto note = [&] (double f, double dur) { const size_t at = y.size(); pluck (y, at, f, 0.10 + 0.08 * rnd.nextDouble(), dur); y.resize (y.size() + (size_t) (0.05 * sr), 0.0f); };
        auto chord = [&] (int fret, double dur)
        {
            const size_t at = y.size();
            for (int st = 0; st < 6; ++st) { std::vector<float> tmp; pluck (tmp, 0, open[st + 1] * std::pow (2.0, (fret + (st % 3 == 1 ? 2 : 0)) / 12.0), 0.06, dur);
                                             if (y.size() < at + (size_t) (st * 0.012 * sr) + tmp.size()) y.resize (at + (size_t) (st * 0.012 * sr) + tmp.size(), 0.0f);
                                             for (size_t i = 0; i < tmp.size(); ++i) y[at + (size_t) (st * 0.012 * sr) + i] += tmp[i]; }
            y.resize (y.size() + (size_t) (0.3 * sr), 0.0f);
        };
        if (mode == 0) { for (int i = 0; i < 64; ++i) (i % 5 == 4) ? chord (rnd.nextInt (10), 0.9) : note (open[rnd.nextInt (7)] * std::pow (2.0, rnd.nextInt (13) / 12.0), 0.45); }
        else
        {
            for (int fr : { 0, 6, 13 }) for (int pass = 0; pass < 2; ++pass) for (int st = 0; st < 7; ++st) note (open[st] * std::pow (2.0, (fr + pass) / 12.0), 0.9);
            for (int i = 0; i < 14; ++i) chord ((i * 2) % 15, 1.2);
        }
        y.resize (y.size() + (size_t) sr, 0.0f);
        // micro connu : H charge (500 k / 1 M / 3 m) x ouverture humbucker, par FFT
        int o = 1; while ((1 << o) < (int) y.size()) ++o;
        const int NN = 1 << o; dsp::FFT f (o);
        std::vector<dsp::Complex<float>> a ((size_t) NN), A ((size_t) NN);
        for (size_t i = 0; i < y.size(); ++i) a[i] = { y[i], 0.0f };
        f.perform (a.data(), A.data(), false);
        coil::GuitarSetup g; coil::PassiveCoil pc { tr.R, tr.L, 115.5e-12, tr.Rp };
        for (int k = 0; k < NN; ++k)
        {
            const double fr = (k <= NN / 2 ? k : NN - k) * sr / NN;
            auto h = coil::passiveH (&pc, 1, g, std::max (1.0, fr)) * coil::aperture (0, 0.018, g, std::max (1.0, fr));
            if (k > NN / 2) h = std::conj (h);
            A[(size_t) k] *= std::complex<float> ((float) h.real(), (float) h.imag());
        }
        f.perform (A.data(), a.data(), true);
        std::vector<float> out (y.size());
        for (size_t i = 0; i < y.size(); ++i) out[i] = a[i].real() + 6e-5f * (rnd.nextFloat() * 2 - 1);
        return out;
    };
    auto truePeak = [&] (const Truth& tr)
    {
        coil::GuitarSetup g; coil::PassiveCoil pc { tr.R, tr.L, 115.5e-12, tr.Rp };
        double pk = 0, best = -1e9; for (double f = 300; f < 15000; f *= 1.01) { const double d = std::abs (coil::passiveH (&pc, 1, g, f)); if (d > best) { best = d; pk = f; } }
        return pk;
    };
    CoilminesProcessor proc;
    proc.setPlayConfigDetails (1, 2, sr, bs);
    proc.prepareToPlay (sr, bs);
    { CoilminesProcessor::Calibration c; proc.setCalibration (c); }     // guitare par defaut : 12 k, 500 k, 1 M, 3 m
    pump (5);
    auto runTake = [&] (const std::vector<float>& take, int mode, int stopAt = -1)
    {
        proc.startProfile (1, mode);
        AudioBuffer<float> buf (2, bs); MidiBuffer midi;
        for (size_t pos = 0; pos + bs <= take.size(); pos += bs)
        {
            buf.copyFrom (0, 0, take.data() + pos, bs); buf.copyFrom (1, 0, take.data() + pos, bs);
            proc.processBlock (buf, midi);
            if ((pos / bs) % 4 == 0) pump (1);
            if (stopAt > 0 && (int) pos > stopAt) return;
            if (proc.calState.load() != CoilminesProcessor::calListening) break;
        }
        for (int k = 0; k < 20 && proc.calState.load() == CoilminesProcessor::calListening; ++k) { proc.nextProfileStep(); pump (2); }
        for (int k = 0; k < 400 && proc.calState.load() == CoilminesProcessor::calAnalysing; ++k) pump (1);
    };
    const char* modeNames[3] = { "QUICK", "STANDARD", "EXPERT" };
    unsigned seed = 11;
    for (const Truth tr : { Truth { 2.6, 1.5e6, 6.2e3 }, Truth { 4.0, 300e3, 8.5e3 }, Truth { 7.0, 550e3, 12e3 }, Truth { 11.0, 900e3, 17e3 } })   // DCR vraie inconnue du plugin (12 k par defaut)
        for (int mode : { 0, 1, 2 })
        {
            if (getenv ("COIL_QUICK") != nullptr && (mode != 2 || tr.L != 7.0)) continue;    // captures seules
            runTake (makeTake (tr, mode, seed++), mode);
            const auto r = proc.lastProfile();
            const double tp = truePeak (tr);
            // ecart de reponse (modele ajuste contre vrai micro, 300 Hz - 8 kHz, normalise a 500 Hz)
            coil::GuitarSetup g; coil::PassiveCoil t { tr.R, tr.L, 115.5e-12, tr.Rp }, m { 12e3, r.L, r.C - g.cableC, r.Rp };
            auto dbOf = [&] (const coil::PassiveCoil& c, double f) { return 20.0 * std::log10 (std::abs (coil::passiveH (&c, 1, g, f))); };
            double worst = 0;
            for (double f = 300; f < 8000; f *= 1.05) worst = std::max (worst, std::abs ((dbOf (m, f) - dbOf (m, 500)) - (dbOf (t, f) - dbOf (t, 500))));
            std::cout << "PROFIL " << modeNames[mode] << "  vrai micro R " << tr.R / 1e3 << " k, L " << tr.L << " H, Rp " << tr.Rp / 1e3 << " k, pic " << (int) tp << " Hz  ->  "
                      << r.message << "  pic " << (int) r.peakHz << " Hz (" << String ((r.peakHz / tp - 1) * 100, 1) << " %)  L " << String (r.L, 2)
                      << "  Rp " << (int) (r.Rp / 1e3) << " k  fit " << String (r.fitDb, 2) << " dB  confiance " << r.confidence
                      << "  stab " << String (r.stability, 2) << " dB  plafond " << (int) r.ceilHz << " Hz  ecart de reponse max " << String (worst, 2) << " dB" << std::endl;
            if (getenv ("COIL_DEBUG") != nullptr)
                for (size_t i = 0; i < r.rawFreqs.size(); i += 3)
                {
                    const double f = r.rawFreqs[i];
                    const double tru = dbOf (t, f) + 20.0 * std::log10 (coil::aperture (0, 0.018, g, f)) - 6.0 * std::log2 (f / 1000.0);
                    std::cout << "   f " << (int) f << "  mesure " << String (r.rawDb[i], 1) << "  vrai(-6dB/oct) " << String (tru, 1) << "  diff " << String (r.rawDb[i] - tru, 1) << "\n";
                }
            if (worst > 5.0) ++failures;              // jeu reel : excitation inconnue (mediator) -> estimation approchee
        }

    // ------------------------------------------------------------------ 2a) EARBUD : balayage par une oreillette posee sur le micro (bout en bout)
    {
        { CoilminesProcessor::Calibration c; c.name = "Spira T-407"; proc.setCalibration (c); }
        const double Ltrue = 6.1, Ctrue = 425e-12, Rptrue = 380e3;                  // C : propre + cable
        const auto spec = proc.sweepSpec;
        const int total = spec.totalSamples (sr);
        int ord = 1; while ((1 << ord) < total * 2) ++ord;
        const int NN = 1 << ord;
        dsp::FFT fft (ord);
        std::vector<dsp::Complex<float>> xs ((size_t) NN), XS ((size_t) NN);
        for (int i = 0; i < total; ++i) xs[(size_t) i] = { coil::sweepSample (spec, sr, i), 0.0f };
        fft.perform (xs.data(), XS.data(), false);
        coil::GuitarSetup g; g.cableC = 0;
        coil::PassiveCoil pc { 12e3, Ltrue, Ctrue, Rptrue };
        for (int k = 0; k < NN; ++k)
        {
            const double f = (k <= NN / 2 ? k : k - NN) * sr / NN;
            const auto h = coil::passiveH (&pc, 1, g, std::abs (f));
            std::complex<double> H = std::complex<double> (0.0, 2e-4 * f) * (f >= 0 ? h : std::conj (h));   // couplage de l'oreillette : jw
            XS[(size_t) k] = XS[(size_t) k] * std::complex<float> ((float) H.real(), (float) H.imag());
        }
        fft.perform (XS.data(), xs.data(), true);
        Random rnd (5);
        proc.startProfile (1, CoilminesProcessor::modeEarbud);
        AudioBuffer<float> buf (2, bs); MidiBuffer midi;
        for (int q = 0; q < total + bs; q += bs)
        {
            for (int i = 0; i < bs; ++i)
            {
                const int n = q + i;
                const float v = (n < total ? xs[(size_t) n].real() : 0.0f) + 2e-5f * (rnd.nextFloat() * 2 - 1);
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            proc.processBlock (buf, midi);
        }
        for (int k = 0; k < 400 && proc.calState.load() == CoilminesProcessor::calAnalysing; ++k) pump (1);
        const auto r = proc.lastProfile();
        std::cout << "EARBUD : " << r.message << "  L " << String (r.L, 3) << " H (vrai " << Ltrue << ")  C " << roundToInt (r.C * 1e12) << " pF (vrai " << Ctrue * 1e12
                  << ")  Rp " << roundToInt (r.Rp / 1e3) << " k (vrai " << Rptrue / 1e3 << ")  fit " << String (r.fitDb, 3) << " dB  confiance " << r.confidence << std::endl;
        if (! r.ok || std::abs (r.L / Ltrue - 1) > 0.05 || std::abs (r.C / Ctrue - 1) > 0.08) ++failures;
        proc.cancelProfile(); proc.calState = CoilminesProcessor::calIdle;
    }

    // ------------------------------------------------------------------ 2c) MORPH > 100 % : caractere intensifie
    {
        useSet (proc, 4);                    // Strat Vintage
        proc.setParamValue ("match", 1.0f);
        auto at = [&] (double fq) { const auto& d = proc.display(); size_t k = 0; while (k + 1 < d.freqs.size() && d.freqs[k] < fq) ++k; return d.db[k]; };
        proc.setParamValue ("morph", 100.0f); pump (6); const double a100 = at (5000) - at (500);
        proc.setParamValue ("morph", 200.0f); pump (6); const double a200 = at (5000) - at (500);
        std::cout << "MORPH : ecart 5 kHz / 500 Hz = " << String (a100, 1) << " dB a 100 %, " << String (a200, 1) << " dB a 200 %" << std::endl;
        if (! (a200 > a100 * 1.35)) ++failures;
        proc.setParamValue ("morph", 100.0f); proc.setParamValue ("match", 0.0f); pump (4);
    }

    // ------------------------------------------------------------------ 2b) guitares enregistrees (nom, sauvegarde, rechargement)
    {
        auto c0 = proc.calibration();
        proc.saveGuitarAs ("Test Guitar A");
        auto c = proc.calibration(); c.dcrBridge = 15.55; proc.setCalibration (c);
        proc.newGuitar ("Test Guitar B");
        const bool okNew = proc.calibration().dcrBridge == 12.0 && proc.guitarName() == "Test Guitar B";
        const bool okLoad = proc.loadGuitar ("Test Guitar A") && std::abs (proc.calibration().dcrBridge - 15.55) < 1e-6;
        proc.renameGuitar ("Test Guitar A2");
        const bool okRename = CoilminesProcessor::guitarNames().contains ("Test Guitar A2") && ! CoilminesProcessor::guitarNames().contains ("Test Guitar A");
        MemoryBlock st; proc.getStateInformation (st);
        proc.loadGuitar ("Test Guitar B");
        proc.setStateInformation (st.getData(), (int) st.getSize());
        const bool okState = proc.guitarName() == "Test Guitar A2";
        proc.deleteGuitar ("Test Guitar A2"); proc.deleteGuitar ("Test Guitar B");
        std::cout << "GUITARES : nouvelle " << okNew << "  rechargement " << okLoad << "  renommage " << okRename << "  projet " << okState << std::endl;
        if (! (okNew && okLoad && okRename && okState)) ++failures;
        c0.name = "Spira T-407"; proc.setCalibration (c0);
    }

    // ------------------------------------------------------------------ 3) captures
    {
        useSet (proc, 1);
        pump (5);
        std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
        auto* ce = dynamic_cast<CoilminesEditor*> (ed.get());
        ce->setScaledHeight (CoilminesEditor::sizeHeight (2));
        pump (10);
        ce->openCalibration (2);
        proc.calState = proc.lastProfile().ok ? CoilminesProcessor::calDone : CoilminesProcessor::calFailed;
        pump (4);
        snap (*ce, out.getChildFile ("capture_cal_result.png"));
        proc.acceptProfile();
        pump (10);
        ce->openCalibration (2);
        snap (*ce, out.getChildFile ("capture_cal_profile.png"));
        ce->openCalibration (3);
        snap (*ce, out.getChildFile ("capture_cal_earbud.png"));
        proc.startProfile (1, CoilminesProcessor::modeEarbud);
        { AudioBuffer<float> b (2, bs); MidiBuffer m; for (int k = 0; k < (int) (sr * 3.5) / bs; ++k) { b.clear(); proc.processBlock (b, m); } }
        pump (6);
        snap (*ce, out.getChildFile ("capture_cal_sweep.png"));
        proc.cancelProfile(); proc.calState = CoilminesProcessor::calIdle;
        ce->openCalibration (2);
        runTake (makeTake ({ 7.0, 450e3 }, 2, 99), 2, (int) (sr * 18));
        pump (6);
        snap (*ce, out.getChildFile ("capture_cal_listening.png"));
        proc.cancelProfile();
        std::unique_ptr<AudioProcessorEditor> ed2 (proc.createEditor());
        auto* c2 = dynamic_cast<CoilminesEditor*> (ed2.get());
        c2->setScaledHeight (CoilminesEditor::sizeHeight (2));
        pump (10);
        snap (*c2, out.getChildFile ("capture_facade.png"));
        {   // ecran de choix du micro (marques / modeles)
            const int keep = roundToInt (proc.plain ("aBridge"));
            proc.setParamValue ("aBridge", (float) CoilminesProcessor::targetIndexOf ("PM-022"));
            pump (4);
            c2->openPicker();
            pump (4);
            snap (*c2, out.getChildFile ("capture_picker.png"));
            c2->closePicker (true);
            proc.setParamValue ("aBridge", (float) keep);
            pump (4);
        }
        proc.setParamValue ("abc", 1.0f); useSet (proc, 3); proc.setParamValue ("position", 1.0f);
        pump (12);
        snap (*c2, out.getChildFile ("capture_fluence_both.png"));
        {   // etats : jeu C, Level Match allume, BYPASS coupe, reglages +/-, filtres 6 cordes / simple / passif (+ ecran de choix)
            useSet (proc, 4); proc.setParamValue ("position", 2.0f);
            proc.setParamValue ("abc", 2.0f); proc.setParamValue ("match", 1.0f); proc.setParamValue ("footswitch", 0.0f);
            proc.setParamValue ("magnet", 40.0f); proc.setParamValue ("output", -6.0f); proc.setParamValue ("chime", -100.0f);
            proc.setParamValue ("fStrings", 0.0f); proc.setParamValue ("fCoil", 0.0f); proc.setParamValue ("fActive", 0.0f); proc.setParamValue ("fOn", 1.0f);
            pump (14);
            snap (*c2, out.getChildFile ("capture_states.png"));
            proc.setParamValue ("fStrings", 1.0f);           // 7 cordes + simple : filtre des cordes relache
            c2->openPicker(); pump (6);
            snap (*c2, out.getChildFile ("capture_picker_single.png"));
            c2->closePicker (true);
            proc.setParamValue ("abc", 0.0f); proc.setParamValue ("match", 0.0f); proc.setParamValue ("footswitch", 1.0f);
            proc.setParamValue ("fCoil", 1.0f); proc.setParamValue ("fOn", 0.0f); proc.setParamValue ("magnet", 0.0f); proc.setParamValue ("output", 0.0f); proc.setParamValue ("chime", 0.0f);
            pump (6);
        }
        {   // calibrage pilote par de vrais clics dans l'ecran (zones reelles apres la reduction de l'ecran du skin)
            int bad = 0;
            auto check = [&] (bool ok, const char* what) { if (! ok) { ++bad; std::cout << "  CALIBRATE ECHEC : " << what << std::endl; } };
            proc.cancelProfile(); proc.calState = CoilminesProcessor::calIdle;
            auto c0 = proc.calibration(); c0.measured[0] = c0.measured[1] = false; proc.setCalibration (c0);
            c2->closePicker (true); pump (4);
            c2->clickAt ("calOpen"); pump (2);            check (c2->isCalOpen(), "bouton CALIBRATE de l'ecran");
            c2->clickAt ("pos0"); pump (1);               check (c2->calPosSel() == 0, "choix NECK");
            c2->clickAt ("pos1"); pump (1);               check (c2->calPosSel() == 1, "choix BRIDGE");
            for (int m : { 0, 1, 3, 2 }) { c2->clickAt ("card" + String (m)); pump (1); check (c2->calModeSel() == m, "carte de mode"); }
            c2->clickAt ("btn0"); pump (2);               check (proc.calState.load() == CoilminesProcessor::calListening, "START");
            const auto take = makeTake ({ 7.0, 550e3 }, 2, 77);
            AudioBuffer<float> buf (2, bs); MidiBuffer midi;
            for (size_t q = 0; q + bs <= take.size() && proc.calState.load() == CoilminesProcessor::calListening; q += bs)
            {
                buf.copyFrom (0, 0, take.data() + q, bs); buf.copyFrom (1, 0, take.data() + q, bs);
                proc.processBlock (buf, midi);
                if ((q / bs) % 4 == 0) pump (1);
            }
            for (int k = 0; k < 20 && proc.calState.load() == CoilminesProcessor::calListening; ++k) { c2->clickAt ("btn1"); pump (2); }   // NEXT STEP / FINISH
            for (int k = 0; k < 600 && proc.calState.load() == CoilminesProcessor::calAnalysing; ++k) pump (1);
            check (proc.calState.load() == CoilminesProcessor::calDone, "analyse du jeu (EXPERT)");
            snap (*c2, out.getChildFile ("capture_ui_cal_result.png"));
            c2->clickAt ("btn3"); pump (4);               check (proc.calibration().measured[1] && proc.calState.load() == CoilminesProcessor::calIdle, "KEEP");
            c2->clickAt ("card3"); pump (1); c2->clickAt ("btn0"); pump (2);
            check (proc.calState.load() == CoilminesProcessor::calSweeping, "START en EARBUD");
            { AudioBuffer<float> b2 (2, bs); for (int k = 0; k < (int) (sr * 1.0) / bs; ++k) { b2.clear(); proc.processBlock (b2, midi); } }
            pump (3);
            c2->clickAt ("btn5"); pump (2);               check (proc.calState.load() == CoilminesProcessor::calIdle, "CANCEL du balayage");
            c2->clickAt ("card1"); pump (1); c2->clickAt ("btn0"); pump (2);
            c2->clickAt ("btn2"); pump (2);               check (proc.calState.load() != CoilminesProcessor::calListening, "CANCEL de l'ecoute");
            proc.calState = CoilminesProcessor::calIdle;
            c2->clickAt ("calClose"); pump (2);           check (! c2->isCalOpen(), "CLOSE");
            c2->clickAt ("target"); pump (2);             check (c2->isPickOpen(), "clic sur la cible");
            c2->clickAt ("pick2"); pump (2);              check (c2->isCalOpen() && ! c2->isPickOpen(), "CALIBRATE de l'ecran de choix");
            c2->clickAt ("calClose"); pump (2);
            {   // vrai evenement souris (comme l'hote) sur le nom du micro cible : l'ecran de choix doit s'ouvrir
                const float us = (float) c2->getHeight() / 900.0f;
                const auto pt = c2->debugRect ("target").getCentre() * us;
                auto src = Desktop::getInstance().getMainMouseSource();
                const MouseEvent me (src, pt, ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, c2, c2, Time::getCurrentTime(), pt, Time::getCurrentTime(), 1, false);
                c2->mouseDown (me); c2->mouseUp (me); pump (3);
                check (c2->isPickOpen(), "vrai clic souris sur la cible");
                snap (*c2, out.getChildFile ("capture_ui_picker_click.png"));
                c2->closePicker (true); pump (2);
                // selecteurs pendant le fondu de la ligne d'etat (bug : sprites transparents)
                c2->pressAt (layout::switches[0].r.getCentre().translated (0, -25));     // 6 Strings (en haut)
                for (int k = 0; k < 12; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                check (c2->isPickOpen(), "selecteur filtre -> ecran de choix");
                check (c2->pickBrandForTest() == 0, "selecteur filtre -> curseur sur la premiere marque");
                {   // selecteur Pickup bouge l'ecran ouvert : curseur ramene sur la premiere marque
                    c2->setPickBrandForTest (2);
                    for (int k = 0; k < 3; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                    const String b0 = c2->pickBrandNameForTest();
                    const float pz0 = proc.plain ("position");
                    proc.setParamValue ("position", 1.0f);          // Pickup 1+2 : chevalet et manche de la marque
                    for (int k = 0; k < 6; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                    std::cout << "1+2 : marque " << b0 << " -> " << c2->pickBrandNameForTest() << std::endl;
                    check (c2->pickBrandNameForTest() == b0, "selecteur Pickup -> on reste dans la marque parcourue");
                    snap (*c2, out.getChildFile ("capture_picker_both.png"));
                    proc.setParamValue ("position", pz0 > 1.5f ? 0.0f : 2.0f);
                    for (int k = 0; k < 6; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                    check (c2->pickBrandNameForTest() == b0, "selecteur Pickup (retour) -> meme marque");
                    c2->setPickBrandForTest (1);
                    c2->clickAt ("pickSet2");
                    for (int k = 0; k < 4; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                    check (c2->pickBrandForTest() == 0, "A / B / C en haut -> curseur sur la premiere marque");
                    proc.setParamValue ("footswitch", 0.0f);
                    for (int k = 0; k < 4; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                    snap (*c2, out.getChildFile ("capture_picker_bypass.png"));
                    proc.setParamValue ("footswitch", 1.0f);
                    proc.setParamValue ("position", pz0);
                    for (int k = 0; k < 4; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                }
                check (c2->statusShownForTest(), "ligne d'etat apres un selecteur");
                snap (*c2, out.getChildFile ("capture_ui_switch_status.png"));
                c2->closePicker (true);
                proc.setParamValue ("morph", 120.0f); pump (3);
                for (int k = 0; k < 12; ++k) { MessageManager::getInstance()->runDispatchLoopUntil (25); }
                check (c2->statusShownForTest(), "ligne d'etat apres un reglage");
                c2->repaint(); pump (1);
                snap (*c2, out.getChildFile ("capture_ui_status_fade.png"));
                proc.setParamValue ("morph", 100.0f); pump (3);
            }
            {   // repeinture partielle (comme un hote) : la zone repeinte apres un clic doit couvrir les inscriptions
                c2->closePicker (true); pump (2);
                const float us = (float) c2->getHeight() / 900.0f;
                Image before = c2->createComponentSnapshot (c2->getLocalBounds(), true, 1.0f);
                const auto pt = layout::switches[1].r.getCentre().translated (0, -25);       // Single Coil
                const int cur = roundToInt (proc.plain ("fCoil"));
                c2->pressAt (pt.getY() < 0 ? pt : (cur == 0 ? layout::switches[1].r.getCentre().translated (0, 25) : pt)); pump (2);
                const auto area = (c2->debugSwitchArea (1) * us).getSmallestIntegerContainer().expanded (1);
                Image part = c2->createComponentSnapshot (area, true, 1.0f);
                { Graphics gg (before); gg.drawImageAt (part, area.getX(), area.getY()); }
                Image full = c2->createComponentSnapshot (c2->getLocalBounds(), true, 1.0f);
                int worst = 0;
                const auto zone = (c2->debugSwitchArea (1) * us).toNearestInt().reduced (2);
                for (int y = zone.getY(); y < zone.getBottom(); ++y)
                    for (int x = zone.getX(); x < zone.getRight(); ++x)
                    {
                        const auto c1 = before.getPixelAt (x, y), c3 = full.getPixelAt (x, y);
                        worst = jmax (worst, std::abs ((int) c1.getRed() - (int) c3.getRed()) + std::abs ((int) c1.getGreen() - (int) c3.getGreen()));
                    }
                check (worst < 12, "repeinture partielle des inscriptions");
                std::cout << "REPEINTURE PARTIELLE : ecart max " << worst << std::endl;
                c2->closePicker (true); pump (2);
            }
            std::cout << "CALIBRATE (clics reels) : " << (bad == 0 ? "OK" : "ECHECS " + String (bad)) << std::endl;
            failures += bad;
        }
        {   // projet d'avant les Bare Knuckle 7 cordes (catalogue de 57 cibles) : son « None » doit rester None
            MemoryBlock mb; proc.getStateInformation (mb);
            auto xml = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            xml->setAttribute ("catalogTargets", 57);
            for (auto* pe : xml->getChildIterator()) if (pe->getStringAttribute ("id") == "aBridge") pe->setAttribute ("value", 57);
            MemoryBlock mb2; AudioProcessor::copyXmlToBinary (*xml, mb2);
            CoilminesProcessor p3; p3.setStateInformation (mb2.getData(), (int) mb2.getSize());
            const bool okMig = roundToInt (p3.plain ("aBridge")) == CoilminesProcessor::noneIndex();
            std::cout << "MIGRATION catalogue 57 -> " << CoilminesProcessor::noneIndex() << " : " << (okMig ? "OK" : "ECHEC") << std::endl;
            if (! okMig) ++failures;
        }
        // ouverture d'une nouvelle instance : preset Default, aucun micro cible
        CoilminesProcessor fresh; fresh.setPlayConfigDetails (1, 2, sr, bs); fresh.prepareToPlay (sr, bs); pump (5);
        std::unique_ptr<AudioProcessorEditor> ed3 (fresh.createEditor());
        auto* c3 = dynamic_cast<CoilminesEditor*> (ed3.get());
        c3->setScaledHeight (CoilminesEditor::sizeHeight (2));
        pump (10);
        snap (*c3, out.getChildFile ("capture_default.png"));
    }
    std::cout << (failures == 0 ? "TOUS LES TESTS PASSENT" : "ECHECS : ") << (failures ? String (failures) : String()) << std::endl;
    return failures;
}
