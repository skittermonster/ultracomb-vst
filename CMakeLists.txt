cmake_minimum_required(VERSION 3.22)
project(UltraComb VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment target")
endif()

# Reuse locally cached JUCE 8 if available, otherwise fetch automatically
set(CACHED_JUCE_PATH "/Users/ethanlum/.gemini/antigravity-ide/scratch/fan-vst/juce_plugin/build/_deps/juce-src")

if (EXISTS "${CACHED_JUCE_PATH}/CMakeLists.txt")
    message(STATUS "Using locally cached JUCE from: ${CACHED_JUCE_PATH}")
    add_subdirectory("${CACHED_JUCE_PATH}" juce_build EXCLUDE_FROM_ALL)
else()
    message(STATUS "Fetching JUCE 8.0.4 via FetchContent...")
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(UltraComb
    COMPANY_NAME "UltraComb Audio"
    BUNDLE_ID "com.ultracomb.audio.ultracomb"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Ucmb
    PLUGIN_CODE Ucmb
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "UltraComb"
)

set(DSP_AND_CORE_SOURCES
    Source/Parameters/ParamIDs.h
    Source/Parameters/ModulationMatrix.h
    Source/Parameters/ModulationMatrix.cpp
    Source/Parameters/PresetManager.h
    Source/Parameters/PresetManager.cpp
    Source/DSP/HilbertTransform.h
    Source/DSP/FastSVF.h
    Source/DSP/FractionalDelay.h
    Source/DSP/LinkwitzRiley.h
    Source/DSP/LFOEngine.h
    Source/DSP/LFOEngine.cpp
    Source/DSP/UltraCombEngine.h
    Source/DSP/UltraCombEngine.cpp
    Source/DSP/FxRack.h
    Source/DSP/FxRack.cpp
    Source/DSP/SpectrogramAnalyzer.h
)

set(UI_SOURCES
    Source/UI/UltraLookAndFeel.h
    Source/UI/UltraLookAndFeel.cpp
    Source/UI/ModWidgets.h
    Source/UI/ModWidgets.cpp
    Source/UI/HeaderPanel.h
    Source/UI/HeaderPanel.cpp
    Source/UI/VisualizerPanel.h
    Source/UI/VisualizerPanel.cpp
    Source/UI/MainControlsPanel.h
    Source/UI/MainControlsPanel.cpp
    Source/UI/LFOPanel.h
    Source/UI/LFOPanel.cpp
    Source/UI/FxRackPanel.h
    Source/UI/FxRackPanel.cpp
    Source/UI/PresetsPanel.h
    Source/UI/PresetsPanel.cpp
    Source/UI/SettingsOverlay.h
    Source/UI/SettingsOverlay.cpp
    Source/UI/AboutOverlay.h
)

target_sources(UltraComb PRIVATE
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    ${DSP_AND_CORE_SOURCES}
    ${UI_SOURCES}
)

target_include_directories(UltraComb PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_definitions(UltraComb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_SILENCE_GLOBAL_VARS_WARNING=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(UltraComb PRIVATE
        $<$<CONFIG:Release>:-O3 -ffast-math -fno-finite-math-only>
        -Wall -Wextra -Wno-unused-parameter -Wno-sign-conversion
    )
endif()

target_link_libraries(UltraComb PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# Comprehensive C++ DSP & headless verification suite
add_executable(test_ultracomb
    Source/Tests/test_ultracomb.cpp
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    ${DSP_AND_CORE_SOURCES}
    ${UI_SOURCES}
)

target_include_directories(test_ultracomb PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_definitions(test_ultracomb PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_SILENCE_GLOBAL_VARS_WARNING=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_STANDALONE_APPLICATION=1
    ULTRACOMB_HEADLESS_TEST=1
)

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(test_ultracomb PRIVATE
        $<$<CONFIG:Release>:-O3>
        -Wall -Wextra -Wno-unused-parameter
    )
endif()

target_link_libraries(test_ultracomb PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_gui_extra
)
