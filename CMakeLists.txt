cmake_minimum_required(VERSION 3.22)
cmake_policy(SET CMP0091 NEW)

# Même réglages de base que Surge XT (bibliothèque C statique sous Windows, C++17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "" FORCE)
endif()

project(MS2 VERSION 1.3.1 LANGUAGES C CXX ASM)

set(MS2_BUILD 0 CACHE STRING "Numéro de build")

# ----------------------------------------------------------------------------
# Moteur : Surge XT 1.3.4 (GPL-3.0), en sous-module dans libs/surge
# ----------------------------------------------------------------------------
set(MS2_SURGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/surge" CACHE PATH "Sources de Surge XT")
set(MS2_SURGE_PATCH "${CMAKE_CURRENT_SOURCE_DIR}/surge-patch/surge-build.patch")

if(NOT EXISTS "${MS2_SURGE_DIR}/libs/tuning-library/README.md")
  message(FATAL_ERROR "Sous-modules absents : lance  git submodule update --init --recursive")
endif()

# Petit correctif de compilation de Surge (pas d'outil pluginval, avertissements non bloquants). Appliqué une seule fois.
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${MS2_SURGE_PATCH}"
                WORKING_DIRECTORY "${MS2_SURGE_DIR}" RESULT_VARIABLE MS2_PATCH_PRESENT OUTPUT_QUIET ERROR_QUIET)
if(NOT MS2_PATCH_PRESENT EQUAL 0)
  execute_process(COMMAND "${GIT_EXECUTABLE}" apply --whitespace=nowarn "${MS2_SURGE_PATCH}"
                  WORKING_DIRECTORY "${MS2_SURGE_DIR}" RESULT_VARIABLE MS2_PATCH_RESULT)
  if(NOT MS2_PATCH_RESULT EQUAL 0)
    message(FATAL_ERROR "Impossible d'appliquer ${MS2_SURGE_PATCH}")
  endif()
  message(STATUS "Correctif de compilation appliqué à Surge")
endif()

set(SURGE_BUILD_XT OFF CACHE BOOL "" FORCE)
set(SURGE_BUILD_FX OFF CACHE BOOL "" FORCE)
set(SURGE_BUILD_TESTRUNNER OFF CACHE BOOL "" FORCE)
set(SURGE_BUILD_PYTHON_BINDINGS OFF CACHE BOOL "" FORCE)
set(SURGE_BUILD_LV2 OFF CACHE BOOL "" FORCE)
set(SURGE_COPY_TO_PRODUCTS OFF CACHE BOOL "" FORCE)
set(SURGE_SKIP_WERROR ON CACHE BOOL "" FORCE)
add_subdirectory("${MS2_SURGE_DIR}" surge EXCLUDE_FROM_ALL)

if(MSVC)
  target_compile_options(surge-common PRIVATE /utf-8)
endif()

# ----------------------------------------------------------------------------
# Le plugin MODULE-SXT : page cockpit + moteur Surge + séquenceur
# ----------------------------------------------------------------------------
juce_add_plugin(MS2
  PRODUCT_NAME "MODULE-SXT"
  COMPANY_NAME "ANKS Labs"
  BUNDLE_ID "com.ankslabs.modulesxt"
  PLUGIN_MANUFACTURER_CODE Anks
  PLUGIN_CODE Msxt
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  VST3_CATEGORIES Instrument Synth
  FORMATS VST3 Standalone)

target_sources(MS2 PRIVATE
  Source/MS2Processor.cpp
  Source/MS2Editor.cpp
  Source/MS2Look.cpp
  Source/MS2Presets.cpp
  Source/MS2Sequencer.cpp
  Source/MS2Loops.cpp
  Source/MS2Kinetakt.cpp
  third_party/kinetakt/sequence_facade.cpp
  third_party/kinetakt/sequence_helpers.cpp
  third_party/kinetakt/ui.cpp
  Source/MS2Resource.cpp)


target_compile_definitions(MS2 PRIVATE
  MS2_VERSION_TEXT="v${PROJECT_VERSION} b${MS2_BUILD}"
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MS2 PRIVATE
  surge-common
  surge-platform
  surge-juce
  juce::juce_graphics
  juce::juce_audio_utils
  juce::juce_audio_processors
  juce::juce_audio_plugin_client)

# Outil de vérification hors plugin (rendu des presets, captures)
juce_add_console_app(MS2Tool PRODUCT_NAME "MS2Tool")
set_target_properties(MS2Tool PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(MS2Tool PRIVATE
  Source/MS2Tool.cpp
  Source/MS2Processor.cpp
  Source/MS2Editor.cpp
  Source/MS2Look.cpp
  Source/MS2Presets.cpp
  Source/MS2Sequencer.cpp
  Source/MS2Loops.cpp
  Source/MS2Kinetakt.cpp
  third_party/kinetakt/sequence_facade.cpp
  third_party/kinetakt/sequence_helpers.cpp
  third_party/kinetakt/ui.cpp
  Source/MS2Resource.cpp)
target_compile_definitions(MS2Tool PRIVATE
  MS2_VERSION_TEXT="outil"
  JucePlugin_Name="MODULE-SXT"
  JucePlugin_IsSynth=1
  JucePlugin_WantsMidiInput=1
  JucePlugin_ProducesMidiOutput=0
  JucePlugin_IsMidiEffect=0
  JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(MS2Tool PRIVATE
  surge-common
  surge-platform
  surge-juce
  juce::juce_graphics
  juce::juce_audio_utils
  juce::juce_audio_processors)
if(MS2_DEBUG_TOOL)
  target_compile_options(MS2Tool PRIVATE -g -O0)
endif()


# Kinétakt (séquenceur repris de MODULAR) : chaînes u8 écrites en char ordinaire
foreach(t MS2 MS2Tool)
  target_include_directories(${t} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/kinetakt" "${CMAKE_CURRENT_SOURCE_DIR}/Source")
endforeach()
if(MSVC)
  set_source_files_properties(third_party/kinetakt/ui.cpp third_party/kinetakt/sequence_facade.cpp third_party/kinetakt/sequence_helpers.cpp Source/MS2Kinetakt.cpp Source/MS2Editor.cpp PROPERTIES COMPILE_OPTIONS "/Zc:char8_t-")
else()
  set_source_files_properties(third_party/kinetakt/ui.cpp third_party/kinetakt/sequence_facade.cpp third_party/kinetakt/sequence_helpers.cpp Source/MS2Kinetakt.cpp Source/MS2Editor.cpp PROPERTIES COMPILE_OPTIONS "-fno-char8_t")
endif()

# ----------------------------------------------------------------------------
# Presets Surge rangés DANS le programme (application autonome, VST3, outil) :
# une archive zip mise dans les ressources Windows du fichier.
# ----------------------------------------------------------------------------
if(WIN32)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(MS2_PRESET_LIST "${CMAKE_CURRENT_SOURCE_DIR}/surge-presets/liste.tsv")
  set(MS2_PRESET_ZIP "${CMAKE_CURRENT_BINARY_DIR}/surge-presets.zip")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MS2_PRESET_LIST}")
  if(NOT EXISTS "${MS2_PRESET_ZIP}" OR "${MS2_PRESET_LIST}" IS_NEWER_THAN "${MS2_PRESET_ZIP}")
    execute_process(
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/surge-presets/zipper.py"
              "${MS2_SURGE_DIR}/resources/data" "${MS2_PRESET_LIST}" "${MS2_PRESET_ZIP}"
      RESULT_VARIABLE zr)
    if(NOT zr EQUAL 0)
      message(FATAL_ERROR "Impossible de ranger les presets Surge")
    endif()
  endif()
  set(MS2_PRESET_RC "${CMAKE_CURRENT_BINARY_DIR}/surge-presets.rc")
  file(WRITE "${MS2_PRESET_RC}" "MS2_SURGE_PRESETS RCDATA \"${MS2_PRESET_ZIP}\"\n")
  foreach(t MS2_Standalone MS2_VST3 MS2Tool)
    target_sources(${t} PRIVATE "${MS2_PRESET_RC}")
  endforeach()
endif()

if(MSVC)
  # mêmes options que Surge XT sous Windows
  foreach(t MS2 MS2Tool)
    target_compile_options(${t} PRIVATE /utf-8 /Zc:__cplusplus /Zc:alignedNew /bigobj /MP /Zc:char8_t- /wd4244 /wd4305 /wd4267 /wd4018)
    target_compile_definitions(${t} PRIVATE _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
  endforeach()
endif()
