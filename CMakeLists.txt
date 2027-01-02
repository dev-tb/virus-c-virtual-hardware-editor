cmake_minimum_required(VERSION 3.22)
project(VirusCEditor VERSION 0.2.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/MP /utf-8)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/JUCE/CMakeLists.txt")
    add_subdirectory(libs/JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(VirusCEditor
    PRODUCT_NAME "Virus C - Virtual Hardware Editor"
    COMPANY_NAME "Virtual Hardware Editor"
    BUNDLE_ID com.virtualhardwareeditor.virusc
    # These two codes identify the plugin in saved DAW projects: never change them
    PLUGIN_MANUFACTURER_CODE Vr27
    PLUGIN_CODE Vrsc
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    VST3_CATEGORIES Instrument Synth External
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(VirusCEditorAssets SOURCES
    Resources/Inter-Regular.ttf Resources/Inter-Medium.ttf
    Resources/Inter-SemiBold.ttf Resources/Inter-Bold.ttf
    Resources/access-emblem.png)

set(VCE_SOURCES
    Source/Params.cpp Source/Sysex.cpp Source/MidiEngine.cpp Source/PatchLibrary.cpp
    Source/Processor.cpp Source/Modulation.cpp Source/Motion.cpp
    Source/Theme.cpp Source/Controls.cpp Source/Pages.cpp Source/ThemePage.cpp Source/ModDrag.cpp Source/Editor.cpp)

set(VCE_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 VCE_VERSION="${PROJECT_VERSION}")
set(VCE_LIBS VirusCEditorAssets juce::juce_audio_utils juce::juce_audio_devices juce::juce_audio_processors)

target_sources(VirusCEditor PRIVATE ${VCE_SOURCES})
target_compile_definitions(VirusCEditor PUBLIC ${VCE_DEFS})
target_link_libraries(VirusCEditor PRIVATE ${VCE_LIBS}
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Protocol tests + UI screenshots (VirusCEditorTests <output folder>)
juce_add_console_app(VirusCEditorTests PRODUCT_NAME "VirusCEditorTests")
target_sources(VirusCEditorTests PRIVATE Tests/Main.cpp ${VCE_SOURCES})
target_include_directories(VirusCEditorTests PRIVATE Source)
target_compile_definitions(VirusCEditorTests PRIVATE ${VCE_DEFS})
target_link_libraries(VirusCEditorTests PRIVATE ${VCE_LIBS} juce::juce_recommended_config_flags)
