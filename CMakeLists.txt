cmake_minimum_required(VERSION 3.22)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(Hawai100F VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Hawai100F
    PRODUCT_NAME "Hawai 100F"
    COMPANY_NAME "ianv3nus"
    PLUGIN_MANUFACTURER_CODE Ianv
    PLUGIN_CODE H10f
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Synth)

juce_add_binary_data(HawaiScript SOURCES web/dsp.js src/assets/kawai100f_panel.png)

target_sources(Hawai100F PRIVATE src/Plugin.cpp src/Kawai100FPanel.h src/fx/Effects.cpp)
target_compile_definitions(Hawai100F PUBLIC
    JUCE_ASIO=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Hawai100F
    PRIVATE HawaiScript juce::juce_audio_utils juce::juce_dsp juce::juce_javascript
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(HAWAI_TESTS "Build the offline effect renderer" OFF)
if(HAWAI_TESTS)
    juce_add_console_app(fxrender)
    target_sources(fxrender PRIVATE tests/fxrender.cpp src/fx/Effects.cpp)
    target_compile_definitions(fxrender PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(fxrender PRIVATE HawaiScript juce::juce_dsp juce::juce_javascript juce::juce_events juce::juce_recommended_config_flags)
endif()
