cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()

set(HL_VERSION "0.1.0" CACHE STRING "Version affichee (la CI y met le numero de release)")
project(HitLeveler VERSION ${HL_VERSION})
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(HL_FORMATS AU VST3 Standalone)
else()
    set(HL_FORMATS VST3 Standalone)
endif()

juce_add_plugin(HitLeveler
    COMPANY_NAME "Gaetan"
    PLUGIN_MANUFACTURER_CODE Gtan
    PLUGIN_CODE Hlvl
    FORMATS ${HL_FORMATS}
    PRODUCT_NAME "Hit Leveler"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics)

target_sources(HitLeveler PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(HitLeveler PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(HitLeveler
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)

option(HL_BUILD_TESTS "Build DSP tests" OFF)
if(HL_BUILD_TESTS)
    add_executable(dsp_test Tests/test_dsp.cpp)
    add_executable(snapshot Tests/snapshot.cpp)
    target_link_libraries(snapshot PRIVATE HitLeveler juce::juce_audio_utils)
    target_include_directories(snapshot PRIVATE Source)
endif()
