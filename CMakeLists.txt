cmake_minimum_required(VERSION 3.22)

project(PickupSwap VERSION 0.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
# Windows: build the C++ runtime in, so nobody has to install Microsoft's redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_subdirectory(libs/JUCE)

# ---------------------------------------------------------------- plugin ----
if(APPLE)
    set(PLUGIN_FORMATS AU Standalone)
    # Installs the AU into ~/Library/Audio/Plug-Ins/Components after each build.
    set(INSTALL_PLUGIN TRUE)
else()
    set(PLUGIN_FORMATS VST3 Standalone)
    # The VST3 folder on Windows needs admin rights, so copy the plugin there by hand.
    set(INSTALL_PLUGIN FALSE)
endif()

juce_add_plugin(PickupSwap
    COMPANY_NAME "Jonah Audio"
    BUNDLE_ID com.pickupswap.pickupswap
    PLUGIN_MANUFACTURER_CODE Pksw
    PLUGIN_CODE Pswp
    PRODUCT_NAME "Pickup Swap"
    FORMATS ${PLUGIN_FORMATS}
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${INSTALL_PLUGIN})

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
foreach(group tables identity response stability-44100 stability-48000 stability-96000 position second body tbx automation)
    add_test(NAME ${group} COMMAND PickupSwapTests ${group})
endforeach()

# -------------------------------------------------------------- blend test ----
# Not built by default: offline experiment on simulating two blended pickups.
#   cmake --build build --config Release --target BlendTest
add_executable(BlendTest EXCLUDE_FROM_ALL tools/BlendTest.cpp)
target_include_directories(BlendTest PRIVATE Source)

# --------------------------------------------------------------- body test ----
# Not built by default: runs a recording through every body, for tuning them by ear.
#   cmake --build build --config Release --target BodyTest
add_executable(BodyTest EXCLUDE_FROM_ALL tools/BodyTest.cpp)
target_include_directories(BodyTest PRIVATE Source)

# ------------------------------------------------------------ GUI snapshot ----
# Not built by default: renders the plugin window to PNGs for checking the GUI.
#   cmake --build build --config Release --target GuiSnapshot
juce_add_console_app(GuiSnapshot)
set_target_properties(GuiSnapshot PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(GuiSnapshot PRIVATE tools/GuiSnapshot.cpp)
target_include_directories(GuiSnapshot PRIVATE $<TARGET_PROPERTY:PickupSwap,INCLUDE_DIRECTORIES>)
target_compile_definitions(GuiSnapshot PRIVATE $<TARGET_PROPERTY:PickupSwap,COMPILE_DEFINITIONS>)
target_link_libraries(GuiSnapshot PRIVATE PickupSwap)
