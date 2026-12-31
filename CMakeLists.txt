cmake_minimum_required(VERSION 3.22)
project(VocalPaint VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                     GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(VocalPaint COMPANY_NAME "MiEstudio" PLUGIN_MANUFACTURER_CODE Mies
    PLUGIN_CODE Vpnt FORMATS VST3 PRODUCT_NAME "VocalPaint" VST3_CATEGORIES Fx)
target_sources(VocalPaint PRIVATE Source/Plugin.cpp)
target_compile_definitions(VocalPaint PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(VocalPaint PRIVATE juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
