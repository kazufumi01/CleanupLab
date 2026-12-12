cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(CleanupLabTests VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT JUCE_PATH)
  set(JUCE_PATH "$ENV{HOME}/Documents/jpkplugins/JUCE")
endif()
if(NOT PLUG)
  set(PLUG "${CMAKE_CURRENT_SOURCE_DIR}/..")
endif()

add_subdirectory(${JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)

juce_add_console_app(DspTest PRODUCT_NAME DspTest)
target_include_directories(DspTest PRIVATE ${PLUG}/Source ${PLUG}/ThirdParty/jpk-lab-core/src)
target_compile_definitions(DspTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_sources(DspTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/dsp_test.cpp)
target_link_libraries(DspTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)

juce_add_console_app(ShotTest PRODUCT_NAME ShotTest)
target_include_directories(ShotTest PRIVATE ${PLUG}/Source ${PLUG}/ThirdParty/jpk-lab-core/src)
target_compile_definitions(ShotTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="CleanupLabTest" JucePlugin_Build_Standalone=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_sources(ShotTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/shot_test.cpp ${PLUG}/Source/PluginProcessor.cpp ${PLUG}/Source/PluginEditor.cpp ${PLUG}/Source/CoachText.cpp)
target_link_libraries(ShotTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)

# Dynamic Cleanup Lab edition
juce_add_console_app(DspTestDyn PRODUCT_NAME DspTestDyn)
target_include_directories(DspTestDyn PRIVATE ${PLUG}/Source ${PLUG}/ThirdParty/jpk-lab-core/src)
target_compile_definitions(DspTestDyn PRIVATE CL_DYNAMIC=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_sources(DspTestDyn PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/dsp_test.cpp)
target_link_libraries(DspTestDyn PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)

juce_add_console_app(ShotTestDyn PRODUCT_NAME ShotTestDyn)
target_include_directories(ShotTestDyn PRIVATE ${PLUG}/Source ${PLUG}/ThirdParty/jpk-lab-core/src)
target_compile_definitions(ShotTestDyn PRIVATE CL_DYNAMIC=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="DynamicCleanupLabTest" JucePlugin_Build_Standalone=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_sources(ShotTestDyn PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/shot_test.cpp ${PLUG}/Source/PluginProcessor.cpp ${PLUG}/Source/PluginEditor.cpp ${PLUG}/Source/CoachText.cpp)
target_link_libraries(ShotTestDyn PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)
