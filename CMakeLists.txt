cmake_minimum_required(VERSION 3.22)
project(SukisFX VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SukisFX
    PRODUCT_NAME "Sukis FX"
    COMPANY_NAME "Suki"
    PLUGIN_MANUFACTURER_CODE Suki
    PLUGIN_CODE Sfx1
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Fx
    MICROPHONE_PERMISSION_ENABLED TRUE)
target_sources(SukisFX PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(SukisFX PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SukisFX PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

enable_testing()
add_executable(EngineTests Tests/EngineTests.cpp)
add_test(NAME engine COMMAND EngineTests)
