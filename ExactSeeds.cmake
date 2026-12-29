# JUCE 8.0.0 treats adjacent integers near 10 million as approximately equal.
# Use strict equality only on BLANDA's four seed parameters. Build local
# translation units so other projects sharing this JUCE checkout are untouched.
set(modules "${juce_SOURCE_DIR}/modules")
set(ap "${modules}/juce_audio_processors")
set(client "${modules}/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp")
set(local "${CMAKE_CURRENT_BINARY_DIR}/exact")
file(MAKE_DIRECTORY "${local}")
function(replace_checked variable old new)
    string(FIND "${${variable}}" "${old}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Review JUCE seed comparisons for this SDK revision: ${old}")
    endif()
    string(REPLACE "${old}" "${new}" result "${${variable}}")
    set(${variable} "${result}" PARENT_SCOPE)
endfunction()

file(READ "${ap}/utilities/juce_AudioProcessorValueTreeState.cpp" state)
replace_checked(state "    void setDenormalisedValue (float value)"
"    bool sameValue (float a, float b) const noexcept
    {
        return getRange().end == 9999999.0f ? a == b : approximatelyEqual (a, b);
    }

    void setDenormalisedValue (float value)")
foreach(first "value, (float) unnormalisedValue" "(float) *valueProperty, unnormalisedValue.load()" "(float) unnormalisedValue, newValue")
    replace_checked(state "approximatelyEqual (${first})" "sameValue (${first})")
endforeach()
file(CONFIGURE OUTPUT "${local}/State.cpp" CONTENT "${state}" @ONLY)
file(READ "${ap}/juce_audio_processors.cpp" processors)
replace_checked(processors "utilities/juce_AudioProcessorValueTreeState.cpp" "State.cpp")
file(CONFIGURE OUTPUT "${local}/Processors.cpp" CONTENT "${processors}" @ONLY)
set_source_files_properties("${ap}/juce_audio_processors.cpp" PROPERTIES HEADER_FILE_ONLY TRUE)
set_source_files_properties("${local}/Processors.cpp" PROPERTIES INCLUDE_DIRECTORIES "${ap}")
target_sources(BLANDA PRIVATE "${local}/Processors.cpp")

file(READ "${client}" wrapper)
replace_checked(wrapper "if (approximatelyEqual (param.getValue(), newValue))"
"const auto* ranged = dynamic_cast<const RangedAudioParameter*> (&param);
    const bool seed = ranged != nullptr && ranged->getNormalisableRange().end == 9999999.0f;
    if (seed ? param.getValue() == newValue : approximatelyEqual (param.getValue(), newValue))")
# The SDK headers undefine the CRT alias used by JUCE 8.0.0.
if(MSVC)
    replace_checked(wrapper "#include <juce_audio_processors/format_types/juce_VST3Headers.h>"
"#include <juce_audio_processors/format_types/juce_VST3Headers.h>
#ifndef stricmp
 #define stricmp _stricmp
#endif")
endif()
file(CONFIGURE OUTPUT "${local}/Client.cpp" CONTENT "${wrapper}" @ONLY)
set_source_files_properties("${client}" PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(BLANDA_VST3 PRIVATE "${local}/Client.cpp")
