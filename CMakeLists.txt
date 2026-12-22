cmake_minimum_required(VERSION 3.22)

# Universal binary (Apple Silicon + Intel) on macOS
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(AethPlugins VERSION 1.1.0 LANGUAGES C CXX)

# Windows: static C runtime, so the apps run without the Visual C++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VOXFX_COPY_PLUGINS "Copy built plugins into the system plugin folders after build" OFF)

# --- JUCE: use a local checkout if JUCE_DIR is given, otherwise download it ---
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Fonts, background and the example vocal used by both plug-ins
juce_add_binary_data(VoxData
    HEADER_NAME VoxBinary.h
    NAMESPACE VoxBinary
    SOURCES
        shared/assets/demo_vocal.flac
        aeth/assets/mist_a.jpg
        aeth/assets/fonts/InterTight-800.ttf
        aeth/assets/fonts/Inter-500.ttf
        aeth/assets/fonts/Inter-600.ttf)
set_target_properties(VoxData PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

set(VOXFX_SHARED_SOURCES
    shared/VoxText.cpp
    shared/VoxDSP.cpp
    shared/VoxProcessorBase.cpp
    shared/VoxLookAndFeel.cpp
    shared/VoxComponents.cpp
    shared/VoxEditorBase.cpp)

# Versions live in catalog/plugins.json (the same file the online catalog is made from)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/catalog/plugins.json" AETH_CATALOG_SOURCE)
string(JSON AETH_LAUNCHER_VERSION GET "${AETH_CATALOG_SOURCE}" launcher version)
string(JSON AETH_NUM_PLUGINS LENGTH "${AETH_CATALOG_SOURCE}" plugins)
math(EXPR AETH_LAST_PLUGIN "${AETH_NUM_PLUGINS} - 1")
foreach(i RANGE ${AETH_LAST_PLUGIN})
    string(JSON _id GET "${AETH_CATALOG_SOURCE}" plugins ${i} id)
    string(JSON _version GET "${AETH_CATALOG_SOURCE}" plugins ${i} version)
    set(AETH_VERSION_${_id} ${_version})
endforeach()

function(voxfx_add_plugin target product_name plugin_code)
    string(TOLOWER ${target} _id)
    if(NOT DEFINED AETH_VERSION_${_id})
        message(FATAL_ERROR "Add ${_id} to catalog/plugins.json")
    endif()
    juce_add_plugin(${target}
        VERSION ${AETH_VERSION_${_id}}
        COMPANY_NAME "Aeth"
        BUNDLE_ID "com.aeth.${target}"
        PLUGIN_MANUFACTURER_CODE Aeth
        PLUGIN_CODE ${plugin_code}
        FORMATS VST3 AU Standalone
        PRODUCT_NAME "${product_name}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx
        AU_MAIN_TYPE kAudioUnitType_Effect
        COPY_PLUGIN_AFTER_BUILD ${VOXFX_COPY_PLUGINS})

    target_sources(${target} PRIVATE ${VOXFX_SHARED_SOURCES} ${ARGN})
    target_include_directories(${target} PRIVATE shared aeth)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=1)

    target_link_libraries(${target}
        PRIVATE
            VoxData
            juce::juce_audio_utils
            juce::juce_audio_formats
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

voxfx_add_plugin(Retake "Retake" Rtke
    retake/RetakeProcessor.cpp
    retake/RetakeEditor.cpp)

voxfx_add_plugin(Inhale "Inhale" Inhl
    inhale/InhaleProcessor.cpp
    inhale/InhaleEditor.cpp)

# --- Aeth: launcher that installs / updates the plug-ins from the signed online catalog ---
option(AETH_DEV "Developer build of Aeth: allows a local test catalog via AETH_CATALOG_URL" OFF)

juce_add_binary_data(AethData
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        aeth/assets/aeth_icon.png
        aeth/assets/mist_a.jpg
        aeth/assets/mist_b.jpg
        aeth/assets/fog.png
        aeth/assets/fonts/InterTight-800.ttf
        aeth/assets/fonts/Inter-400.ttf
        aeth/assets/fonts/Inter-500.ttf
        aeth/assets/fonts/Inter-600.ttf
        aeth/assets/fonts/Inter-700.ttf)

# Developer/CI test builds talk to a plain-http catalog on 127.0.0.1; macOS App Transport
# Security must allow that. Release builds keep the default (HTTPS only).
set(AETH_PLIST_MERGE "")
if(AETH_DEV)
    set(AETH_PLIST_MERGE "<plist><dict><key>NSAppTransportSecurity</key><dict><key>NSAllowsLocalNetworking</key><true/><key>NSExceptionDomains</key><dict><key>127.0.0.1</key><dict><key>NSExceptionAllowsInsecureHTTPLoads</key><true/></dict><key>localhost</key><dict><key>NSExceptionAllowsInsecureHTTPLoads</key><true/></dict></dict></dict></dict></plist>")
endif()

juce_add_gui_app(Aeth
    PRODUCT_NAME "Aeth"
    COMPANY_NAME "Aeth"
    BUNDLE_ID "com.aeth.launcher"
    VERSION ${AETH_LAUNCHER_VERSION}
    ICON_BIG aeth/assets/aeth_icon.png
    PLIST_TO_MERGE "${AETH_PLIST_MERGE}")

target_sources(Aeth PRIVATE
    aeth/Main.cpp
    aeth/AethUI.cpp
    aeth/Catalog.cpp
    aeth/Downloads.cpp
    aeth/Installer.cpp
    aeth/Security.cpp
    aeth/AethStyle.cpp
    aeth/Artwork.cpp
    aeth/Widgets.cpp
    aeth/Splash.cpp
    aeth/WindowChrome.$<IF:$<PLATFORM_ID:Darwin>,mm,cpp>
    aeth/third_party/monocypher/monocypher.c
    aeth/third_party/monocypher/monocypher-ed25519.c)
set_source_files_properties(aeth/third_party/monocypher/monocypher.c aeth/third_party/monocypher/monocypher-ed25519.c
    PROPERTIES COMPILE_OPTIONS "$<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>")
target_include_directories(Aeth PRIVATE aeth aeth/third_party/monocypher)
target_compile_definitions(Aeth PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=$<IF:$<PLATFORM_ID:Linux>,1,0>
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Aeth,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Aeth,JUCE_VERSION>"
    AETH_LAUNCHER_VERSION="${AETH_LAUNCHER_VERSION}"
    AETH_DEV=$<BOOL:${AETH_DEV}>)
if(MSVC)
    target_compile_options(Aeth PRIVATE /utf-8)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(CURL REQUIRED)
    target_link_libraries(Aeth PRIVATE CURL::libcurl)
endif()
target_link_libraries(Aeth
    PRIVATE
        AethData
        juce::juce_gui_extra
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# --- Offline render / UI snapshot test (not part of the plugins) ---
option(VOXFX_BUILD_TESTS "Build the offline render test tool" OFF)
if(VOXFX_BUILD_TESTS)
    juce_add_console_app(VoxFXTest PRODUCT_NAME "VoxFXTest")
    target_sources(VoxFXTest PRIVATE tests/RenderTest.cpp ${VOXFX_SHARED_SOURCES}
        retake/RetakeProcessor.cpp retake/RetakeEditor.cpp
        inhale/InhaleProcessor.cpp inhale/InhaleEditor.cpp)
    target_include_directories(VoxFXTest PRIVATE shared aeth retake inhale)
    if(MSVC)
        target_compile_options(VoxFXTest PRIVATE /utf-8)
    endif()
    target_compile_definitions(VoxFXTest PRIVATE VOXFX_TESTS=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=1)
    target_link_libraries(VoxFXTest PRIVATE VoxData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
