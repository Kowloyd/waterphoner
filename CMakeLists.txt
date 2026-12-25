cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary (Apple Silicon + Intel)")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "Static runtime: no VC++ redistributable needed")
project(Waterphone VERSION 1.0.0 LANGUAGES C CXX)

option(WATERPHONE_BUILD_PLUGIN "Build VST3 / AU / Standalone (needs JUCE 8)" ON)
option(WATERPHONE_BUILD_TESTS  "Build tests and command-line tools" ON)
option(WATERPHONE_AVX2         "x86-64 only: require AVX2/FMA (about a third less CPU; will not run on older machines)" OFF)
set(WATERPHONE_JUCE_DIR "" CACHE PATH "Local JUCE 8 checkout; empty = download the pinned release")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ---- JUCE-free synthesis core ---------------------------------------------------------------
add_library(waterphone_core STATIC
  Source/Core/Engine.cpp Source/VoiceManager/Voice.cpp Source/Effects/Effects.cpp
  Source/Parameters/Parameters.cpp Source/Presets/FactoryPresets.cpp Source/Presets/Randomiser.cpp)
target_include_directories(waterphone_core PUBLIC Source)
if(MSVC)
  target_compile_options(waterphone_core PRIVATE /W3 /O2 /utf-8)
  target_compile_definitions(waterphone_core PUBLIC _USE_MATH_DEFINES NOMINMAX)
  if(WATERPHONE_AVX2)
    target_compile_options(waterphone_core PRIVATE /arch:AVX2)
  endif()
else()
  target_compile_options(waterphone_core PRIVATE -Wall -Wextra -O3 -fno-math-errno -ffp-contract=fast)
  if(WATERPHONE_AVX2)
    target_compile_options(waterphone_core PRIVATE -mavx2 -mfma)
  endif()
endif()

if(WATERPHONE_BUILD_TESTS)
  enable_testing()
  add_executable(waterphone_tests Tests/Tests.cpp)
  add_executable(waterphone_render Tools/RenderWav.cpp)
  add_executable(waterphone_level Tools/LevelPresets.cpp)
  foreach(t waterphone_tests waterphone_render waterphone_level)
    target_link_libraries(${t} PRIVATE waterphone_core)
  endforeach()
  add_test(NAME core_fast COMMAND waterphone_tests --fast)
endif()

if(WATERPHONE_BUILD_PLUGIN)
  if(WATERPHONE_JUCE_DIR)
    add_subdirectory(${WATERPHONE_JUCE_DIR} JUCE)
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
  endif()

  set(formats VST3 Standalone)
  if(APPLE)
    list(APPEND formats AU)
  endif()
  juce_add_plugin(Waterphone
    COMPANY_NAME "Waterphone Audio" BUNDLE_ID com.waterphoneaudio.waterphone
    PLUGIN_MANUFACTURER_CODE Wtph PLUGIN_CODE Wph1 PRODUCT_NAME "Waterphone"
    FORMATS ${formats} IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Synth AU_MAIN_TYPE kAudioUnitType_MusicDevice COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(Waterphone PRIVATE
    Source/Plugin/Processor.cpp Source/Plugin/PresetManager.cpp
    Source/GUI/Editor.cpp Source/GUI/Pages.cpp Source/GUI/Widgets.cpp Source/GUI/Visuals.cpp)
  target_compile_definitions(Waterphone PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=0)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(PkgConfig REQUIRED)     # degrade gracefully on machines without every X11 / ALSA header
    foreach(pair "alsa:JUCE_ALSA" "xrandr:JUCE_USE_XRANDR" "xinerama:JUCE_USE_XINERAMA" "xcursor:JUCE_USE_XCURSOR")
      string(REPLACE ":" ";" pair ${pair})
      list(GET pair 0 lib)
      list(GET pair 1 flag)
      pkg_check_modules(HAVE_${lib} QUIET ${lib})
      if(NOT HAVE_${lib}_FOUND)
        message(WARNING "${lib} development files not found: building with ${flag}=0")
        target_compile_definitions(Waterphone PUBLIC ${flag}=0)
      endif()
    endforeach()
  endif()
  target_link_libraries(Waterphone PRIVATE waterphone_core juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  if(WATERPHONE_BUILD_TESTS)
    juce_add_console_app(waterphone_ui_test)     # runs the real processor + editor in-process
    target_sources(waterphone_ui_test PRIVATE Tests/UiTest.cpp Source/Plugin/Processor.cpp Source/Plugin/PresetManager.cpp
      Source/GUI/Editor.cpp Source/GUI/Pages.cpp Source/GUI/Widgets.cpp Source/GUI/Visuals.cpp)
    target_compile_definitions(waterphone_ui_test PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_ALSA=0)
    target_link_libraries(waterphone_ui_test PRIVATE waterphone_core juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    juce_add_console_app(waterphone_host_test)
    target_sources(waterphone_host_test PRIVATE Tests/HostTest.cpp)
    target_compile_definitions(waterphone_host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_ALSA=0)
    target_link_libraries(waterphone_host_test PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)
  endif()
endif()
