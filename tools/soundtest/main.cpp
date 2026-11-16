// Test d'ecoute objectif : une DI synthetique (cordes pincees, Drop G#) passe dans le VRAI processeur
// pour chaque micro cible ; on mesure l'ecart spectral (bandes de tiers d'octave) par rapport a la DI.
#include "PluginProcessor.h"
#include <iomanip>
using namespace juce;
static void pump (int n) { for (int i = 0; i < n; ++i) MessageManager::getInstance()->runDispatchLoopUntil (20); }

static std::vector<float> makeDI (double sr, double secs)
{
    std::vector<float> y ((size_t) (sr * secs), 0.0f);
    const double notes[] = { 51.91, 77.78, 103.83, 155.56, 207.65, 311.13, 415.3, 98.0, 146.83, 196.0 };
    Random r (7); int n0 = 0, k = 0;
    while (n0 < (int) y.size() - (int) sr / 2)
    {
        const double f = notes[k++ % 10]; const int P = (int) std::round (sr / f);
        std::vector<float> line ((size_t) P); for (auto& v : line) v = r.nextFloat() * 2 - 1;
        for (int i = 0; i < (int) (0.6 * sr) && n0 + i < (int) y.size(); ++i)
        {
            const int j = i % P, jn = (i + 1) % P; const float o = line[(size_t) j];
            line[(size_t) j] = 0.996f * 0.5f * (line[(size_t) j] + line[(size_t) jn]);
            y[(size_t) (n0 + i)] += 0.15f * o;
        }
        n0 += (int) (0.3 * sr);
    }
    // la DI contient deja un micro : on la passe dans un humbucker type (pic 2,3 kHz)
    return y;
}

static std::vector<double> bands (const std::vector<float>& s, double sr)
{
    const int order = 15, N = 1 << order; dsp::FFT fft (order);
    std::vector<double> acc (31, 0.0);
    for (size_t pos = 0; pos + N <= s.size(); pos += N / 2)
    {
        std::vector<float> d ((size_t) N * 2, 0.0f);
        for (int i = 0; i < N; ++i) d[(size_t) i] = s[pos + (size_t) i] * (0.5f - 0.5f * std::cos (6.2831853f * i / N));
        fft.performFrequencyOnlyForwardTransform (d.data());
        for (int k = 1; k < N / 2; ++k)
        {
            const double f = k * sr / N; const int b = (int) std::floor (3.0 * std::log2 (f / 20.0));
            if (b >= 0 && b < 31) acc[(size_t) b] += (double) d[(size_t) k] * d[(size_t) k];
        }
    }
    for (auto& v : acc) v = 10.0 * std::log10 (v + 1e-20);
    return acc;
}

int main()
{
    ScopedJuceInitialiser_GUI init;
    const double sr = 48000; const int bs = 512;
    const auto di = makeDI (sr, 6.0);
    const auto ref = bands (di, sr);
    CoilminesProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, bs);
    proc.prepareToPlay (sr, bs);
    proc.setParamValue ("match", 1.0f); proc.setParamValue ("peak", 0.0f); proc.setParamValue ("position", 2.0f);
    pump (5);
    const auto& list = CoilminesProcessor::targetList();
    const double fc[] = { 100, 250, 500, 1000, 2000, 3150, 5000, 8000 };
    std::cout << "cible                                   ";
    for (double f : fc) std::cout << std::setw (7) << (int) f;
    std::cout << "   (dB par rapport a la DI, Match Level ON)\n";
    std::vector<std::vector<double>> all;
    for (int t = 0; t < list.size(); ++t)
    {
        proc.setParamValue ("aBridge", (float) t);
        pump (4);
        AudioBuffer<float> buf (2, bs); MidiBuffer m; std::vector<float> out;
        for (int b = 0; b < 40; ++b) { buf.clear(); proc.processBlock (buf, m); }           // fondu de la convolution
        for (size_t p = 0; p + bs <= di.size(); p += bs)
        {
            for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, di.data() + p, bs);
            proc.processBlock (buf, m);
            out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + bs);
        }
        const auto bo = bands (out, sr);
        std::vector<double> row;
        String name = CoilminesProcessor::pickupLabel (list[t]);
        std::cout << name.paddedRight (' ', 40).substring (0, 40);
        for (double f : fc) { const int b = (int) std::floor (3.0 * std::log2 (f / 20.0)); row.push_back (bo[(size_t) b] - ref[(size_t) b]); std::cout << std::setw (7) << std::fixed << std::setprecision (1) << row.back(); }
        std::cout << "   [" << proc.display().target << "]\n";
        all.push_back (row);
    }
    double spread = 0;
    for (size_t k = 0; k < 8; ++k) { double lo = 1e9, hi = -1e9; for (auto& r : all) { lo = std::min (lo, r[k]); hi = std::max (hi, r[k]); } spread = std::max (spread, hi - lo); std::cout << "ecart entre micros a " << fc[k] << " Hz : " << hi - lo << " dB\n"; }
    return 0;
}
