cmake_minimum_required (VERSION 3.22)

if (APPLE)
    set (CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Oldest macOS supported")
    if (NOT CMAKE_OSX_ARCHITECTURES)
        set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
    endif()
endif()

project (SampleFocusForFL VERSION 1.0.2 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# Standalone app is handy for testing outside FL; the release build only needs VST3.
option (SF_STANDALONE "Also build a standalone app" OFF)
option (SF_TESTS "Build the sf_tests console app" ON)

include (FetchContent)
FetchContent_Declare (JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable (JUCE)

set (SF_CORE_SOURCES
    Source/Html.cpp
    Source/SampleFocusParser.cpp
    Source/SampleFocusClient.cpp
    Source/Library.cpp
    Source/Importer.cpp)

set (SF_DEFINES
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

set (SF_FORMATS VST3)
if (APPLE)
    list (APPEND SF_FORMATS AU)   # FL Studio on Mac loads AU as well as VST3
endif()
if (SF_STANDALONE)
    list (APPEND SF_FORMATS Standalone)
endif()

function (sf_add_plugin target product code is_synth categories)
    if (is_synth)
        set (au_type kAudioUnitType_MusicDevice)
    else()
        set (au_type kAudioUnitType_Effect)
    endif()
    juce_add_plugin (${target}
        COMPANY_NAME                "doesvic"
        COMPANY_WEBSITE             "https://github.com/Anviktor2411"
        PLUGIN_MANUFACTURER_CODE    Dsvc
        PLUGIN_CODE                 ${code}
        PRODUCT_NAME                "${product}"
        FORMATS                     ${SF_FORMATS}
        IS_SYNTH                    ${is_synth}
        NEEDS_MIDI_INPUT            ${is_synth}
        NEEDS_MIDI_OUTPUT           FALSE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        NEEDS_CURL                  TRUE
        VST3_CATEGORIES             ${categories}
        COPY_PLUGIN_AFTER_BUILD     FALSE
        BUNDLE_ID                   com.doesvic.${target}
        AU_MAIN_TYPE                ${au_type})

    target_sources (${target} PRIVATE
        ${SF_CORE_SOURCES}
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/SampleList.cpp
        Source/Sidebar.cpp
        Source/WaveformView.cpp
        Source/SettingsOverlay.cpp
        Source/Theme.cpp)

    target_compile_definitions (${target} PUBLIC ${SF_DEFINES})

    target_link_libraries (${target}
        PRIVATE
            juce::juce_audio_utils
            juce::juce_audio_formats
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

# Generator for the Channel Rack, and an effect for Mixer slots.
sf_add_plugin (SampleFocusForFL   "SampleFocus for FL"    Sffl TRUE  "Instrument")
sf_add_plugin (SampleFocusForFLFX "SampleFocus for FL FX" Sffx FALSE "Fx")

if (SF_TESTS)
    juce_add_console_app (sf_tests PRODUCT_NAME "sf_tests" NEEDS_CURL TRUE)
    target_sources (sf_tests PRIVATE Tests/Tests.cpp ${SF_CORE_SOURCES})
    target_include_directories (sf_tests PRIVATE Source)
    target_compile_definitions (sf_tests PRIVATE ${SF_DEFINES} SF_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures")
    target_link_libraries (sf_tests
        PRIVATE
            juce::juce_core
            juce::juce_events
            juce::juce_data_structures
            juce::juce_audio_basics
            juce::juce_audio_formats
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
