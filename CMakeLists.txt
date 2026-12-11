cmake_minimum_required(VERSION 3.22)
project(BaixoEBP VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(BaixoEBP
    COMPANY_NAME "EBP Audio"
    PLUGIN_MANUFACTURER_CODE Ebpa
    PLUGIN_NAME "Baixo EBP"
    PLUGIN_CODE BxEb
    PRODUCT_NAME "BaixoEBP"
    BUNDLE_ID "com.ebp.baixoebp"
    IS_SYNTH TRUE
    IS_INSTRUMENT TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    FORMATS VST3 LV2 Standalone
    LV2URI "https://ebp.audio/plug-ins/baixo-ebp"
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(BaixoEBP)

juce_add_binary_data(BaixoAssets SOURCES
    Assets/Bass.jpg)

target_sources(BaixoEBP PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(BaixoEBP PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BaixoEBP PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_audio_plugin_client
    BaixoAssets)

if(UNIX AND NOT APPLE)
    target_link_libraries(BaixoEBP PRIVATE pthread dl)
endif()
