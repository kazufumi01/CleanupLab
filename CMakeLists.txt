cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()
project(CleanupLab VERSION 0.1.7)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
  add_compile_options(/utf-8 /bigobj)
endif()

if(NOT JUCE_PATH)
  set(JUCE_PATH "$ENV{HOME}/Documents/jpkplugins/JUCE")
endif()
add_subdirectory(${JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)

option(CL_COPY_AFTER_BUILD "Copy built plugin bundles to user audio plug-in folders" ${APPLE})

if(APPLE)
  set(CL_FORMATS AU VST3 Standalone)
else()
  set(CL_FORMATS VST3 Standalone)
endif()

juce_add_plugin(CleanupLab
  COMPANY_NAME "JPK"
  PLUGIN_MANUFACTURER_CODE Jpkl
  PLUGIN_CODE Cln1
  FORMATS ${CL_FORMATS}
  PRODUCT_NAME "Cleanup Lab"
  BUNDLE_ID com.jpk.cleanuplab
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  AU_MAIN_TYPE kAudioUnitType_Effect
  VST3_CATEGORIES Fx EQ
  COPY_PLUGIN_AFTER_BUILD ${CL_COPY_AFTER_BUILD})

target_sources(CleanupLab PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

# jpk-lab-core (shared code, synced by jpk-lab-core/tools/vendor.sh; do not edit the copy)
target_include_directories(CleanupLab PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/jpk-lab-core/src)

target_compile_definitions(CleanupLab PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(CleanupLab
  PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
