cmake_minimum_required(VERSION 3.22)
project(KaigenPhantom VERSION 0.9.0)

# Register tests at the top level so `ctest --test-dir build` discovers the
# suites in tests/ (they are added there via include(CTest)).
enable_testing()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Preset system developer mode
option(DEVELOPER_MODE "Enable developer preset management panel" OFF)

# ── Release signing (Windows) ─────────────────────────────────────────────
# Signing is about trust, not secrecy: an Authenticode signature lets
# Windows/SmartScreen and users verify who built the binary. Two ways to
# point at a certificate:
#   PFX file:          -DKAIGEN_SIGN_CERT=C:/secrets/kaigen.pfx
#   Windows cert store: -DKAIGEN_SIGN_THUMBPRINT=<sha1 thumbprint>
# The PFX password is read from the KAIGEN_SIGN_PASSWORD environment variable
# so it never lands in CMakeCache.txt. Note that a password passed to
# signtool is visible to local process inspection while the build runs; an
# unprotected .pfx or a certificate in the Windows store is preferable on
# shared build machines.
set(KAIGEN_SIGN_CERT "" CACHE FILEPATH "Authenticode certificate (.pfx); empty = unsigned")
set(KAIGEN_SIGN_THUMBPRINT "" CACHE STRING
    "SHA1 thumbprint of a code-signing cert in the Windows store (alternative to KAIGEN_SIGN_CERT)")
set(KAIGEN_SIGN_TIMESTAMP_URL "http://timestamp.digicert.com" CACHE STRING
    "RFC 3161 timestamp server used when signing")

# With signing on, the post-build copy is disabled so an unsigned copy can
# never land in the VST3 folder; the signed bundle stays in the artefacts dir
# for the installer to pick up.
if(KAIGEN_SIGN_CERT OR KAIGEN_SIGN_THUMBPRINT)
    set(KAIGEN_COPY_PLUGIN_AFTER_BUILD FALSE)
else()
    set(KAIGEN_COPY_PLUGIN_AFTER_BUILD TRUE)
endif()

if(DEVELOPER_MODE)
    add_definitions(-DDEVELOPER_MODE=1)
else()
    add_definitions(-DDEVELOPER_MODE=0)
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
)
FetchContent_MakeAvailable(JUCE)

# Where the built plugin is copied after a successful build. Windows uses
# the per-user VST3 folder; other platforms fall back to JUCE's default.
if(WIN32)
    set(KAIGEN_VST3_COPY_DIR "$ENV{LOCALAPPDATA}/Programs/Common/VST3")
else()
    set(KAIGEN_VST3_COPY_DIR "")
endif()

juce_add_plugin(KaigenPhantom
    COMPANY_NAME              "Kaigen"
    PLUGIN_MANUFACTURER_CODE  Kgna
    PLUGIN_CODE               Kgph
    FORMATS                   VST3 Standalone
    PRODUCT_NAME              "Kaigen Phantom"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   ${KAIGEN_COPY_PLUGIN_AFTER_BUILD}
    VST3_COPY_DIR             "${KAIGEN_VST3_COPY_DIR}"
    VST3_CATEGORIES           "Fx" "Tools"
)

# Where the plugin looks for update manifests. Empty disables the in-app
# check (the Settings row then reports "not configured"). The manifest is
# plain JSON served over HTTPS; see docs/UPDATE_SYSTEM.md.
set(KAIGEN_UPDATE_MANIFEST_URL "" CACHE STRING
    "HTTPS URL of the update manifest (empty = update check disabled)")

# SHA-1 thumbprint of the certificate allowed to sign update manifests.
# Public information: the signature carries the certificate, the binary only
# pins its identity. Empty disables signature pinning.
set(KAIGEN_UPDATE_SIGNER_THUMBPRINT "7F5984F10AC041F9D435B1E2604A7404C416DCA8" CACHE STRING
    "SHA-1 thumbprint of the pinned update-signing certificate")

juce_generate_juce_header(KaigenPhantom)

if(KAIGEN_UPDATE_MANIFEST_URL)
    target_compile_definitions(KaigenPhantom PRIVATE
        KAIGEN_UPDATE_MANIFEST_URL="${KAIGEN_UPDATE_MANIFEST_URL}")
endif()
if(KAIGEN_UPDATE_SIGNER_THUMBPRINT)
    target_compile_definitions(KaigenPhantom PRIVATE
        KAIGEN_UPDATE_SIGNER_THUMBPRINT="${KAIGEN_UPDATE_SIGNER_THUMBPRINT}")
endif()

# ── Optional Authenticode signing ─────────────────────────────────────────
if(WIN32 AND (KAIGEN_SIGN_CERT OR KAIGEN_SIGN_THUMBPRINT))
    file(GLOB KAIGEN_SIGNTOOL_CANDIDATES
         "$ENV{ProgramFiles\(x86\)}/Windows Kits/10/bin/*/x64/signtool.exe")
    list(SORT KAIGEN_SIGNTOOL_CANDIDATES COMPARE NATURAL ORDER DESCENDING)
    list(LENGTH KAIGEN_SIGNTOOL_CANDIDATES KAIGEN_SIGNTOOL_COUNT)

    if(KAIGEN_SIGNTOOL_COUNT GREATER 0)
        list(GET KAIGEN_SIGNTOOL_CANDIDATES 0 KAIGEN_SIGNTOOL_EXE)
        set(KAIGEN_SIGN_ARGS sign /fd SHA256
            /d "Kaigen Phantom"
            /tr "${KAIGEN_SIGN_TIMESTAMP_URL}" /td SHA256)

        if(KAIGEN_SIGN_CERT)
            list(APPEND KAIGEN_SIGN_ARGS /f "${KAIGEN_SIGN_CERT}")
            if(DEFINED ENV{KAIGEN_SIGN_PASSWORD})
                list(APPEND KAIGEN_SIGN_ARGS /p "$ENV{KAIGEN_SIGN_PASSWORD}")
            endif()
        else()
            list(APPEND KAIGEN_SIGN_ARGS /sha1 "${KAIGEN_SIGN_THUMBPRINT}")
        endif()

        if(TARGET KaigenPhantom_VST3)
            add_custom_command(TARGET KaigenPhantom_VST3 POST_BUILD
                COMMAND "${KAIGEN_SIGNTOOL_EXE}" ${KAIGEN_SIGN_ARGS} "$<TARGET_FILE:KaigenPhantom_VST3>"
                COMMENT "Signing the Kaigen Phantom VST3 binary")
        endif()

        if(TARGET KaigenPhantom_Standalone)
            add_custom_command(TARGET KaigenPhantom_Standalone POST_BUILD
                COMMAND "${KAIGEN_SIGNTOOL_EXE}" ${KAIGEN_SIGN_ARGS} "$<TARGET_FILE:KaigenPhantom_Standalone>"
                COMMENT "Signing the Kaigen Phantom standalone")
        endif()
    else()
        message(WARNING "Signing requested but signtool.exe was not found; building unsigned")
    endif()
endif()

target_sources(KaigenPhantom PRIVATE
    Source/PluginProcessor.cpp
    Source/UI/Theme.cpp
    Source/UI/PhantomLookAndFeel.cpp
    Source/UI/NativePluginEditor.cpp
    Source/UI/widgets/PhantomKnob.cpp
    Source/UI/widgets/PhantomMiniKnob.cpp
    Source/UI/widgets/ToggleGroup.cpp
    Source/UI/widgets/WordSelector.cpp
    Source/UI/widgets/EtchedToggle.cpp
    Source/UI/widgets/ChoiceToggle.cpp
    Source/UI/widgets/EyeButton.cpp
    Source/UI/widgets/GifPlayer.cpp
    Source/UI/widgets/PackGifCache.cpp
    Source/UI/widgets/SamplerStrip.cpp
    Source/ThirdParty/stb_image_impl.cpp
    Source/UI/widgets/PitchDisplay.cpp
    Source/UI/widgets/LevelReadout.cpp
    Source/UI/widgets/RecipeSlotPills.cpp
    Source/UI/widgets/LinkButton.cpp
    Source/UI/widgets/IOMeter.cpp
    Source/UI/widgets/RecipeWheel.cpp
    Source/UI/widgets/PresetSelector.cpp
    Source/UI/widgets/PresetDropdown.cpp
    Source/UI/widgets/EngineTabsWidget.cpp
    Source/UI/widgets/ModeTogglePill.cpp
    Source/UI/widgets/HeaderButton.cpp
    Source/UI/widgets/BuildTagPill.cpp
    Source/UI/widgets/ModSlot.cpp
    Source/UI/widgets/MatrixModRow.cpp
    Source/UI/widgets/MatrixCell.cpp
    Source/UI/visualizers/Oscilloscope.cpp
    Source/UI/visualizers/Spectrum.cpp
    Source/UI/panels/RightPanel.cpp
    Source/UI/panels/LeftPanel.cpp
    Source/UI/panels/PresetBrowser.cpp
    Source/UI/panels/TopBar.cpp
    Source/UI/panels/ModulationPanel.cpp
    Source/UI/panels/MatrixView.cpp
    Source/UI/panels/SettingsOverlay.cpp
    Source/UI/panels/TutorialOverlay.cpp
    Source/UI/panels/CoverEditorOverlay.cpp
    Source/Engines/BinauralStage.cpp
    Source/Engines/BassExtractor.cpp
    Source/Engines/ZeroCrossingSynth.cpp
    Source/Engines/WaveletSynth.cpp
    Source/Engines/EnvelopeFollower.cpp
    Source/Engines/PhantomEngine.cpp
    Source/Pack/PackArchive.cpp
    Source/PresetManager.cpp
    Source/PresetMigration.cpp
    Source/MorphCrossfader.cpp
    Source/DualEngineHost.cpp
    Source/Modulation/Routing.cpp
    Source/Modulation/Macro.cpp
    Source/Modulation/ModulationEngine.cpp
    Source/DSP/SingleKnobReverb.cpp
    Source/DSP/PhantomSampler.cpp
    Source/DSP/SamplerMidiPreprocessor.cpp
    Source/Update/UpdateChecker.cpp
)

juce_add_binary_data(PhantomNativeAssets
    HEADER_NAME PhantomNativeAssets.h
    NAMESPACE   PhantomNativeAssets
    SOURCES
        Source/Assets/svg/knob_large.svg
        Source/Assets/svg/knob_medium.svg
        Source/Assets/svg/knob_small.svg
        Source/Assets/svg/knob_mini.svg
        Source/Assets/svg/link_icon.svg
        Source/Assets/fonts/SpaceGrotesk-Light.ttf
        Source/Assets/fonts/SpaceGrotesk-Regular.ttf
        Source/Assets/fonts/SpaceGrotesk-Medium.ttf
        Source/Assets/fonts/SpaceGrotesk-SemiBold.ttf
        Source/Assets/fonts/SpaceGrotesk-Bold.ttf
)

# Factory packs — drop pack folders under Source/FactoryPacks/ and they
# get embedded as binary data, appearing as read-only packs in the
# preset browser. To add a designer-authored pack: unzip the .kaipack
# into Source/FactoryPacks/<pack-name>/ and rebuild.
#
# juce_add_binary_data uses only the basename of each input file for the
# originalFilenames[] entry, so we mangle "<PackName>/<file>" into
# "<PackName>__<file>" at stage-time. PresetManager::loadFactoryPacksFromBinaryData
# splits on "__" to recover the pack name.
set(FACTORY_PACK_SRC_DIR   "${CMAKE_CURRENT_SOURCE_DIR}/Source/FactoryPacks")
set(FACTORY_PACK_STAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/factory_pack_stage")
file(MAKE_DIRECTORY "${FACTORY_PACK_STAGE_DIR}")
file(GLOB_RECURSE FACTORY_PACK_FILES
     CONFIGURE_DEPENDS
     "${FACTORY_PACK_SRC_DIR}/*")
list(FILTER FACTORY_PACK_FILES EXCLUDE REGEX "/\\.gitkeep$")
set(STAGED_FACTORY_PACK_FILES "")
foreach(src ${FACTORY_PACK_FILES})
    file(RELATIVE_PATH rel "${FACTORY_PACK_SRC_DIR}" "${src}")
    string(REGEX REPLACE "/.*" "" first_segment "${rel}")
    string(FIND "${first_segment}" "__" double_underscore_hit)
    if(NOT double_underscore_hit EQUAL -1)
        message(FATAL_ERROR
            "Factory pack folder name '${first_segment}' contains '__', which "
            "conflicts with the juce_add_binary_data staging convention. "
            "Rename the pack folder under Source/FactoryPacks/.")
    endif()
    string(REPLACE "/" "__" mangled "${rel}")
    set(staged "${FACTORY_PACK_STAGE_DIR}/${mangled}")
    configure_file("${src}" "${staged}" COPYONLY)
    list(APPEND STAGED_FACTORY_PACK_FILES "${staged}")
endforeach()
if(STAGED_FACTORY_PACK_FILES)
    juce_add_binary_data(KaigenFactoryPacks
        HEADER_NAME KaigenFactoryPacks.h
        NAMESPACE   KaigenFactoryPacks
        SOURCES     ${STAGED_FACTORY_PACK_FILES})
    target_link_libraries(KaigenPhantom PRIVATE KaigenFactoryPacks)
    target_compile_definitions(KaigenPhantom PRIVATE KAIGEN_HAS_FACTORY_PACKS=1)
else()
    target_compile_definitions(KaigenPhantom PRIVATE KAIGEN_HAS_FACTORY_PACKS=0)
endif()

target_include_directories(KaigenPhantom PRIVATE Source)

# Signalsmith Stretch — MIT-licensed pitch/time stretcher used by the
# sampler's Complex warp mode. Header-only, depends on signalsmith-linear
# which their CMakeLists fetches via FetchContent on first configure.
#
# On Apple, signalsmith defaults to the Accelerate FFT backend, which pulls
# in Carbon/CoreServices headers. Their `Component` typedef then collides
# with juce::Component under `using namespace juce` (macOS build error:
# "reference to 'Component' is ambiguous"). The portable FFT is plenty fast
# for a sampler, so opt out on Apple before the subdirectory configures it.
if(APPLE)
    set(SIGNALSMITH_USE_ACCELERATE OFF CACHE BOOL
        "signalsmith: use the Accelerate framework (disabled: clashes with JUCE on macOS)" FORCE)
endif()
add_subdirectory(third_party/signalsmith-stretch)
target_link_libraries(KaigenPhantom PRIVATE signalsmith-stretch)

target_compile_definitions(KaigenPhantom PUBLIC
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    # Enable JUCE 8's Direct2D renderer on Windows. Produces softer ClearType
    # text + smoother sub-pixel positioning. No effect on non-Windows builds.
    JUCE_DIRECT2D=1
)

target_link_libraries(KaigenPhantom
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
        juce::juce_dsp
        juce::juce_cryptography
        PhantomNativeAssets
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

add_subdirectory(tests)

# ── Developer screenshot harness (offscreen editor render) ───────────────
# Not part of the product or the test suite; enable explicitly:
#   cmake -S . -B build -DKAIGEN_BUILD_SCREENSHOT_TOOL=ON
option(KAIGEN_BUILD_SCREENSHOT_TOOL "Build the offscreen screenshot harness" OFF)
if(KAIGEN_BUILD_SCREENSHOT_TOOL)
    juce_add_console_app(KaigenScreenshot PRODUCT_NAME "Kaigen Screenshot")

    target_sources(KaigenScreenshot PRIVATE tools/screenshot/ScreenshotHarness.cpp)

    target_link_libraries(KaigenScreenshot
        PRIVATE
            KaigenPhantom
            PhantomNativeAssets
            signalsmith-stretch
            juce::juce_audio_utils
            juce::juce_gui_basics)

    target_include_directories(KaigenScreenshot PRIVATE
        Source
        ${CMAKE_BINARY_DIR}/KaigenPhantom_artefacts/JuceLibraryCode)

    target_compile_definitions(KaigenScreenshot PRIVATE
        JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
        JUCE_USE_CURL=0
        JUCE_DONT_DECLARE_PROJECTINFO=1)
endif()
