cmake_minimum_required(VERSION 3.22)
project(D70Clone VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(D70_COPY_AFTER_BUILD "Copiar o VST3 para a pasta de plugins do sistema apos compilar (exige administrador no Windows)" OFF)

# JUCE: baixa o 8.0.4 automaticamente, ou usa uma copia local (cmake -B build -DD70_JUCE_DIR=C:/caminho/JUCE)
set(D70_JUCE_DIR "" CACHE PATH "Pasta de um JUCE ja baixado (opcional)")
if(D70_JUCE_DIR)
    add_subdirectory(${D70_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(D70Clone
    COMPANY_NAME "SeuNome"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE Sndv
    PLUGIN_CODE D70c
    FORMATS VST3 Standalone
    PRODUCT_NAME "D-70 Clone"
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD ${D70_COPY_AFTER_BUILD})

target_sources(D70Clone PRIVATE
    Source/D70Calibration.h
    Source/D70Effects.h
    Source/D70Look.h
    Source/D70Library.h
    Source/D70Library.cpp
    Source/D70Voice.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp)

# Parametros decodificados do dump SysEx embutidos no plugin (pode ser sobrescrito por um arquivo na pasta da biblioteca)
juce_add_binary_data(D70Data SOURCES Data/d70_syx_decoded.json)

target_compile_definitions(D70Clone PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(D70Clone PRIVATE /utf-8)
endif()

target_link_libraries(D70Clone
    PRIVATE
        D70Data
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
