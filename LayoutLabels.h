#pragma once
// GENERE par tools/skin/make_labels.py : inscriptions des selecteurs et boutons (unites du plugin)
#include <juce_graphics/juce_graphics.h>
namespace layout
{
    struct LabelRect { const char* id; juce::Rectangle<float> r; };
    const LabelRect labels[] = {
        { "strings_top", { 246.00f, 682.00f, 95.50f, 29.50f } },
        { "strings_bottom", { 246.00f, 782.00f, 94.00f, 29.50f } },
        { "coil_top", { 388.00f, 682.00f, 105.50f, 29.50f } },
        { "coil_bottom", { 382.00f, 782.50f, 117.50f, 26.00f } },
        { "pickup_top", { 546.00f, 682.00f, 82.50f, 29.50f } },
        { "pickup_bottom", { 542.50f, 782.00f, 90.00f, 29.50f } },
        { "active_top", { 691.50f, 682.00f, 86.00f, 26.00f } },
        { "active_bottom", { 699.00f, 782.00f, 71.00f, 26.00f } },
        { "voice_top", { 843.50f, 682.00f, 75.50f, 26.00f } },
        { "voice_bottom", { 840.00f, 782.00f, 83.00f, 26.00f } },
        { "pickup_mid", { 606.00f, 733.00f, 31.50f, 24.50f } },
        { "voice_mid", { 899.00f, 733.00f, 16.00f, 24.50f } },
        { "bypass", { 88.50f, 681.00f, 116.00f, 28.50f } },
        { "abc_a", { 972.50f, 681.00f, 29.00f, 28.50f } },
        { "abc_b", { 1014.00f, 681.00f, 29.00f, 28.50f } },
        { "abc_c", { 1055.50f, 681.00f, 29.00f, 28.50f } },
        { "match_top", { 88.00f, 338.50f, 67.50f, 21.50f } },
        { "match_bottom", { 86.50f, 400.50f, 70.50f, 20.50f } },
        { "peak_top", { 1023.50f, 338.50f, 60.50f, 21.50f } },
        { "peak_bottom", { 1012.00f, 400.50f, 83.50f, 20.50f } },
    };
}
