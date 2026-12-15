#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

// Rename these together with the TTL (see docs/lv2-and-mod-rules.md).
#define DISTRHO_PLUGIN_BRAND "HLG Audio Labs"
#define DISTRHO_PLUGIN_NAME "Bass Prism"
#define DISTRHO_PLUGIN_URI "urn:mod-cookbook:bass-prism"

// Desktop formats: name tags only (they do not change the sound).
#define DISTRHO_PLUGIN_CLAP_ID "com.hlg-audio-labs.bass-prism"
#define DISTRHO_PLUGIN_CLAP_FEATURES "audio-effect", "distortion", "mono"
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx|Distortion|Mono"
#define DISTRHO_PLUGIN_HAS_UI 1
#define DISTRHO_UI_USE_NANOVG 1
#define DISTRHO_UI_USER_RESIZABLE 1
// pedal face: the picture is 540 x 986; the window opens at 3/4 of that and can be resized (keeps its shape)
#define DISTRHO_UI_DEFAULT_WIDTH 405
#define DISTRHO_UI_DEFAULT_HEIGHT 740
#define DISTRHO_PLUGIN_IS_RT_SAFE 1
#define DISTRHO_PLUGIN_NUM_INPUTS 1
#define DISTRHO_PLUGIN_NUM_OUTPUTS 1
#define DISTRHO_PLUGIN_WANT_STATE 1   // the cabinet IR file is a state (a file path)

// Control order. DAWs remember automation by this number, so never insert or reorder: only add at the end.
// (On purpose different from the MOD version, where Bypass must be last.)
enum Parameters {
    kLowComp = 0,
    kLowLevel,
    kMidDrive,
    kMidLevel,
    kHighDrive,
    kHighLevel,
    kLowMidSplit,
    kMidHighSplit,
    kOutput,
    kFeed,
    kLowMute,
    kMidMute,
    kHighMute,
    kBypass,
    kCabOn,     // cabinet IR on/off
    kCabLow,    // Low band through the cabinet too
    kParameterCount
};

#endif
