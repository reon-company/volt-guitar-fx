cmake_minimum_required(VERSION 3.22)

# These must be set before project() to configure both architectures consistently.
if(CMAKE_HOST_APPLE OR APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()

project(VoltGuitarFX VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VOLT_BUILD_PLUGIN "Build the native plug-ins and standalone application" ON)
option(VOLT_BUILD_TESTS "Build the dependency-free DSP regression tests" ON)
option(VOLT_BUILD_INTEGRATION_TESTS "Build JUCE processor, preset and editor integration tests" OFF)
set(VOLT_JUCE_PATH "" CACHE PATH "Optional existing JUCE 8 source directory")

if(VOLT_BUILD_TESTS OR VOLT_BUILD_PLUGIN)
    find_package(Threads REQUIRED)
endif()

if(VOLT_BUILD_TESTS)
    enable_testing()
    add_executable(volt_dsp_tests tests/dsp_tests.cpp)
    target_include_directories(volt_dsp_tests PRIVATE Source)
    add_test(NAME volt_dsp_tests COMMAND volt_dsp_tests)
    set_tests_properties(volt_dsp_tests PROPERTIES TIMEOUT 120)

    add_executable(volt_tuner_tests tests/tuner_tests.cpp)
    target_include_directories(volt_tuner_tests PRIVATE Source)
    target_link_libraries(volt_tuner_tests PRIVATE Threads::Threads)
    add_test(NAME volt_tuner_tests COMMAND volt_tuner_tests)
    set_tests_properties(volt_tuner_tests PROPERTIES TIMEOUT 120)

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/render_demo.cpp")
        add_executable(volt_render_demo tests/render_demo.cpp)
        target_include_directories(volt_render_demo PRIVATE Source)
    endif()
endif()

if(NOT VOLT_BUILD_PLUGIN)
    return()
endif()

if(VOLT_JUCE_PATH)
    if(NOT EXISTS "${VOLT_JUCE_PATH}/CMakeLists.txt")
        message(FATAL_ERROR "VOLT_JUCE_PATH must point to the JUCE source root.")
    endif()
    add_subdirectory("${VOLT_JUCE_PATH}" "${CMAKE_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    # JUCE 8.0.17-security, immutable source commit and verified archive checksum.
    FetchContent_Declare(juce
        URL https://github.com/juce-framework/JUCE/archive/dabd5ad13cd869cba41046947fffc8e5ce5cd662.tar.gz
        URL_HASH SHA256=302949ee39f8fce798ee2bbd30445f8f31a4ecf4643463c68c54882020e16c13)
    FetchContent_MakeAvailable(juce)
endif()

set(volt_formats VST3 Standalone)
if(APPLE)
    list(APPEND volt_formats AU)
endif()

juce_add_plugin(VoltGuitarFX
    COMPANY_NAME "VOLT Audio"
    BUNDLE_ID "audio.volt.guitarfx"
    PLUGIN_MANUFACTURER_CODE Volt
    PLUGIN_CODE Vgfx
    PRODUCT_NAME "VOLT Guitar FX"
    DESCRIPTION "Guitar overdrive, amplifier, cabinet, delay and reverb"
    VERSION ${PROJECT_VERSION}
    FORMATS ${volt_formats}
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "VOLT Guitar FX needs audio input access to process your guitar through your audio interface.")

juce_generate_juce_header(VoltGuitarFX)

# A dedicated application window provides a single guitar input, stereo outputs,
# and explicit device/monitoring controls without requiring a plug-in host.
target_sources(VoltGuitarFX_Standalone PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(VoltGuitarFX_Standalone PRIVATE
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(VoltGuitarFX_Standalone PRIVATE Threads::Threads)

target_sources(VoltGuitarFX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Parameters.h
    Source/FactoryPresets.h
    Source/DspEngine.h)

target_include_directories(VoltGuitarFX PRIVATE Source)
target_compile_definitions(VoltGuitarFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(VoltGuitarFX
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)

if(VOLT_BUILD_INTEGRATION_TESTS)
    enable_testing()
    add_executable(volt_plugin_tests tests/plugin_tests.cpp)
    # Reuse the compiled shared-code archive, including its JUCE implementations.
    # Linking juce_audio_utils again here would compile every module a second time.
    target_link_libraries(volt_plugin_tests PRIVATE VoltGuitarFX)
    target_include_directories(volt_plugin_tests PRIVATE
        Source "$<TARGET_PROPERTY:VoltGuitarFX,INCLUDE_DIRECTORIES>")
    target_compile_definitions(volt_plugin_tests PRIVATE
        "$<TARGET_PROPERTY:VoltGuitarFX,COMPILE_DEFINITIONS>")
    add_test(NAME volt_plugin_tests COMMAND volt_plugin_tests "${CMAKE_BINARY_DIR}/ui-captures")
    set_tests_properties(volt_plugin_tests PROPERTIES TIMEOUT 60)
endif()

