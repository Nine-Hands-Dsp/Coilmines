# Outil hors plugin : compile le processeur + la fenetre de COILMINES sous Linux, teste l'audio et exporte des captures PNG
cmake_minimum_required(VERSION 3.22)
project(CoilminesRender VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 20)
add_subdirectory(${JUCE_DIR} JUCE)
set(W ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(GLOB COIL_ASSETS ${W}/assets/*.png)
juce_add_binary_data(CoilminesAssets SOURCES ${COIL_ASSETS} ${W}/assets/NineHandsLogoWhite.svg ${W}/assets/Poppins-Bold.ttf ${W}/assets/Poppins-Medium.ttf ${W}/assets/Orbitron.ttf)
juce_add_console_app(CoilminesRender PRODUCT_NAME "CoilminesRender")
target_sources(CoilminesRender PRIVATE main.cpp ${W}/PluginProcessor.cpp ${W}/PluginEditor.cpp ${W}/WindowMinSize.cpp)
target_include_directories(CoilminesRender PRIVATE ${W})
target_compile_options(CoilminesRender PRIVATE -O2)
target_compile_definitions(CoilminesRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JucePlugin_Name="Coilmines" JucePlugin_Build_VST3=0
  JucePlugin_VersionString="2.2.0" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(CoilminesRender PRIVATE CoilminesAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

# Test d'ecoute objectif (DI synthetique -> processeur, ecart spectral par micro cible)
juce_add_console_app(CoilminesSoundTest PRODUCT_NAME "CoilminesSoundTest")
target_sources(CoilminesSoundTest PRIVATE ${W}/tools/soundtest/main.cpp ${W}/PluginProcessor.cpp ${W}/PluginEditor.cpp ${W}/WindowMinSize.cpp)
target_include_directories(CoilminesSoundTest PRIVATE ${W})
target_compile_options(CoilminesSoundTest PRIVATE -O2)
target_compile_definitions(CoilminesSoundTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JucePlugin_Name="Coilmines" JucePlugin_Build_VST3=0
  JucePlugin_VersionString="2.2.0" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(CoilminesSoundTest PRIVATE CoilminesAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

# Rendu d'une DI .wav (comparaison des moteurs)
juce_add_console_app(CoilminesWav PRODUCT_NAME "CoilminesWav")
target_sources(CoilminesWav PRIVATE ${W}/tools/soundtest/wav.cpp ${W}/PluginProcessor.cpp ${W}/PluginEditor.cpp ${W}/WindowMinSize.cpp)
target_include_directories(CoilminesWav PRIVATE ${W})
target_compile_options(CoilminesWav PRIVATE -O2)
target_compile_definitions(CoilminesWav PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JucePlugin_Name="Coilmines" JucePlugin_Build_VST3=0
  JucePlugin_VersionString="2.2.0" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(CoilminesWav PRIVATE CoilminesAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
