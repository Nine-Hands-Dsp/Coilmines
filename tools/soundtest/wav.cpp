// Rendu d'une DI .wav a travers le vrai processeur : wav <entree> <sortie> [param=valeur ...] [target=<id catalogue>]
#include "PluginProcessor.h"
using namespace juce;
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (File (argv[1])));
    if (rd == nullptr) return 1;
    const double sr = rd->sampleRate; const int bs = 256, n = (int) rd->lengthInSamples;
    CoilminesProcessor proc; proc.setPlayConfigDetails (2, 2, sr, bs); proc.prepareToPlay (sr, bs);
    for (int i = 3; i < argc; ++i)
    {
        const String a (argv[i]), k = a.upToFirstOccurrenceOf ("=", false, false), v = a.fromFirstOccurrenceOf ("=", false, false);
        if (k == "target") proc.setParamValue ("aBridge", (float) CoilminesProcessor::targetIndexOf (v.toRawUTF8()));
        else proc.setParamValue (k, v.getFloatValue());
    }
    auto pump = [] (int c) { for (int i = 0; i < c; ++i) MessageManager::getInstance()->runDispatchLoopUntil (20); };
    pump (10);
    AudioBuffer<float> in (2, n), b (2, bs), out (1, n); rd->read (&in, 0, n, 0, true, false); MidiBuffer m;
    for (int i = 0; i < 60; ++i) { b.clear(); proc.processBlock (b, m); if (i % 10 == 0) pump (1); }
    const double t0 = Time::getMillisecondCounterHiRes();
    for (int p = 0; p + bs <= n; p += bs)
    {
        for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, 0, p, bs);
        proc.processBlock (b, m); out.copyFrom (0, p, b, 0, 0, bs);
    }
    std::cout << "charge " << 100.0 * (Time::getMillisecondCounterHiRes() - t0) / (1000.0 * n / sr) << " %  latence " << proc.getLatencySamples() << std::endl;
    File o (argv[2]); o.deleteFile(); WavAudioFormat w;
    std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (o), sr, 1, 32, {}, 0));
    wr->writeFromAudioSampleBuffer (out, 0, n / bs * bs); return 0;
}
