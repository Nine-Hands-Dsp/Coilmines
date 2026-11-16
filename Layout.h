#pragma once
// GENERE par tools/art/make_art.py : reperes de la facade (unites du plugin, image / 2)
#include <juce_graphics/juce_graphics.h>
namespace layout
{
    constexpr float frameW = 1175.00f, frameH = 900.00f;
    constexpr float boxX0 = 15.24f, boxX1 = 1159.76f, innerX0 = 33.24f, innerX1 = 1141.76f;
    const juce::Rectangle<float> presetRect { 387.50f, 51.00f, 400.00f, 38.00f };
    constexpr float presetFont = 23.0f;
    const juce::Rectangle<float> screen { 300.00f, 150.00f, 575.00f, 370.00f };
    const juce::Point<float> vuIn { 268.00f, 335.00f }, vuOut { 907.00f, 335.00f }; constexpr float vuH = 330.00f;
    struct KnobPos { const char* id; float x, y, r; };
    const KnobPos knobs[] = { { "morph", 150.00f, 640.00f, 40.00f }, { "magnet", 365.00f, 640.00f, 31.00f }, { "body", 587.50f, 640.00f, 31.00f }, { "chime", 810.00f, 640.00f, 31.00f }, { "output", 1025.00f, 640.00f, 34.00f } };
    const juce::Point<float> fsAB { 330.00f, 806.00f }, fsBypass { 845.00f, 806.00f }; constexpr float fsBtnR = 31.82f;
    const juce::Point<float> posToggle { 150.00f, 262.00f }, matchToggle { 105.00f, 445.00f }, peakToggle { 195.00f, 445.00f }; constexpr float toggleSpr = 70.0f;
    constexpr float voiceX = 1032.00f; const float voiceY[3] = { 292.00f, 344.00f, 396.00f }; constexpr float keyW = 48.0f, keyH = 30.0f, keySprW = 64.00f, keySprH = 46.00f;
    const juce::Point<float> calKey { 1032.00f, 484.00f }; constexpr float calW = 58.00f, calH = 30.00f, calSprW = 74.00f, calSprH = 46.00f;
    const juce::Point<float> logoC { 1022.76f, 70.00f }; constexpr float logoW = 190.00f;
    constexpr float jackY = 430.00f, knobY = 640.00f;
}
