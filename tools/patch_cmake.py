p = 'CMakeLists.txt'; s = open(p).read()
a = s.index('juce_add_plugin(CleanupLab')
s = s[:a] + '''# Two plugins from one source tree (CL_DYNAMIC selects the edition, see Source/CleanDSP.h):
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
    Source/PluginEditor.cpp)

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

cl_add_edition(CleanupLab "Cleanup Lab" Cln1 com.jpk.cleanuplab 0 "Fx EQ")
cl_add_edition(DynamicCleanupLab "Dynamic Cleanup Lab" Dcl1 com.jpk.dynamiccleanuplab 1 "Fx Dynamics")
'''
s = s.replace('project(CleanupLab VERSION 0.1.8)', 'project(CleanupLab VERSION 0.2.0)')
open(p, 'w').write(s)

p = 'build.sh'; s = open(p).read()
s = s.replace('  auval -v aufx Cln1 Jpkl | tail -5', '  auval -v aufx Cln1 Jpkl | tail -3\n  auval -v aufx Dcl1 Jpkl | tail -3')
open(p, 'w').write(s)

p = 'test/CMakeLists.txt'; s = open(p).read()
s += '''
# Dynamic Cleanup Lab edition
juce_add_console_app(DspTestDyn PRODUCT_NAME DspTestDyn)
target_include_directories(DspTestDyn PRIVATE ${PLUG}/Source ${PLUG}/ThirdParty/jpk-lab-core/src)
target_compile_definitions(DspTestDyn PRIVATE CL_DYNAMIC=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_sources(DspTestDyn PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/dsp_test.cpp)
target_link_libraries(DspTestDyn PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)

juce_add_console_app(ShotTestDyn PRODUCT_NAME ShotTestDyn)
target_include_directories(ShotTestDyn PRIVATE ${PLUG}/Source ${PLUG}/ThirdParty/jpk-lab-core/src)
target_compile_definitions(ShotTestDyn PRIVATE CL_DYNAMIC=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="DynamicCleanupLabTest" JucePlugin_Build_Standalone=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_sources(ShotTestDyn PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/shot_test.cpp ${PLUG}/Source/PluginProcessor.cpp ${PLUG}/Source/PluginEditor.cpp)
target_link_libraries(ShotTestDyn PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)
'''
open(p, 'w').write(s)
p = 'test/run.sh'; s = open(p).read()
s = s.replace('./build/ShotTest_artefacts/Release/ShotTest shots', './build/DspTestDyn_artefacts/Release/DspTestDyn | tee shots/dsp_dyn.txt\n./build/ShotTest_artefacts/Release/ShotTest shots\n./build/ShotTestDyn_artefacts/Release/ShotTestDyn shots')
open(p, 'w').write(s)
print('ok')
