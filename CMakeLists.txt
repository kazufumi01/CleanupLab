cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()
project(CleanupLab VERSION 0.2.13)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
  add_compile_options(/utf-8 /bigobj)
endif()

# local JUCE: -DJUCE_PATH=/path/to/JUCE (default: ~/Documents/jpkplugins/JUCE if present); otherwise fetched from GitHub (Windows CI)
if(NOT JUCE_PATH AND EXISTS "$ENV{HOME}/Documents/jpkplugins/JUCE")
  set(JUCE_PATH "$ENV{HOME}/Documents/jpkplugins/JUCE")
endif()
if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

option(CL_COPY_AFTER_BUILD "Copy built plugin bundles to user audio plug-in folders" ${APPLE})

if(APPLE)
  set(CL_FORMATS AU VST3 Standalone)
else()
  set(CL_FORMATS VST3 Standalone)
endif()

# Two plugins from one source tree (CL_DYNAMIC selects the edition, see Source/CleanDSP.h):
#   (DAW names: MSN020 Cleanup / MSN025 Dynamic Cleanup — Mix Study Note series)
#   Cleanup Lab          — static tools: filters, bells, notches (no latency)
#   Dynamic Cleanup Lab  — dynamic EQ / de-esser, gate / expander, resonance suppressor (latency 2048 samples)
function(cl_add_edition target product code bundle dynamic vst3cats)
  juce_add_plugin(${target}
    COMPANY_NAME "JPK"
    PLUGIN_MANUFACTURER_CODE Jpkl
    PLUGIN_CODE ${code}
    FORMATS ${CL_FORMATS}
    PRODUCT_NAME "${product}"
    BUNDLE_ID ${bundle}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES ${vst3cats}
    COPY_PLUGIN_AFTER_BUILD ${CL_COPY_AFTER_BUILD})

  target_sources(${target} PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/CoachText.cpp)

  # jpk-lab-core (shared code, synced by jpk-lab-core/tools/vendor.sh; do not edit the copy)
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/jpk-lab-core/src)

  target_compile_definitions(${target} PUBLIC
    CL_DYNAMIC=${dynamic}
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

  target_link_libraries(${target}
    PRIVATE
      juce::juce_audio_utils
      juce::juce_dsp
    PUBLIC
      juce::juce_recommended_config_flags
      juce::juce_recommended_lto_flags
      juce::juce_recommended_warning_flags)
endfunction()

cl_add_edition(CleanupLab "MSN020 Cleanup" Cln1 com.jpk.cleanuplab 0 "Fx EQ")
cl_add_edition(DynamicCleanupLab "MSN025 Dynamic Cleanup" Dcl1 com.jpk.dynamiccleanuplab 1 "Fx Dynamics")
