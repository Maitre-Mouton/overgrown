cmake_minimum_required(VERSION 3.22)

# Must be set before project() to take effect.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

project(Overgrow VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(OVERGROW_BUILD_TESTS "Build the core unit tests and the offline render test" ON)
option(OVERGROW_BUILD_STANDALONE "Also build a Standalone app (handy for quick tests with an audio interface)" OFF)
option(OVERGROW_COPY_PLUGINS "Copy the built VST3/AU into ~/Library/Audio/Plug-Ins after building" OFF)

#==============================================================================
# Trial and licence key (Source/plugin/Licence.h). Off, everything is unlocked for good: betas and tests.
# On, it is the version that is sold, and it needs the ids of the Polar shop it is sold in.
option(OVERGROW_LICENSING "Build the version that is sold: a free trial, then a licence key" OFF)
set(OVERGROW_TRIAL_DAYS 7 CACHE STRING "Length of the free trial, in days")
set(OVERGROW_KEY_SERVER "https://api.polar.sh" CACHE STRING "Polar API (https://sandbox-api.polar.sh to try it with play money)")
set(OVERGROW_POLAR_ORG "" CACHE STRING "Polar organization id")
set(OVERGROW_POLAR_CLASSIC "" CACHE STRING "Polar id of the licence key benefit of Overgrown")
set(OVERGROW_POLAR_GENERATIVE "" CACHE STRING "Polar id of the licence key benefit of the Generative Edition")
set(OVERGROW_BUY_URL "" CACHE STRING "The page the plugin's buy button opens")
# When a newer version is out, a button in the window says so (Source/plugin/Updates.h). Empty: it never looks.
set(OVERGROW_UPDATE_URL "" CACHE STRING "What it reads: the site's version.json, or https://api.github.com/repos/<owner>/<name>/releases?per_page=1")
set(OVERGROW_UPDATE_PAGE "" CACHE STRING "The page that button opens. Empty: the one version.json sits next to")
if(OVERGROW_LICENSING)
    foreach(setting IN ITEMS KEY_SERVER POLAR_ORG POLAR_CLASSIC POLAR_GENERATIVE BUY_URL UPDATE_URL)
        if(NOT OVERGROW_${setting})
            message(FATAL_ERROR "OVERGROW_LICENSING is on: set OVERGROW_${setting} too. A copy that is sold has to unlock, and hear about updates.")
        endif()
    endforeach()
endif()
# A free beta can have a last day. After it only the original sound comes out, like at the end of a trial, and the plugin
# leads to the next version, so nobody keeps the whole thing for free. Empty: it never ends.
set(OVERGROW_BETA_ENDS "" CACHE STRING "Last day of a free beta, like 2027-06-30")
if(OVERGROW_BETA_ENDS)
    if(NOT OVERGROW_BETA_ENDS MATCHES "^20[0-9][0-9]-(0[1-9]|1[0-2])-(0[1-9]|[12][0-9]|3[01])$")
        message(FATAL_ERROR "OVERGROW_BETA_ENDS is a day like 2027-06-30, not \"${OVERGROW_BETA_ENDS}\".")
    endif()
    if(OVERGROW_LICENSING OR NOT OVERGROW_UPDATE_PAGE)
        message(FATAL_ERROR "OVERGROW_BETA_ENDS is for a free beta (OVERGROW_LICENSING off), and needs OVERGROW_UPDATE_PAGE: where the next version will be.")
    endif()
endif()
set(OVERGROW_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(Source/plugin/LicenceConfig.h.in "${OVERGROW_GENERATED_DIR}/LicenceConfig.h" @ONLY)

#==============================================================================
# JUCE (fetched at configure time; set FETCHCONTENT_SOURCE_DIR_JUCE to use a local checkout)
include(FetchContent)
FetchContent_Declare(
    JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.6.tar.gz
    URL_HASH SHA256=103e6c9d5f17f19bc7b5485a890573609d326513aad4db6b045181f4936ef424
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(JUCE)

#==============================================================================
# Portable DSP core: plain C++17, no JUCE. Builds for desktop or embedded.
add_library(overgrow_core STATIC
    Source/core/BedPlayer.cpp
    Source/core/OvergrowEngine.cpp
    Source/core/CounterMelody.cpp
    Source/core/EnvelopeFollower.cpp
    Source/core/Fft.cpp
    Source/core/GrainCloud.cpp
    Source/core/KeyEstimator.cpp
    Source/core/KeyResonator.cpp
    Source/core/OneShotPool.cpp
    Source/core/OnsetDetector.cpp
    Source/core/PitchTracker.cpp
    Source/core/ReverseSwell.cpp
    Source/core/SampleConditioner.cpp
    Source/core/SampleEq.cpp
    Source/core/SamplePool.cpp
    Source/core/SpaceReverb.cpp
    Source/core/SpectralBloom.cpp
    Source/core/TapeWear.cpp
)
target_include_directories(overgrow_core PUBLIC Source/core)
target_compile_features(overgrow_core PUBLIC cxx_std_17)
set_target_properties(overgrow_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(overgrow_core PRIVATE -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion)
endif()

#==============================================================================
# JUCE-side sources shared by the plugin and the render test.
set(OVERGROW_PLUGIN_SOURCES
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/Doodle.cpp
    Source/plugin/GardenScene.cpp
    Source/plugin/Licence.cpp
    Source/plugin/LicencePanel.cpp
    Source/plugin/Updates.cpp
    Source/sources/EmbeddedSoundSource.cpp
    Source/sources/FolderSoundSource.cpp
    Source/sources/GeneratorSource.cpp
    Source/sources/SampleLibrary.cpp
)

# The starter kit compiled into the plugin (see generator/make_starter_kit.sh).
# Only macOS decodes .m4a: elsewhere, point OVERGROW_STARTER_DIR at a copy of the kit in .wav or .ogg.
set(OVERGROW_STARTER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Starter" CACHE PATH "The sounds built into the plugin")
file(GLOB OVERGROW_STARTER_SOUNDS CONFIGURE_DEPENDS
    "${OVERGROW_STARTER_DIR}/*.m4a" "${OVERGROW_STARTER_DIR}/*.ogg" "${OVERGROW_STARTER_DIR}/*.wav")
if(NOT OVERGROW_STARTER_SOUNDS)
    message(FATAL_ERROR "${OVERGROW_STARTER_DIR} is empty: run generator/make_starter_kit.sh")
endif()
juce_add_binary_data(OvergrowStarterData
    NAMESPACE StarterData
    HEADER_NAME StarterData.h
    SOURCES ${OVERGROW_STARTER_SOUNDS})
set_target_properties(OvergrowStarterData PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(OVERGROW_JUCE_MODULES
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_cryptography
    juce::juce_dsp
)

set(OVERGROW_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
)

#==============================================================================
# The plugin
set(OVERGROW_FORMATS AU VST3)
if(OVERGROW_BUILD_STANDALONE)
    list(APPEND OVERGROW_FORMATS Standalone)
endif()

juce_add_plugin(Overgrow
    COMPANY_NAME "Overgrown"
    BUNDLE_ID "com.overgrown.plugin"
    PLUGIN_MANUFACTURER_CODE Ovgr
    PLUGIN_CODE Ogrw
    FORMATS ${OVERGROW_FORMATS}
    PRODUCT_NAME "Overgrown"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Overgrown listens to the sound you play into it."
    VST3_CATEGORIES Fx Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD ${OVERGROW_COPY_PLUGINS}
)

target_sources(Overgrow PRIVATE ${OVERGROW_PLUGIN_SOURCES})
target_include_directories(Overgrow PRIVATE Source/plugin Source/sources "${OVERGROW_GENERATED_DIR}")
target_compile_definitions(Overgrow PUBLIC ${OVERGROW_JUCE_DEFINITIONS})
target_link_libraries(Overgrow
    PRIVATE
        overgrow_core
        OvergrowStarterData
        ${OVERGROW_JUCE_MODULES}
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# JUCE only repairs bundle signatures inside its optional copy step, and signs the
# VST3 before regenerating moduleinfo.json. Re-sign every bundle (ad-hoc) as the
# last build step so the artefacts in build/ are valid to install by hand.
if(APPLE)
    foreach(format IN LISTS OVERGROW_FORMATS)
        add_custom_command(TARGET Overgrow_${format} POST_BUILD
            COMMAND xcrun codesign --force --sign - "$<TARGET_BUNDLE_DIR:Overgrow_${format}>"
            COMMENT "Ad-hoc signing Overgrown ${format}"
            VERBATIM)
    endforeach()
endif()

#==============================================================================
if(OVERGROW_BUILD_TESTS)
    enable_testing()

    # Core unit tests: no JUCE at all, proving the DSP core stands alone.
    add_executable(overgrow_core_tests tests/CoreTests.cpp)
    target_link_libraries(overgrow_core_tests PRIVATE overgrow_core)
    add_test(NAME core_tests COMMAND overgrow_core_tests)

    # The trial, the licence key and the update notice, against made-up servers and clocks.
    juce_add_console_app(overgrow_licence_tests PRODUCT_NAME "overgrow_licence_tests")
    target_sources(overgrow_licence_tests PRIVATE tests/LicenceTests.cpp Source/plugin/Licence.cpp Source/plugin/Updates.cpp)
    target_include_directories(overgrow_licence_tests PRIVATE Source/plugin "${OVERGROW_GENERATED_DIR}")
    target_compile_definitions(overgrow_licence_tests PRIVATE ${OVERGROW_JUCE_DEFINITIONS} OVERGROW_OFFLINE=1)
    target_link_libraries(overgrow_licence_tests
        PRIVATE
            juce::juce_core
            juce::juce_cryptography
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
    add_test(NAME licence_tests COMMAND overgrow_licence_tests)

    # Offline render through the real processor + loader thread, with an
    # allocation tripwire around processBlock().
    juce_add_console_app(overgrow_render_test PRODUCT_NAME "overgrow_render_test")
    target_sources(overgrow_render_test PRIVATE tests/RenderTest.cpp ${OVERGROW_PLUGIN_SOURCES})
    target_include_directories(overgrow_render_test PRIVATE Source/plugin Source/sources "${OVERGROW_GENERATED_DIR}")
    target_compile_definitions(overgrow_render_test PRIVATE ${OVERGROW_JUCE_DEFINITIONS} OVERGROW_OFFLINE=1)
    target_link_libraries(overgrow_render_test
        PRIVATE
            overgrow_core
            OvergrowStarterData
            ${OVERGROW_JUCE_MODULES}
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
    add_test(NAME render_test COMMAND overgrow_render_test "${CMAKE_CURRENT_SOURCE_DIR}/Sounds" "${CMAKE_CURRENT_BINARY_DIR}")
endif()

#==============================================================================
# Runs a recording through the plugin, for demos: overgrow_render_clip in.wav out.wav [parameter=value ...]
if(OVERGROW_BUILD_TESTS)
    juce_add_console_app(overgrow_render_clip PRODUCT_NAME "overgrow_render_clip")
    target_sources(overgrow_render_clip PRIVATE tools/RenderClip.cpp ${OVERGROW_PLUGIN_SOURCES})
    target_include_directories(overgrow_render_clip PRIVATE Source/plugin Source/sources "${OVERGROW_GENERATED_DIR}")
    target_compile_definitions(overgrow_render_clip PRIVATE ${OVERGROW_JUCE_DEFINITIONS} OVERGROW_OFFLINE=1)
    target_link_libraries(overgrow_render_clip
        PRIVATE
            overgrow_core
            OvergrowStarterData
            ${OVERGROW_JUCE_MODULES}
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
endif()

#==============================================================================
# UI screenshots and paint timings (run by hand: overgrow_garden_shots <output dir>).
if(OVERGROW_BUILD_TESTS)
    juce_add_console_app(overgrow_garden_shots PRODUCT_NAME "overgrow_garden_shots")
    target_sources(overgrow_garden_shots PRIVATE tools/GardenShots.cpp ${OVERGROW_PLUGIN_SOURCES})
    target_include_directories(overgrow_garden_shots PRIVATE Source/plugin Source/sources "${OVERGROW_GENERATED_DIR}")
    target_compile_definitions(overgrow_garden_shots PRIVATE ${OVERGROW_JUCE_DEFINITIONS} OVERGROW_OFFLINE=1)
    target_link_libraries(overgrow_garden_shots
        PRIVATE
            overgrow_core
            OvergrowStarterData
            ${OVERGROW_JUCE_MODULES}
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
endif()
