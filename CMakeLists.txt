cmake_minimum_required(VERSION 3.22)
project(BlackLightChorus VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: link the C++ runtime statically so the .vst3 runs without the VC++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# macOS: universal binary (Apple Silicon + Intel).
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# JUCE downloads automatically. To use a checkout you already have:
#   cmake -B build -DJUCE_DIR=/path/to/JUCE
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.9
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(BlackLightChorus
    COMPANY_NAME                "LexLongcoding"
    BUNDLE_ID                   com.lexlongcoding.blacklightchorus
    PLUGIN_MANUFACTURER_CODE    Lxlc
    PLUGIN_CODE                 Blch
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "Black Light Chorus"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE      # set TRUE to auto-install into your VST3 folder
    VST3_CATEGORIES             Fx Modulation)

set(BLC_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/Theme.cpp
    Source/ui/UvKnob.cpp
    Source/ui/BlackLightBar.cpp
    Source/ui/TapePath.cpp)

target_sources(BlackLightChorus PRIVATE ${BLC_SOURCES})
target_include_directories(BlackLightChorus PRIVATE Source)

# Embedded fonts (SIL Open Font License 1.1, see Resources/Fonts)
juce_add_binary_data(BlcFonts SOURCES
    Resources/Fonts/ArchivoBlack-Regular.ttf
    Resources/Fonts/ShareTechMono-Regular.ttf)
set_target_properties(BlcFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(BLC_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_compile_definitions(BlackLightChorus PUBLIC ${BLC_DEFS})

option(BLC_HEADLESS_TEST_BUILD "Build without ALSA/JACK and optional X11 extensions (CI/test machines only)" OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND BLC_HEADLESS_TEST_BUILD)
    set(BLC_HEADLESS_DEFS JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0)
    target_compile_definitions(BlackLightChorus PUBLIC ${BLC_HEADLESS_DEFS})
endif()

target_link_libraries(BlackLightChorus
    PRIVATE juce::juce_audio_utils
            juce::juce_dsp
            BlcFonts
    PUBLIC  juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Tests
#   DSP only (no JUCE):  g++ -O2 -std=c++17 -I Source tests/dsp_test.cpp -o dsp_test && ./dsp_test out
#   Plugin + editor:     cmake -B build -DBLC_BUILD_TESTS=ON && cmake --build build --target BlackLightChorusTests
#                        then run it with an output folder: it writes the editor screenshots there
# ---------------------------------------------------------------------------
option(BLC_BUILD_TESTS "Build the test programs" OFF)
if(BLC_BUILD_TESTS)
    add_executable(dsp_test tests/dsp_test.cpp)
    target_include_directories(dsp_test PRIVATE Source)

    juce_add_console_app(BlackLightChorusTests PRODUCT_NAME "BlackLightChorusTests")
    target_sources(BlackLightChorusTests PRIVATE tests/PluginTests.cpp ${BLC_SOURCES})
    target_include_directories(BlackLightChorusTests PRIVATE Source)
    target_compile_definitions(BlackLightChorusTests PRIVATE ${BLC_DEFS} ${BLC_HEADLESS_DEFS})
    target_link_libraries(BlackLightChorusTests PRIVATE juce::juce_audio_utils juce::juce_dsp BlcFonts juce::juce_recommended_config_flags)
endif()
