cmake_minimum_required(VERSION 3.22)

# Universal binary (Apple Silicon + Intel) on macOS
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(VoxFX VERSION 1.0.0 LANGUAGES C CXX)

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

set(VOXFX_SHARED_SOURCES
    shared/VoxDSP.cpp
    shared/VoxProcessorBase.cpp
    shared/VoxLookAndFeel.cpp
    shared/VoxComponents.cpp
    shared/VoxEditorBase.cpp)

function(voxfx_add_plugin target product_name plugin_code)
    juce_add_plugin(${target}
        COMPANY_NAME "VoxFX"
        BUNDLE_ID "com.voxfx.${target}"
        PLUGIN_MANUFACTURER_CODE Vxfx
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
    target_include_directories(${target} PRIVATE shared)

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=1)

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
            juce::juce_audio_formats
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

voxfx_add_plugin(VoxStutter "VoxStutter" Vstt
    stutter/StutterProcessor.cpp
    stutter/StutterEditor.cpp)

voxfx_add_plugin(VoxRiser "VoxRiser" Vrsr
    riser/RiserProcessor.cpp
    riser/RiserEditor.cpp)

# --- Aeth: launcher app that installs / updates the plug-ins ---
juce_add_binary_data(AethData
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        aeth/assets/aeth_icon.png
        aeth/assets/voxstutter_thumb.jpg
        aeth/assets/voxriser_thumb.jpg)

juce_add_gui_app(Aeth
    PRODUCT_NAME "Aeth"
    COMPANY_NAME "Aeth"
    BUNDLE_ID "com.aeth.launcher"
    VERSION ${PROJECT_VERSION}
    ICON_BIG aeth/assets/aeth_icon.png)

target_sources(Aeth PRIVATE
    aeth/Main.cpp
    aeth/PluginManager.cpp
    aeth/AethUI.cpp
    shared/VoxLookAndFeel.cpp)
target_include_directories(Aeth PRIVATE shared aeth)
target_compile_definitions(Aeth PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Aeth,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Aeth,JUCE_VERSION>"
    AETH_PLUGIN_VERSION="${PROJECT_VERSION}")
if(MSVC)
    target_compile_options(Aeth PRIVATE /utf-8)
endif()
target_link_libraries(Aeth
    PRIVATE
        AethData
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# --- Offline render / UI snapshot test (not part of the plugins) ---
option(VOXFX_BUILD_TESTS "Build the offline render test tool" OFF)
if(VOXFX_BUILD_TESTS)
    juce_add_console_app(VoxFXTest PRODUCT_NAME "VoxFXTest")
    target_sources(VoxFXTest PRIVATE tests/RenderTest.cpp ${VOXFX_SHARED_SOURCES}
        stutter/StutterProcessor.cpp stutter/StutterEditor.cpp
        riser/RiserProcessor.cpp riser/RiserEditor.cpp)
    target_include_directories(VoxFXTest PRIVATE shared stutter riser)
    target_compile_definitions(VoxFXTest PRIVATE VOXFX_TESTS=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=1)
    target_link_libraries(VoxFXTest PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
