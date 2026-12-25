cmake_minimum_required(VERSION 3.22)
# These two must be set before project(), or CMake ignores them.
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal: Apple silicon + Intel")
endif()

# Raise the version with every build that is handed out: macOS and Logic only refresh what they remember about a plugin when it goes up.
project(ClockedTone VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(CT_ENGINE_ONLY "Only the engine and its tests (no JUCE, no plugin)" OFF)
enable_testing()

# ---- the engine: plain C++, no JUCE ----
add_library(ct_engine STATIC engine/StepSequencer.cpp engine/Transposer.cpp)
target_include_directories(ct_engine PUBLIC engine)
set_target_properties(ct_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
foreach(t seq_test compare_test transposer_test)
  add_executable(${t} tests/${t}.cpp)
  target_link_libraries(${t} PRIVATE ct_engine)
  add_test(NAME ${t} COMMAND ${t})
  if(APPLE)
    set_target_properties(${t} PROPERTIES OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}") # they only run on the build machine
  endif()
endforeach()
target_compile_options(seq_test PRIVATE -w)
if(CT_ENGINE_ONLY)
  return()
endif()

# ---- the plugin ----
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(CTFonts NAMESPACE CTFontData HEADER_NAME CTFontData.h SOURCES
  plugin/Fonts/SpaceGrotesk-Regular.ttf plugin/Fonts/SpaceGrotesk-Medium.ttf plugin/Fonts/Marcellus-Regular.ttf)
set_target_properties(CTFonts PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

set(CT_SOURCES plugin/PluginProcessor.cpp plugin/PluginEditor.cpp plugin/PanelLook.cpp plugin/Views.cpp)
set(CT_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

# The names and codes are fixed: Logic finds the plugin in saved projects by them.
if(APPLE)
  set(CT_FORMATS AU VST3)
else()
  set(CT_FORMATS VST3)
endif()
juce_add_plugin(ClockedTone
  COMPANY_NAME "particledots"
  BUNDLE_ID "com.particledots.clockedtone"
  PLUGIN_MANUFACTURER_CODE Pdot
  PLUGIN_CODE Cktn
  FORMATS ${CT_FORMATS}
  PRODUCT_NAME "ClockedTone"
  PLUGIN_NAME "Clocked Tone"
  DESCRIPTION "Two linked step sequencers: a melody and its transposition"
  IS_SYNTH FALSE
  IS_MIDI_EFFECT TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  AU_MAIN_TYPE kAudioUnitType_MIDIProcessor
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(ClockedTone PRIVATE ${CT_SOURCES})
target_compile_definitions(ClockedTone PUBLIC ${CT_DEFS})
target_link_libraries(ClockedTone PRIVATE CTFonts ct_engine juce::juce_audio_utils juce::juce_audio_processors
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---- checks that drive the real plugin and its window without a host ----
foreach(t plugin_test panel_check)
  add_executable(${t} tests/${t}.cpp ${CT_SOURCES})
  target_compile_definitions(${t} PRIVATE ${CT_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 CT_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  target_link_libraries(${t} PRIVATE CTFonts ct_engine juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
  add_test(NAME ${t} COMMAND ${t})
  if(APPLE)
    set_target_properties(${t} PROPERTIES OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}") # they only run on the build machine
  endif()
endforeach()
