cmake_minimum_required(VERSION 3.22)
project(Detec VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if JUCE_PATH is set, otherwise download it once.
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# fonts (SIL Open Font License, see assets/OFL-*.txt)
juce_add_binary_data(DetecAssets SOURCES assets/Jost.ttf assets/VT323.ttf)

set(DETEC_SOURCES
    src/core/Module.cpp
    src/core/Modules.cpp
    src/core/AirwindowsModules.cpp
    src/core/ModEngine.cpp
    src/core/SlotParams.cpp
    src/core/DetecFx.cpp
    src/core/MixTools.cpp
    src/ui/Look.cpp
    src/ui/Views.cpp
    src/ui/DriveParts.cpp
    src/ui/ModUI.cpp
    src/plugins/Plugins.cpp
    src/plugins/Editors.cpp
    src/plugins/Patch.cpp
    src/plugins/PatchEditor.cpp)

function(detec_plugin target product code rack)
    juce_add_plugin(${target}
        COMPANY_NAME "Detec"
        PLUGIN_MANUFACTURER_CODE Dtec
        PLUGIN_CODE ${code}
        FORMATS VST3 Standalone
        PRODUCT_NAME "${product}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(${target} PRIVATE ${DETEC_SOURCES})
    target_compile_definitions(${target} PUBLIC
        DETEC_PLUGIN=${rack}
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${target}
        PRIVATE DetecAssets juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endfunction()

detec_plugin(DetecDrive "Detec Drive" DtDr 0)
detec_plugin(DetecRack  "Detec Rack"  DtRk 1)
detec_plugin(DetecPatch "Detec Patch" DtPt 2)

if(DETEC_TESTS)
    juce_add_console_app(DetecSmoke)
    target_sources(DetecSmoke PRIVATE tests/Smoke.cpp ${DETEC_SOURCES})
    target_compile_definitions(DetecSmoke PRIVATE DETEC_PLUGIN=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Build_Standalone=0)
    target_link_libraries(DetecSmoke PRIVATE DetecAssets juce::juce_audio_utils juce::juce_dsp)
endif()
if(DETEC_TESTS)
    juce_add_console_app(DetecRender)
    target_sources(DetecRender PRIVATE tests/Render.cpp ${DETEC_SOURCES})
    target_compile_definitions(DetecRender PRIVATE DETEC_PLUGIN=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Build_Standalone=0)
    target_link_libraries(DetecRender PRIVATE DetecAssets juce::juce_audio_utils juce::juce_dsp)
endif()
