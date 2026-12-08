cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(M08 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(M08_FORMATS AU VST3 Standalone)
else()
    set(M08_FORMATS VST3 Standalone)
endif()

juce_add_plugin(M08
    COMPANY_NAME "Green View"
    COMPANY_WEBSITE "https://www.greenviewrecords.com.br"
    COMPANY_COPYRIGHT "Todos os direitos reservados em nome de Green View."
    BUNDLE_ID com.greenview.m08
    PLUGIN_MANUFACTURER_CODE GrVw
    PLUGIN_CODE M08p
    PRODUCT_NAME "M08"
    DESCRIPTION "Drum sampler com 16 pads"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png"
    MICROPHONE_PERMISSION_ENABLED FALSE
    FORMATS ${M08_FORMATS})

juce_add_binary_data(M08Assets SOURCES
    resources/fonts/Inter-Light.ttf
    resources/fonts/Inter-Regular.ttf
    resources/fonts/Inter-SemiBold.ttf
    resources/fonts/Inter-Bold.ttf
    resources/fonts/JetBrainsMono-Medium.ttf)

target_sources(M08 PRIVATE
    src/DrumSynth.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(M08 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(M08
    PRIVATE
        M08Assets
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(M08_BUILD_TESTS "Build offline render test" OFF)
if(M08_BUILD_TESTS)
    juce_add_console_app(M08RenderTest PRODUCT_NAME "M08RenderTest")
    target_sources(M08RenderTest PRIVATE tests/RenderTest.cpp src/DrumSynth.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_compile_definitions(M08RenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0)
    target_link_libraries(M08RenderTest PRIVATE M08Assets juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
