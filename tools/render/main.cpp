// Outil hors plugin : tests du moteur de COILMINES + captures PNG de la vraie fenetre (meme code que le plugin).
//  1) la reponse du filtre (phase minimale) suit la courbe du modele ;
//  2) le profil par ecoute retrouve un micro connu a partir d'un jeu simule (bout en bout, par le processeur) ;
//  3) captures : facade, panneau de calibrage (GUITAR, PROFILE, ecoute, resultat).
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

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File out (argc > 1 ? argv[1] : ".");
    const double sr = 48000.0; const int bs = 256;
    int failures = 0;

    // ------------------------------------------------------------------ 1) reponse impulsionnelle contre modele
    {
        CoilminesProcessor proc;
        proc.setPlayConfigDetails (1, 2, sr, bs);
        proc.prepareToPlay (sr, bs);
        pump (5);
        for (int preset : { 0, 3, 11 })
        {
            proc.applyFactoryPreset (preset);
            proc.setParamValue ("match", 0.0f);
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
            std::cout << "IR " << CoilminesProcessor::getFactoryPreset (preset).name << " : ecart max modele / filtre = " << worst << " dB" << std::endl;
            if (worst > 0.8) ++failures;
        }
    }

    // ------------------------------------------------------------------ 2) profil par ecoute, de bout en bout
    // DI synthetique : cordes pincees (position d'attaque variable), notes puis accords, passees dans un micro CONNU
    // (charge par la guitare, avec son ouverture), plus un souffle a -84 dBFS. Le profil doit retrouver ce micro.
    struct Truth { double L, Rp; };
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
            float prev = line[0];
            for (int i = 0; i < (int) (dur * sr); ++i)
            {
                const int j = i % P, jn = (i + 1) % P; const float o = line[(size_t) j];
                line[(size_t) j] = 0.9985f * ((1.0f - bright * 0.5f) * line[(size_t) j] + bright * 0.5f * line[(size_t) jn]);
                out[at + (size_t) i] += (float) amp * 4.0f * (o - prev);      // le micro voit la VITESSE de la corde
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
        if (mode == 0) { for (int i = 0; i < 40; ++i) (i % 5 == 4) ? chord (rnd.nextInt (10), 0.9) : note (open[rnd.nextInt (7)] * std::pow (2.0, rnd.nextInt (13) / 12.0), 0.45); }
        else
        {
            for (int fr : { 0, 6, 13 }) for (int st = 0; st < 7; ++st) note (open[st] * std::pow (2.0, fr / 12.0), 0.9);
            for (int i = 0; i < 9; ++i) chord (i * 2, 1.2);
        }
        y.resize (y.size() + (size_t) sr, 0.0f);
        // micro connu : H charge (500 k / 1 M / 3 m) x ouverture humbucker, par FFT
        int o = 1; while ((1 << o) < (int) y.size()) ++o;
        const int NN = 1 << o; dsp::FFT f (o);
        std::vector<dsp::Complex<float>> a ((size_t) NN), A ((size_t) NN);
        for (size_t i = 0; i < y.size(); ++i) a[i] = { y[i], 0.0f };
        f.perform (a.data(), A.data(), false);
        coil::GuitarSetup g; coil::PassiveCoil pc { 12e3, tr.L, 115.5e-12, tr.Rp };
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
        coil::GuitarSetup g; coil::PassiveCoil pc { 12e3, tr.L, 115.5e-12, tr.Rp };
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
    for (const Truth tr : { Truth { 2.6, 1.5e6 }, Truth { 4.0, 300e3 }, Truth { 7.0, 550e3 }, Truth { 11.0, 900e3 } })
        for (int mode : { 0, 1, 2 })
        {
            runTake (makeTake (tr, mode, seed++), mode);
            const auto r = proc.lastProfile();
            const double tp = truePeak (tr);
            // ecart de reponse (modele ajuste contre vrai micro, 300 Hz - 8 kHz, normalise a 500 Hz)
            coil::GuitarSetup g; coil::PassiveCoil t { 12e3, tr.L, 115.5e-12, tr.Rp }, m { 12e3, r.L, r.C - g.cableC, r.Rp };
            auto dbOf = [&] (const coil::PassiveCoil& c, double f) { return 20.0 * std::log10 (std::abs (coil::passiveH (&c, 1, g, f))); };
            double worst = 0;
            for (double f = 300; f < 8000; f *= 1.05) worst = std::max (worst, std::abs ((dbOf (m, f) - dbOf (m, 500)) - (dbOf (t, f) - dbOf (t, 500))));
            std::cout << "PROFIL " << modeNames[mode] << "  vrai micro L " << tr.L << " H, Rp " << tr.Rp / 1e3 << " k, pic " << (int) tp << " Hz  ->  "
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
            if (! r.ok || std::abs (r.peakHz / tp - 1) > (mode == 0 ? 0.35 : 0.12)) ++failures;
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
        proc.applyFactoryPreset (0);
        pump (5);
        std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
        auto* ce = dynamic_cast<CoilminesEditor*> (ed.get());
        ce->setScaledHeight (CoilminesEditor::sizeHeight (2));
        pump (10);
        ce->openCalibration (1, 2);
        snap (*ce, out.getChildFile ("capture_cal_result.png"));
        proc.acceptProfile();
        pump (10);
        ce->openCalibration (0);
        snap (*ce, out.getChildFile ("capture_cal_guitar.png"));
        ce->openCalibration (1, 2);
        snap (*ce, out.getChildFile ("capture_cal_profile.png"));
        runTake (makeTake ({ 7.0, 450e3 }, 2, 99), 2, (int) (sr * 14));
        pump (6);
        snap (*ce, out.getChildFile ("capture_cal_listening.png"));
        proc.cancelProfile();
        std::unique_ptr<AudioProcessorEditor> ed2 (proc.createEditor());
        auto* c2 = dynamic_cast<CoilminesEditor*> (ed2.get());
        c2->setScaledHeight (CoilminesEditor::sizeHeight (2));
        pump (10);
        snap (*c2, out.getChildFile ("capture_facade.png"));
        proc.setParamValue ("setB", 1.0f); proc.applyFactoryPreset (5); proc.setParamValue ("position", 1.0f);
        pump (12);
        snap (*c2, out.getChildFile ("capture_fluence_both.png"));
    }
    std::cout << (failures == 0 ? "TOUS LES TESTS PASSENT" : "ECHECS : ") << (failures ? String (failures) : String()) << std::endl;
    return failures;
}
