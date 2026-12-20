cmake_minimum_required(VERSION 3.22)

project(PickupSwap VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

add_subdirectory(libs/JUCE)

# ---------------------------------------------------------------- plugin ----
juce_add_plugin(PickupSwap
    COMPANY_NAME "PickupSwap"
    BUNDLE_ID com.pickupswap.pickupswap
    PLUGIN_MANUFACTURER_CODE Pksw
    PLUGIN_CODE Pswp
    PRODUCT_NAME "Pickup Swap"
    FORMATS AU Standalone
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    # Installs the AU into ~/Library/Audio/Plug-Ins/Components after each build.
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(PickupSwap PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PickupArt.cpp)

target_include_directories(PickupSwap PRIVATE Source)

target_compile_definitions(PickupSwap PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PickupSwap
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ----------------------------------------------------------------- tests ----
# The DSP is plain C++ (no JUCE), so the tests build fast and stand alone.
enable_testing()
add_executable(PickupSwapTests tests/DspTests.cpp)
target_include_directories(PickupSwapTests PRIVATE Source)
add_test(NAME PickupSwapDsp COMMAND PickupSwapTests)

# -------------------------------------------------------------- blend test ----
# Not built by default: offline experiment on simulating two blended pickups.
#   cmake --build build --config Release --target BlendTest
add_executable(BlendTest EXCLUDE_FROM_ALL tools/BlendTest.cpp)
target_include_directories(BlendTest PRIVATE Source)

# ------------------------------------------------------------ GUI snapshot ----
# Not built by default: renders the plugin window to PNGs for checking the GUI.
#   cmake --build build --config Release --target GuiSnapshot
juce_add_console_app(GuiSnapshot)
set_target_properties(GuiSnapshot PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(GuiSnapshot PRIVATE tools/GuiSnapshot.cpp)
target_include_directories(GuiSnapshot PRIVATE $<TARGET_PROPERTY:PickupSwap,INCLUDE_DIRECTORIES>)
target_compile_definitions(GuiSnapshot PRIVATE $<TARGET_PROPERTY:PickupSwap,COMPILE_DEFINITIONS>)
target_link_libraries(GuiSnapshot PRIVATE PickupSwap)
