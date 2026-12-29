set(WWX_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND WWX_FORMATS AU)
endif()

juce_add_plugin(WoodwindsExperimental
    PRODUCT_NAME "Woodwinds Experimental"
    COMPANY_NAME "Woodwinds Experimental Project"
    BUNDLE_ID com.woodwindsexperimental.instrument
    PLUGIN_MANUFACTURER_CODE Wwxp
    PLUGIN_CODE Wdx1
    FORMATS ${WWX_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    COPY_PLUGIN_AFTER_BUILD ${WWX_COPY_PLUGIN})

target_sources(WoodwindsExperimental PRIVATE
    PluginProcessor.cpp PresetManager.cpp StateIO.cpp
    gui/PluginEditor.cpp gui/Style.cpp gui/Controls.cpp gui/PresetBrowser.cpp gui/SequencerGrid.cpp gui/Displays.cpp gui/Pages.cpp)

target_compile_definitions(WoodwindsExperimental PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_STRICT_REFCOUNTEDPOINTER=1 JUCE_MODAL_LOOPS_PERMITTED=0)

# Headless build machines without the optional X11 extension headers can switch them off.
option(WWX_MINIMAL_X11 "Build without Xrandr, Xinerama, Xcursor and ALSA headers (CI containers only)" OFF)
if(WWX_MINIMAL_X11)
    target_compile_definitions(WoodwindsExperimental PRIVATE JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_ALSA=0)
endif()

if(NOT MSVC)
    target_compile_options(WoodwindsExperimental PRIVATE -Wno-misleading-indentation -Wno-switch-enum)
endif()

target_link_libraries(WoodwindsExperimental
    PRIVATE wwx_presets juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags $<$<NOT:$<PLATFORM_ID:Linux>>:juce::juce_recommended_lto_flags>)

if(WWX_BUILD_TESTS)
    # Loads the processor in-process: state, presets, buses, editor pages. Needs a display on Linux (xvfb-run).
    juce_add_console_app(wwx_plugin_tests PRODUCT_NAME "wwx_plugin_tests")
    target_sources(wwx_plugin_tests PRIVATE ../tests/PluginTests.cpp)
    target_include_directories(wwx_plugin_tests PRIVATE . gui)
    target_compile_definitions(wwx_plugin_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_MODAL_LOOPS_PERMITTED=1 # tests only: lets them pump the message loop
        )
    if(WWX_MINIMAL_X11)
        target_compile_definitions(wwx_plugin_tests PRIVATE JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_ALSA=0)
    endif()
    target_link_libraries(wwx_plugin_tests PRIVATE WoodwindsExperimental wwx_presets juce::juce_audio_utils juce::juce_gui_extra)
    add_test(NAME wwx_plugin COMMAND wwx_plugin_tests)
endif()
