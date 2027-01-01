# SWARM pour la Maschine+ (Linux x86-64, systeme 2.4.0 et plus). Projet a part : la version Windows ne change pas.
#   cmake -S Maschine -B build-maschine -DCMAKE_BUILD_TYPE=Release
cmake_minimum_required(VERSION 3.22)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/../CMakeLists.txt main)
string(REGEX MATCH "project\\(ANKS_Swarm_01 VERSION ([0-9.]+)" found "${main}")
project(SwarmMaschine VERSION ${CMAKE_MATCH_1} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Processeur de la Maschine+ (Atom E3940) : pas d'AVX.
add_compile_options(-march=x86-64-v2 -mtune=goldmont)

set(JUCE_COMMIT 51a8a6d7aeae7326956d747737ccf1575e61e209)
if(DEFINED ANKS_JUCE_PATH)
  add_subdirectory(${ANKS_JUCE_PATH} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce URL https://github.com/juce-framework/JUCE/archive/${JUCE_COMMIT}.tar.gz)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(SwarmMaschine COMPANY_NAME "ANKS Labs" BUNDLE_ID com.ANKSLabs.SwarmMaschine IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
  PLUGIN_MANUFACTURER_CODE AnkS PLUGIN_CODE SwaM FORMATS VST3
  PLUGIN_NAME "SWARM" PRODUCT_NAME "SWARM" COPY_PLUGIN_AFTER_BUILD FALSE)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(SYNTH ${ROOT}/Source)
set(KINETAKT ${ROOT}/third_party/kinetakt)
set(SOURCES KnobBoard.cpp HostedSynth.cpp SwarmMaschine.cpp
  ${SYNTH}/PluginProcessor.cpp ${SYNTH}/PluginEditor.cpp ${SYNTH}/AnksLook.cpp ${SYNTH}/MotionSequencer.cpp
  ${SYNTH}/SequencerEditor.cpp ${SYNTH}/PresetLibrary.cpp ${SYNTH}/Mutator.cpp ${SYNTH}/Studio.cpp
  ${SYNTH}/StudioPages.cpp ${KINETAKT}/ui.cpp ${KINETAKT}/sequence_facade.cpp ${KINETAKT}/sequence_helpers.cpp)
# Le plugin Windows a sa propre porte d'entree : ici elle change de nom, celle de la Maschine+ prend sa place.
set_source_files_properties(${SYNTH}/PluginProcessor.cpp PROPERTIES COMPILE_DEFINITIONS createPluginFilter=createDesktopPlugin)
set_source_files_properties(${KINETAKT}/ui.cpp PROPERTIES COMPILE_OPTIONS "-fno-char8_t;-w")

function(swarm_setup target)
  juce_generate_juce_header(${target})
  target_sources(${target} PRIVATE ${SOURCES})
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SYNTH} ${ROOT})
  target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_ALSA=0 JUCE_JACK=0)
  target_link_libraries(${target} PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp
    juce::juce_gui_extra PUBLIC juce::juce_recommended_config_flags)
endfunction()
swarm_setup(SwarmMaschine)
# Bibliotheque C++ incluse : la Maschine+ a la sienne, plus ancienne.
target_link_options(SwarmMaschine_VST3 PRIVATE -static-libstdc++ -static-libgcc)

enable_testing()
juce_add_console_app(test_maschine PRODUCT_NAME "test_maschine")
target_sources(test_maschine PRIVATE test_maschine.cpp)
swarm_setup(test_maschine)
target_compile_definitions(test_maschine PRIVATE JucePlugin_VersionString="${PROJECT_VERSION}")
add_test(NAME maschine COMMAND test_maschine)
