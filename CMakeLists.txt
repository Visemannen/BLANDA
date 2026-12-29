cmake_minimum_required(VERSION 3.22)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
project(BLANDA VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ------------------------------------------------------------------------------
# JUCE 8 FetchContent
# ------------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(juce
    URL https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.0
    URL_HASH SHA256=0ad4a460347766069ec38d580af8630ecb70d129ca37fd04a7590b4e3c71ac9e)
FetchContent_MakeAvailable(juce)

# Keep the tested JUCE 8.0.0 audio implementation. Select only Steinberg's
# MIT-licensed VST 3.8.0 SDK from the later JUCE archive for this project.
set(BLANDA_VST3_SDK "${CMAKE_CURRENT_SOURCE_DIR}/build/SDK380" CACHE PATH "VST 3.8.0 SDK directory")
if(NOT EXISTS "${BLANDA_VST3_SDK}/LICENSE.txt")
    FetchContent_Declare(blanda_sdk
        URL https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.11
        URL_HASH SHA256=18ee093f18fceee3904edba46d6b3b71efff07ecd95bf6e7ed06d0367f3b588c
        SOURCE_SUBDIR modules/juce_audio_processors_headless/format_types/VST3_SDK)
    FetchContent_MakeAvailable(blanda_sdk)
    set(BLANDA_VST3_SDK "${blanda_sdk_SOURCE_DIR}/modules/juce_audio_processors_headless/format_types/VST3_SDK")
endif()
file(READ "${BLANDA_VST3_SDK}/LICENSE.txt" blanda_sdk_license)
file(READ "${BLANDA_VST3_SDK}/pluginterfaces/vst/vsttypes.h" blanda_sdk_header)
if(NOT blanda_sdk_license MATCHES "MIT License" OR NOT blanda_sdk_header MATCHES "VST 3[.]8[.]0")
    message(FATAL_ERROR "BLANDA requires the verified MIT-licensed VST 3.8.0 SDK")
endif()
juce_set_vst3_sdk_path("${BLANDA_VST3_SDK}")

# ------------------------------------------------------------------------------
# Plugin Configuration
# ------------------------------------------------------------------------------

juce_add_plugin(BLANDA
    PRODUCT_NAME "BLANDA"
    COMPANY_NAME "Wiseman"
    BUNDLE_ID com.wiseman.blanda11
    PLUGIN_CODE Bl11
    PLUGIN_ID Bl11
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
)

# Disable VST2 legacy flags to avoid missing header errors
target_compile_definitions(BLANDA PRIVATE
    JUCE_VST2_CAN_REPLACE_VST3=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# ------------------------------------------------------------------------------
# Source Files
# ------------------------------------------------------------------------------
target_sources(BLANDA PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Landscape.h
    Source/DSP/DisplayFeed.h
    
    Source/DSP/Recipe.h
    Source/DSP/Engines/AttackEngine.h
    Source/DSP/Director.h
    Source/DSP/EngineBase.h
    Source/DSP/Engines/SubtractiveEngine.h
    Source/DSP/Engines/FMEngine.h
    Source/DSP/Engines/NoiseTextureEngine.h
    Source/DSP/Engines/WavetableEngine.h
    Source/DSP/Effects/Delay.h
    Source/DSP/Effects/Reverb.h
    Source/DSP/Effects/Chorus.h
    Source/DSP/Effects/Phaser.h
    Source/DSP/Effects/Saturation.h
)

target_include_directories(BLANDA PRIVATE Source)
target_include_directories(BLANDA PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/juce_binarydata_UI_Bundle/JuceLibraryCode")

target_link_libraries(BLANDA PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_extra
    juce::juce_gui_basics
    juce::juce_graphics
    juce::juce_events
    juce::juce_core
    juce::juce_dsp
)

# ------------------------------------------------------------------------------
# The built UI is included. Rebuild it with npm after editing UI code.
# ------------------------------------------------------------------------------
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ui/dist/index.html")
    message(FATAL_ERROR "Build ui first with npm run build")
endif()

file(GLOB_RECURSE UI_FILES CONFIGURE_DEPENDS
    RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
    "ui/dist/*"
)

file(GLOB NOTICE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Notices/*")
list(APPEND NOTICE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${NOTICE_FILES})
set(NOTICE_TEXT "")
foreach(NOTICE_FILE IN LISTS NOTICE_FILES)
    get_filename_component(NOTICE_NAME "${NOTICE_FILE}" NAME)
    file(READ "${NOTICE_FILE}" CONTENTS)
    string(APPEND NOTICE_TEXT "=== ${NOTICE_NAME} ===\n\n${CONTENTS}\n\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/BLANDAnotices.txt" CONTENT "@NOTICE_TEXT@" @ONLY)

juce_add_binary_data(UI_Bundle SOURCES
    ${UI_FILES}
    "${CMAKE_CURRENT_BINARY_DIR}/BLANDAnotices.txt"
)

target_link_libraries(BLANDA PRIVATE UI_Bundle)

# Resolve only the source headers. JUCE's NEEDS_WEBVIEW2 switch would also
# link the NuGet loader binary. Supply the factory from our own source instead.
if(WIN32)
    set(BLANDA_WEBVIEW_HEADERS "" CACHE PATH "Directory containing WebView2.h and WebView2EnvironmentOptions.h")
    if(NOT BLANDA_WEBVIEW_HEADERS)
        set(pkg "Microsoft.Web.WebView2.1.0.3485.44/build/native/include")
        find_path(blanda_web_include WebView2.h PATHS
            "${JUCE_WEBVIEW2_PACKAGE_LOCATION}/${pkg}"
            "$ENV{LOCALAPPDATA}/PackageManagement/NuGet/Packages/${pkg}"
            NO_DEFAULT_PATH REQUIRED)
        set(BLANDA_WEBVIEW_HEADERS "${blanda_web_include}")
    endif()
    if(NOT EXISTS "${BLANDA_WEBVIEW_HEADERS}/WebView2EnvironmentOptions.h")
        message(FATAL_ERROR "Missing WebView2 SDK headers. See BUILD.md.")
    endif()
    target_sources(BLANDA PRIVATE Source/WebViewLoader.cpp)
    target_include_directories(BLANDA PRIVATE "${BLANDA_WEBVIEW_HEADERS}")
    target_compile_definitions(BLANDA PRIVATE JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
endif()

if(WIN32)
    # JUCE 8.0.0 hardcodes its older SDK path in its offline helper. Build
    # a small manifest writer against the same SDK as the plug-in instead.
    set_property(TARGET juce_vst3_helper PROPERTY CXX_STANDARD 17)
    set(impl "${BLANDA_VST3_SDK}/public.sdk/source")
    set_property(TARGET juce_vst3_helper PROPERTY INCLUDE_DIRECTORIES "${BLANDA_VST3_SDK}")
    set_property(TARGET juce_vst3_helper PROPERTY SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/Tests/manifest.cpp"
        "${BLANDA_VST3_SDK}/pluginterfaces/base/coreiids.cpp" "${BLANDA_VST3_SDK}/pluginterfaces/base/funknown.cpp"
        "${impl}/common/commonstringconvert.cpp" "${impl}/common/memorystream.cpp"
        "${impl}/common/readfile.cpp" "${impl}/vst/hosting/module.cpp"
        "${impl}/vst/hosting/module_win32.cpp" "${impl}/vst/moduleinfo/moduleinfocreator.cpp"
        "${impl}/vst/moduleinfo/moduleinfoparser.cpp" "${impl}/vst/utility/stringconvert.cpp"
        "${impl}/vst/vstinitiids.cpp")
    target_compile_definitions(juce_vst3_helper PRIVATE NOMINMAX)
    target_sources(BLANDA_VST3 PRIVATE "${impl}/common/commonstringconvert.cpp")
    # Regenerate rc data after reconfiguration even with an older JUCE cache.
    set(info_dir "${CMAKE_CURRENT_BINARY_DIR}/BLANDA_artefacts/JuceLibraryCode")
    add_custom_target(BlandaVersionResource
        COMMAND juce::juceaide rcfile "${info_dir}/Info.txt" "${info_dir}/BLANDA_resources.rc"
        VERBATIM)
    add_dependencies(BLANDA_rc_lib BlandaVersionResource)
endif()
include(ExactSeeds.cmake)
include(CTest)
if(BUILD_TESTING)
    add_executable(FilterProbe EXCLUDE_FROM_ALL Tests/oversampling_probe.cpp)
    target_link_libraries(FilterProbe PRIVATE BLANDA)
    target_compile_definitions(FilterProbe PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_include_directories(FilterProbe PRIVATE "${juce_SOURCE_DIR}/modules")
    add_executable(EffectsAudit EXCLUDE_FROM_ALL Tests/effects_audit.cpp)
    target_link_libraries(EffectsAudit PRIVATE BLANDA)
    target_compile_definitions(EffectsAudit PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_include_directories(EffectsAudit PRIVATE Source "${juce_SOURCE_DIR}/modules")
    add_executable(SelectionSurvey Tests/selection.cpp)
    target_link_libraries(SelectionSurvey PRIVATE BLANDA)
    target_compile_definitions(SelectionSurvey PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_include_directories(SelectionSurvey PRIVATE Source "${juce_SOURCE_DIR}/modules")
    add_executable(BlandaChecks Tests/checks.cpp)
    target_link_libraries(BlandaChecks PRIVATE BLANDA)
    target_compile_definitions(BlandaChecks PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_include_directories(BlandaChecks PRIVATE Source "${juce_SOURCE_DIR}/modules")
    add_test(NAME BlandaChecks COMMAND BlandaChecks)
endif()

if(BUILD_TESTING AND WIN32)
    add_executable(DisplayBench EXCLUDE_FROM_ALL Tests/display_bench.cpp)
    target_link_libraries(DisplayBench PRIVATE BLANDA)
    target_compile_definitions(DisplayBench PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_include_directories(DisplayBench PRIVATE Source "${juce_SOURCE_DIR}/modules")
    add_executable(CheckVST3 Tests/vst3.cpp)
    target_include_directories(CheckVST3 PRIVATE "${BLANDA_VST3_SDK}")
    add_dependencies(CheckVST3 BLANDA_VST3)
    add_test(NAME CheckVST3 COMMAND CheckVST3 "$<TARGET_FILE:BLANDA_VST3>")
endif()
