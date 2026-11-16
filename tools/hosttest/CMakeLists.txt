cmake_minimum_required(VERSION 3.22)
project(CoilminesHostTest VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 20)
add_subdirectory(${JUCE_DIR} JUCE)
juce_add_console_app(CoilminesHostTest PRODUCT_NAME "CoilminesHostTest")
target_sources(CoilminesHostTest PRIVATE main.cpp)
target_compile_definitions(CoilminesHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(CoilminesHostTest PRIVATE juce::juce_audio_processors juce::juce_dsp juce::juce_recommended_config_flags)
