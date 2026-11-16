// Outil hors plugin : tests du moteur de COILMINES + captures PNG de la vraie fenetre (meme code que le plugin).
//  1) la reponse du filtre (phase minimale) suit la courbe du modele ;
//  2) le calibrage par balayage retrouve L, C et R_p d'un micro simule (bout en bout, par le processeur) ;
//  3) captures : facade, panneau de calibrage (GUITAR, SWEEP, resultat).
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

    // ------------------------------------------------------------------ 2) calibrage de bout en bout
    CoilminesProcessor proc;
    proc.setPlayConfigDetails (1, 2, sr, bs);
    proc.prepareToPlay (sr, bs);
    {
        auto c = proc.calibration(); c.dcrBridge = 11.6; c.cableM = 3.0; c.measured[1] = false; proc.setCalibration (c);
    }
    pump (5);
    // micro « reel » simule : L 6,1 H, C propre 125 pF + cable 300 pF, R_p 380 k ; bobine d'excitation : derivee
    const double Ltrue = 6.1, Ctrue = 425e-12, Rptrue = 380e3;
    const auto spec = proc.sweepSpec;
    const int total = spec.totalSamples (sr);
    int ord = 1; while ((1 << ord) < total * 2) ++ord;
    const int N = 1 << ord;
    dsp::FFT fft (ord);
    std::vector<dsp::Complex<float>> x ((size_t) N), X ((size_t) N);
    for (int i = 0; i < total; ++i) x[(size_t) i] = { coil::sweepSample (spec, sr, i), 0.0f };
    fft.perform (x.data(), X.data(), false);
    coil::GuitarSetup g; g.cableC = 0;
    coil::PassiveCoil pc { 11.6e3, Ltrue, Ctrue, Rptrue };
    for (int k = 0; k < N; ++k)
    {
        const double f = (k <= N / 2 ? k : k - N) * sr / N;
        const auto h = coil::passiveH (&pc, 1, g, std::abs (f));
        std::complex<double> H = std::complex<double> (0.0, 2e-4 * f) * (f >= 0 ? h : std::conj (h));
        X[(size_t) k] = X[(size_t) k] * std::complex<float> ((float) H.real(), (float) H.imag());
    }
    fft.perform (X.data(), x.data(), true);
    Random rnd (3);
    proc.startSweep (1);
    {
        AudioBuffer<float> buf (2, bs); MidiBuffer midi;
        for (int pos = 0; pos < total + bs; pos += bs)
        {
            for (int i = 0; i < bs; ++i)
            {
                const int n = pos + i;
                const float v = (n < total ? x[(size_t) n].real() : 0.0f) + 2e-5f * (rnd.nextFloat() * 2 - 1);
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            proc.processBlock (buf, midi);
        }
    }
    for (int k = 0; k < 400 && proc.calState.load() != CoilminesProcessor::calDone && proc.calState.load() != CoilminesProcessor::calFailed; ++k) pump (1);
    const auto res = proc.lastCalResult();
    std::cout << "CALIBRAGE : " << res.message << "  L " << res.L << " H (vrai " << Ltrue << ")  C " << res.C * 1e12 << " pF (vrai " << Ctrue * 1e12
              << ")  Rp " << res.Rp / 1e3 << " k (vrai " << Rptrue / 1e3 << ")  fit " << res.fitDb << " dB  SNR " << res.snrDb << " dB" << std::endl;
    if (! res.ok || std::abs (res.L / Ltrue - 1) > 0.05 || std::abs (res.C / Ctrue - 1) > 0.08) ++failures;

    // ------------------------------------------------------------------ 3) captures
    {
        proc.applyFactoryPreset (0);
        pump (5);
        std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
        auto* ce = dynamic_cast<CoilminesEditor*> (ed.get());
        ce->setScaledHeight (CoilminesEditor::sizeHeight (2));
        pump (10);
        ce->openCalibration (1);
        snap (*ce, out.getChildFile ("capture_cal_result.png"));
        proc.acceptSweep();
        pump (10);
        ce->openCalibration (0);
        snap (*ce, out.getChildFile ("capture_cal_guitar.png"));
        ce->openCalibration (1);
        snap (*ce, out.getChildFile ("capture_cal_sweep.png"));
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
