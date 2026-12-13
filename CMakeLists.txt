cmake_minimum_required(VERSION 3.22)

# Runtime estatico: no hace falta instalar nada extra en Windows
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(WaveForge VERSION 0.1.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(WaveForge
    PRODUCT_NAME "WaveForge"
    COMPANY_NAME "WaveForge"
    VERSION 0.1.0)

target_sources(WaveForge PRIVATE
    Source/Main.cpp
    Source/AudioDocument.cpp
    Source/AudioDocument.h
    Source/Player.cpp
    Source/Player.h
    Source/WaveformView.cpp
    Source/WaveformView.h
    Source/MainComponent.cpp
    Source/MainComponent.h)

target_compile_definitions(WaveForge PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_AU=0
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_PLUGINHOST_LV2=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(WaveForge
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)
