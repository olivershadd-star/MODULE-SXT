# MODULE-SXT pour la Maschine+ (Linux x86-64, systeme 2.4.0 et plus). Projet a part : la version Windows ne change pas.
#   cmake -S Maschine -B build-maschine -DCMAKE_BUILD_TYPE=Release
cmake_minimum_required(VERSION 3.22)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
file(READ ${ROOT}/CMakeLists.txt main)
string(REGEX MATCH "project\\(MS2 VERSION ([0-9.]+)" found "${main}")
project(SxtMaschine VERSION ${CMAKE_MATCH_1} LANGUAGES C CXX ASM)
# Processeur de la Maschine+ (Atom E3940) : pas d'AVX.
add_compile_options(-march=x86-64-v2 -mtune=goldmont)

# Le meme moteur que sous Windows : Surge XT 1.3.4, avec le meme petit correctif de compilation.
set(SURGE ${ROOT}/libs/surge)
set(PATCH ${ROOT}/surge-patch/surge-build.patch)
find_package(Git REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND ${GIT_EXECUTABLE} apply --reverse --check ${PATCH} WORKING_DIRECTORY ${SURGE}
  RESULT_VARIABLE absent OUTPUT_QUIET ERROR_QUIET)
if(NOT absent EQUAL 0)
  execute_process(COMMAND ${GIT_EXECUTABLE} apply --whitespace=nowarn ${PATCH} WORKING_DIRECTORY ${SURGE}
    RESULT_VARIABLE failed)
  if(NOT failed EQUAL 0)
    message(FATAL_ERROR "Impossible d'appliquer ${PATCH}")
  endif()
endif()
foreach(part SURGE_BUILD_XT SURGE_BUILD_FX SURGE_BUILD_TESTRUNNER SURGE_BUILD_PYTHON_BINDINGS SURGE_BUILD_LV2
    SURGE_COPY_TO_PRODUCTS SURGE_USE_ALSA)
  set(${part} OFF CACHE BOOL "" FORCE)
endforeach()
set(SURGE_SKIP_WERROR ON CACHE BOOL "" FORCE)
set(SURGE_SKIP_STANDALONE ON CACHE BOOL "" FORCE)
add_subdirectory(${SURGE} surge EXCLUDE_FROM_ALL)

# Les 250 sons choisis, ranges dans le programme.
set(SOUNDS ${CMAKE_CURRENT_BINARY_DIR}/sons.zip)
execute_process(COMMAND ${Python3_EXECUTABLE} ${ROOT}/surge-presets/zipper.py ${SURGE}/resources/data
  ${ROOT}/surge-presets/liste.tsv ${SOUNDS} RESULT_VARIABLE failed)
if(NOT failed EQUAL 0)
  message(FATAL_ERROR "Impossible de ranger les sons")
endif()
set_source_files_properties(Sounds.S PROPERTIES COMPILE_DEFINITIONS "SOUNDS=\"${SOUNDS}\"" OBJECT_DEPENDS ${SOUNDS})

juce_add_plugin(SxtMaschine COMPANY_NAME "ANKS Labs" BUNDLE_ID com.ANKSLabs.SxtMaschine IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
  PLUGIN_MANUFACTURER_CODE Anks PLUGIN_CODE MsxM FORMATS VST3
  PLUGIN_NAME "MODULE-SXT" PRODUCT_NAME "MODULE-SXT" COPY_PLUGIN_AFTER_BUILD FALSE)
function(sxt_setup target)
  target_sources(${target} PRIVATE KnobBoard.cpp SxtEngine.cpp SxtMaschine.cpp Sounds.S)
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${target} PRIVATE JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(${target} PRIVATE surge-common surge-platform surge-juce juce::juce_audio_utils)
endfunction()
sxt_setup(SxtMaschine)
# Bibliotheque C++ incluse : la Maschine+ a la sienne, plus ancienne.
target_link_options(SxtMaschine_VST3 PRIVATE -static-libstdc++ -static-libgcc -Wl,--exclude-libs,ALL)

enable_testing()
juce_add_console_app(test_maschine PRODUCT_NAME "test_maschine")
target_sources(test_maschine PRIVATE test_maschine.cpp)
sxt_setup(test_maschine)
target_compile_definitions(test_maschine PRIVATE SXT_TEST=1)
add_test(NAME maschine COMMAND test_maschine)
