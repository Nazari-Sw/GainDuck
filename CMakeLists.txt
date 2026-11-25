cmake_minimum_required(VERSION 3.22)

project(GainDuck VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: runtime de C++ estático, así el plugin no necesita instalar
# "Visual C++ Redistributable" en el PC del usuario.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# JUCE: usa una copia local si existe (carpeta ./JUCE), si no la descarga.
# ---------------------------------------------------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Al compilar para Windows desde Linux (MinGW) no se puede ejecutar la
# herramienta que genera moduleinfo.json; es opcional para VST3.
if(MINGW)
    set(GAINDUCK_VST3_MANIFEST FALSE)
else()
    set(GAINDUCK_VST3_MANIFEST TRUE)
endif()

juce_add_plugin(GainDuck
    COMPANY_NAME               "Nazari Software"
    COMPANY_WEBSITE            ""
    COMPANY_COPYRIGHT          "Copyright (c) 2026 Nazari Software"
    BUNDLE_ID                  com.nazarisoftware.gainduck
    PLUGIN_MANUFACTURER_CODE   Nzri
    PLUGIN_CODE                GdUk
    PRODUCT_NAME               "GainDuck"
    DESCRIPTION                "Sidechain volume ducking by Nazari Software"
    FORMATS                    VST3
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           TRUE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES            Fx Dynamics
    VST3_AUTO_MANIFEST         ${GAINDUCK_VST3_MANIFEST}
    COPY_PLUGIN_AFTER_BUILD    FALSE)

juce_add_binary_data(GainDuckData SOURCES
    Resources/logo.png
    Resources/title_gainduck.png
    Resources/title_nazari.png)

target_sources(GainDuck PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(GainDuck PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GainDuck
    PRIVATE
        GainDuckData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
