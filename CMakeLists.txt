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
        GIT_TAG 8.0.18-security      # from 8.0.11 on the VST3 SDK inside is under the MIT licence
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
    # JUCE has no way to pass options to the browser inside the window. The friend's window in Invite needs one: browsers hold a
    # moving picture back to make it look smooth, up to a tenth of a second; this one is to show every picture at once.
    set(_view "${juce_SOURCE_DIR}/modules/juce_gui_extra/native/juce_WebBrowserComponent_windows.cpp")
    set(_make "auto webViewOptions = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();")
    set(_flag "webViewOptions->put_AdditionalBrowserArguments (L\"--force-fieldtrials=WebRTC-ForcePlayoutDelay/min_ms:0,max_ms:0/\");")
    file(READ "${_view}" _code)
    if(NOT _code MATCHES "ForcePlayoutDelay")
        string(FIND "${_code}" "${_make}" _found)
        if(_found EQUAL -1)
            message(FATAL_ERROR "JUCE creates the web view in another way now: look at the option for Invite")
        endif()
        string(REPLACE "${_make}" "${_make}\n        ${_flag}" _code "${_code}")
        file(WRITE "${_view}" "${_code}")
    endif()
endif()

# Windows: the package Microsoft.Web.WebView2 for the web view in Invite (see .github/workflows/build.yml)
if(DEFINED ENV{JUCE_WEBVIEW2_PACKAGE_LOCATION} AND NOT JUCE_WEBVIEW2_PACKAGE_LOCATION)   # JUCE itself defines it as empty
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "$ENV{JUCE_WEBVIEW2_PACKAGE_LOCATION}")
endif()

# --- Opus decoder: YouTube's audio format (Intake) ---
include(FetchContent)
set(OPUS_DISABLE_INTRINSICS ON CACHE BOOL "" FORCE)      # one source set for arm64 + x86_64
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_STATIC_RUNTIME ON CACHE BOOL "" FORCE)
FetchContent_Declare(opus
    URL https://github.com/xiph/opus/archive/refs/tags/v1.5.2.tar.gz
    URL_HASH SHA256=9480e329e989f70d69886ded470c7f8cfe6c0667cc4196d4837ac9e668fb7404)
FetchContent_MakeAvailable(opus)
set_target_properties(opus PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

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

set(AETH_SECURITY_SOURCES
    aeth/Security.cpp
    aeth/third_party/monocypher/monocypher.c
    aeth/third_party/monocypher/monocypher-ed25519.c)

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

set_source_files_properties(aeth/third_party/monocypher/monocypher.c aeth/third_party/monocypher/monocypher-ed25519.c
    PROPERTIES COMPILE_OPTIONS "$<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>")

function(voxfx_add_plugin target product_name plugin_code)
    string(TOLOWER ${target} _id)
    if(NOT DEFINED AETH_VERSION_${_id})
        message(FATAL_ERROR "Add ${_id} to catalog/plugins.json")
    endif()
    # Linux builds are for tests only and do without the web view
    if(AETH_NEEDS_WEB AND (WIN32 OR APPLE))
        set(_web TRUE)
    else()
        set(_web FALSE)
    endif()
    # an instrument gets notes from the DAW and sits in the channel rack
    if(AETH_IS_INSTRUMENT)
        set(_synth TRUE)
        set(_kind Instrument Tools)
        set(_au kAudioUnitType_MusicDevice)
    else()
        set(_synth FALSE)
        set(_kind Fx)
        set(_au kAudioUnitType_Effect)
    endif()
    juce_add_plugin(${target}
        VERSION ${AETH_VERSION_${_id}}
        COMPANY_NAME "Aeth"
        BUNDLE_ID "com.aeth.${target}"
        PLUGIN_MANUFACTURER_CODE Aeth
        PLUGIN_CODE ${plugin_code}
        FORMATS VST3 AU Standalone
        PRODUCT_NAME "${product_name}"
        IS_SYNTH ${_synth}
        NEEDS_MIDI_INPUT ${_synth}
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES ${_kind}
        AU_MAIN_TYPE ${_au}
        NEEDS_WEB_BROWSER ${_web}
        NEEDS_WEBVIEW2 ${_web}
        COPY_PLUGIN_AFTER_BUILD ${VOXFX_COPY_PLUGINS})

    target_sources(${target} PRIVATE ${VOXFX_SHARED_SOURCES} ${ARGN})
    target_include_directories(${target} PRIVATE shared aeth)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=$<BOOL:${_web}>
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=$<BOOL:${_web}>
        JUCE_USE_CURL=$<IF:$<BOOL:${AETH_NEEDS_HTTPS}>,1,0>
        JUCE_USE_MP3AUDIOFORMAT=$<IF:$<BOOL:${AETH_READS_MP3}>,1,0>
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=1)

    target_link_libraries(${target}
        PRIVATE
            ${AETH_EXTRA_LIBS}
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

# Intake downloads: on Linux JUCE needs curl for https, Windows and macOS have it built in
set(INTAKE_SOURCES
    intake/BeatAnalysis.cpp
    intake/BeatDownloader.cpp
    intake/WebmOpus.cpp
    intake/IntakeProcessor.cpp
    intake/IntakeEditor.cpp
    ${AETH_SECURITY_SOURCES})
set(INTAKE_LIBS opus juce::juce_cryptography)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(CURL REQUIRED)
    list(APPEND INTAKE_LIBS CURL::libcurl)
    set(AETH_NEEDS_HTTPS ON)
endif()
set(AETH_EXTRA_LIBS ${INTAKE_LIBS})
set(AETH_READS_MP3 ON)
voxfx_add_plugin(Intake "Intake" Intk ${INTAKE_SOURCES})
target_include_directories(Intake PRIVATE intake aeth/third_party/monocypher)
unset(AETH_EXTRA_LIBS)
unset(AETH_NEEDS_HTTPS)
unset(AETH_READS_MP3)

# Invite: its pages travel inside the plug-in; link.js is shared with the friend's page on the site
juce_add_binary_data(InviteData
    HEADER_NAME InvitePages.h
    NAMESPACE InvitePages
    SOURCES invite/web/host.html invite/web/feed.js invite/web/worklet.js site/invite/link.js site/invite/player.js site/invite/index.html)
set_target_properties(InviteData PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
set(INVITE_SOURCES
    invite/LocalServer.cpp
    invite/RemoteHands.cpp
    invite/Desk.cpp
    invite/HandsPanel.cpp
    invite/InviteProcessor.cpp
    invite/WatchView.cpp
    invite/InviteEditor.cpp)
set(AETH_EXTRA_LIBS InviteData)
set(AETH_NEEDS_WEB 1)              # the friend's window inside the plug-in
voxfx_add_plugin(Invite "Invite" Invt ${INVITE_SOURCES})
target_include_directories(Invite PRIVATE invite)
unset(AETH_NEEDS_WEB)
unset(AETH_EXTRA_LIBS)

# Insong: melodies from nothing, chords, a bass, a second melody and drums
set(INSONG_SOURCES
    insong/Music.cpp
    insong/Ideas.cpp
    insong/Drums.cpp
    insong/MidiFiles.cpp
    insong/Synth.cpp
    insong/InsongProcessor.cpp
    insong/InsongEditor.cpp)
set(AETH_IS_INSTRUMENT ON)
voxfx_add_plugin(Insong "Insong" Insg ${INSONG_SOURCES})
target_include_directories(Insong PRIVATE insong)
unset(AETH_IS_INSTRUMENT)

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

    if(WIN32 OR APPLE)
        set(_web TRUE)
    else()
        set(_web FALSE)
    endif()
    juce_add_console_app(InviteTest PRODUCT_NAME "InviteTest" NEEDS_WEB_BROWSER ${_web} NEEDS_WEBVIEW2 ${_web})
    target_sources(InviteTest PRIVATE tests/InviteTest.cpp ${INVITE_SOURCES} ${VOXFX_SHARED_SOURCES})
    target_include_directories(InviteTest PRIVATE invite shared aeth)
    if(MSVC)
        target_compile_options(InviteTest PRIVATE /utf-8)
    endif()
    if(WIN32 OR APPLE)
        target_compile_definitions(InviteTest PRIVATE JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
        target_link_libraries(InviteTest PRIVATE juce::juce_gui_extra)
    else()
        target_compile_definitions(InviteTest PRIVATE JUCE_WEB_BROWSER=0)
    endif()
    target_compile_definitions(InviteTest PRIVATE VOXFX_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_CURL=0)
    target_link_libraries(InviteTest PRIVATE InviteData VoxData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)

    # beat analysis on the command line, see tests/beat_check.py
    juce_add_console_app(BeatCli PRODUCT_NAME "BeatCli")
    target_sources(BeatCli PRIVATE tests/BeatCli.cpp intake/BeatAnalysis.cpp)
    target_include_directories(BeatCli PRIVATE intake)
    target_compile_definitions(BeatCli PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(BeatCli PRIVATE juce::juce_audio_formats juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

    juce_add_console_app(IntakeTest PRODUCT_NAME "IntakeTest")
    target_sources(IntakeTest PRIVATE tests/IntakeTest.cpp ${INTAKE_SOURCES} ${VOXFX_SHARED_SOURCES})
    target_include_directories(IntakeTest PRIVATE intake shared aeth aeth/third_party/monocypher)
    if(MSVC)
        target_compile_options(IntakeTest PRIVATE /utf-8)
    endif()
    target_compile_definitions(IntakeTest PRIVATE VOXFX_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_CURL=$<IF:$<PLATFORM_ID:Linux>,1,0>)
    target_link_libraries(IntakeTest PRIVATE ${INTAKE_LIBS} VoxData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)

    # the musical part of Insong
    juce_add_console_app(InsongTest PRODUCT_NAME "InsongTest")
    target_sources(InsongTest PRIVATE tests/InsongTest.cpp insong/Music.cpp insong/Ideas.cpp insong/Drums.cpp)
    target_include_directories(InsongTest PRIVATE insong)
    target_compile_definitions(InsongTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(InsongTest PRIVATE juce::juce_audio_basics PUBLIC juce::juce_recommended_config_flags)

    # the whole plug-in: recording, playing, files, the window
    juce_add_console_app(InsongWindowTest PRODUCT_NAME "InsongWindowTest")
    target_sources(InsongWindowTest PRIVATE tests/InsongWindowTest.cpp ${INSONG_SOURCES} ${VOXFX_SHARED_SOURCES})
    target_include_directories(InsongWindowTest PRIVATE insong shared aeth)
    if(MSVC)
        target_compile_options(InsongTest PRIVATE /utf-8)
        target_compile_options(InsongWindowTest PRIVATE /utf-8)
    endif()
    target_compile_definitions(InsongWindowTest PRIVATE VOXFX_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(InsongWindowTest PRIVATE VoxData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
