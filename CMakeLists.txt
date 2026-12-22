cmake_minimum_required(VERSION 3.22)
project(CRUCIBLE VERSION 0.9.11)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Windows: runtime statico, il plugin non chiede di installare nulla
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(DEFINED JUCE_SOURCE_DIR_LOCAL)
    add_subdirectory(${JUCE_SOURCE_DIR_LOCAL} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(CRUCIBLE_FORMATS VST3)
if(APPLE)
    list(APPEND CRUCIBLE_FORMATS AU)
endif()
set(CRUCIBLE_WEBVIEW2 FALSE)
if(WIN32)
    set(CRUCIBLE_WEBVIEW2 TRUE)
endif()

juce_add_plugin(Crucible
    COMPANY_NAME "INFEED"
    BUNDLE_ID com.infeed.crucible
    PLUGIN_MANUFACTURER_CODE Infd
    PLUGIN_CODE IfCr
    FORMATS ${CRUCIBLE_FORMATS}
    PRODUCT_NAME "CRUCIBLE"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    NEEDS_WEBVIEW2 ${CRUCIBLE_WEBVIEW2})

target_sources(Crucible PRIVATE Source/PluginProcessor.cpp Source/WebEditor.cpp)

# interfaccia web incorporata nel plugin: funziona offline
juce_add_binary_data(CrucibleUI SOURCES ui/index.html ui/knob.webp ui/panel.webp ui/back.webp ui/logo.webp ui/face.webp presets/factory.txt)

target_compile_definitions(Crucible PUBLIC
    JUCE_WEB_BROWSER=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

if(WIN32)
    target_compile_definitions(Crucible PUBLIC JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
endif()

target_link_libraries(Crucible
    PRIVATE
        CrucibleUI
        juce::juce_audio_processors
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
