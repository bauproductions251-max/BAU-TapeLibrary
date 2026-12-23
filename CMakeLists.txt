cmake_minimum_required(VERSION 3.22)
project(BAU_TapeLibrary VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime: the plugin runs on a clean Windows install without the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# The plugin target is built by default only on Windows; dsp_tests builds everywhere.
if(WIN32)
    set(_bau_plugin_default ON)
else()
    set(_bau_plugin_default OFF)
endif()
option(BAU_BUILD_PLUGIN "Build the VST3 plugin target" ${_bau_plugin_default})

# Processor + editor + JUCE modules, shared by the plugin and the test app (compiled once per consumer).
add_library(bau_core INTERFACE)
target_sources(bau_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginEditor.cpp)
target_include_directories(bau_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(bau_core INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(bau_core INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(BAU_BUILD_PLUGIN)
    juce_add_plugin(BAU_TapeLibrary
        COMPANY_NAME "B.A.U"
        PLUGIN_MANUFACTURER_CODE Bau0
        PLUGIN_CODE Tape
        FORMATS VST3
        PRODUCT_NAME "BAU TAPE LIBRARY"
        PLUGIN_NAME "B.A.U TAPE LIBRARY"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        VST3_CATEGORIES Fx)

    target_link_libraries(BAU_TapeLibrary PRIVATE bau_core)
endif()

add_subdirectory(tests)
