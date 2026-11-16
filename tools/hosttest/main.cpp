// Test dans un hote : charge le VST3 compile (comme Reaper), change les micros par les parametres de l'hote,
// mesure l'ecart spectral de la sortie. Usage : CoilminesHostTest <chemin/Coilmines.vst3>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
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

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat());
    OwnedArray<PluginDescription> found;
    VST3PluginFormat vst3; vst3.findAllTypesForFile (found, argv[1]);
    if (found.isEmpty()) { std::cout << "VST3 introuvable\n"; return 1; }
    const double sr = 48000; const int bs = 512;
    String err; auto plug = fm.createPluginInstance (*found[0], sr, bs, err);
    if (plug == nullptr) { std::cout << "chargement : " << err << "\n"; return 1; }
    std::cout << "charge : " << plug->getName() << "  (" << found[0]->manufacturerName << ")\n";
    plug->enableAllBuses();
    plug->setPlayConfigDetails (2, 2, sr, bs);
    plug->prepareToPlay (sr, bs);
    std::map<String, AudioProcessorParameter*> P;
    for (auto* p : plug->getParameters()) P[p->getName (64)] = p;
    for (auto& [n, p] : P) std::cout << "  param " << n << "  = " << p->getCurrentValueAsText() << "\n";
    auto set = [&] (const String& name, const String& text)
    {
        auto* p = P[name]; if (p == nullptr) { std::cout << "?? " << name << "\n"; return; }
        p->setValueNotifyingHost (p->getValueForText (text));
    };
    const auto di = makeDI (sr, 6.0); const auto ref = bands (di, sr);
    auto render = [&]()
    {
        AudioBuffer<float> buf (2, bs); MidiBuffer m; std::vector<float> out;
        for (int b = 0; b < 30; ++b) { buf.clear(); plug->processBlock (buf, m); pump (b % 5 == 0 ? 1 : 0); }
        for (size_t p = 0; p + bs <= di.size(); p += bs)
        {
            for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, di.data() + p, bs);
            plug->processBlock (buf, m);
            out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + bs);
            if ((p / bs) % 8 == 0) pump (1);
        }
        return bands (out, sr);
    };
    const double fc[] = { 100, 250, 500, 1000, 2000, 3150, 5000, 8000 };
    auto show = [&] (const String& label, const std::vector<double>& bo)
    {
        std::cout << label.paddedRight (' ', 34);
        for (double f : fc) { const int b = (int) std::floor (3.0 * std::log2 (f / 20.0)); std::cout << std::setw (7) << std::fixed << std::setprecision (1) << bo[(size_t) b] - ref[(size_t) b]; }
        std::cout << "\n";
    };
    std::cout << "\n                                     100    250    500     1k     2k   3.15k    5k     8k\n";
    for (String match : { "On", "Off" })
    {
        set (P.count ("Match Level") ? "Match Level" : "match", match);
        for (String t : { "Seymour Duncan JB SH-4  (B)", "Seymour Duncan Nazgul 7  (B)", "EMG 81  (B)", "Fender Pure Vintage '59 Strat  (B)", "Fishman Fluence Modern Ceramic  (B)" })
        {
            for (auto& [n, p] : P) if (n.containsIgnoreCase ("A bridge") || n.containsIgnoreCase ("Set A Bridge")) p->setValueNotifyingHost (p->getValueForText (t));
            pump (3);
            show ("Match " + match + " : " + t.upToFirstOccurrenceOf ("  (", false, false), render());
        }
    }
    plug->releaseResources();
    return 0;
}
