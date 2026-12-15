cmake_minimum_required(VERSION 3.22)
project(MINING VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(MINING_BUILD_TESTS "Build the offline render test tool" OFF)
set(MINING_JUCE_PATH "" CACHE PATH "Local JUCE checkout (optional)")

if(MINING_JUCE_PATH)
  add_subdirectory(${MINING_JUCE_PATH} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# Embedded data: presets, textures, pickaxe sprite (+ pixel font when available)
set(MINING_DATA ${CMAKE_CURRENT_SOURCE_DIR}/data/mining_data.json)
set(MINING_FONT ${CMAKE_CURRENT_SOURCE_DIR}/data/PressStart2P-Regular.ttf)
if(EXISTS ${MINING_FONT})
  list(APPEND MINING_DATA ${MINING_FONT})
  set(MINING_HAS_FONT 1)
else()
  set(MINING_HAS_FONT 0)
endif()
juce_add_binary_data(MiningData SOURCES ${MINING_DATA})
set_target_properties(MiningData PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(MINING
  COMPANY_NAME "BUYORBEALOSER"
  PLUGIN_MANUFACTURER_CODE Bybl
  PLUGIN_CODE Mnng
  FORMATS VST3 AU Standalone
  BUNDLE_ID com.buyorbealoser.mining
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  MICROPHONE_PERMISSION_ENABLED FALSE
  PRODUCT_NAME "MINING"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(MINING PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/SynthEngine.cpp Source/Presets.cpp)
target_compile_definitions(MINING PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
  MINING_HAS_FONT=${MINING_HAS_FONT})
target_link_libraries(MINING PRIVATE MiningData juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MINING_BUILD_TESTS)
  juce_add_console_app(MiningRender PRODUCT_NAME "MiningRender")
  target_sources(MiningRender PRIVATE tools/RenderTest.cpp Source/SynthEngine.cpp Source/Presets.cpp)
  target_compile_definitions(MiningRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 MINING_HAS_FONT=0)
  target_link_libraries(MiningRender PRIVATE MiningData juce::juce_core juce::juce_audio_basics juce::juce_dsp juce::juce_recommended_config_flags)

  juce_add_console_app(MiningShot PRODUCT_NAME "MiningShot")
  target_sources(MiningShot PRIVATE tools/EditorShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/SynthEngine.cpp Source/Presets.cpp)
  target_compile_definitions(MiningShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 MINING_HAS_FONT=${MINING_HAS_FONT} JucePlugin_Name="MINING" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(MiningShot PRIVATE MiningData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
