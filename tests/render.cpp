// Bass Prism test player.
// Plays the same test audio, with the same knob moves, through one plugin file and saves the result.
//   render lv2  <path to bass-prism_dsp.so> <sample rate> <out.raw>
//   render vst3 <path to bass-prism.so/.dll/binary> <sample rate> <out.raw>
//   render vst2 <path to bass-prism-vst.so/.dll> <sample rate> <out.raw>
//   render lv2-vst2knobs <...same as lv2...>   (MOD version, fed the knob values exactly as VST2 delivers them)
//   render compare <a.raw> <b.raw>    (prints the differences, scene by scene; exit code 0 only if identical)
// The output is raw 32-bit float samples, one file per run, so two runs can be compared sample by sample.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
# include <windows.h>
static void* openLib(const char* p) { return (void*)LoadLibraryA(p); }
static void* findSym(void* h, const char* n) { return (void*)GetProcAddress((HMODULE)h, n); }
#else
# include <dlfcn.h>
static void* openLib(const char* p) { void* h = dlopen(p, RTLD_NOW | RTLD_LOCAL); if (!h) fprintf(stderr, "%s\n", dlerror()); return h; }
static void* findSym(void* h, const char* n) { return dlsym(h, n); }
#endif

#include "travesty/audio_processor.h"
#include "travesty/component.h"
#include "travesty/edit_controller.h"
#include "travesty/factory.h"
#ifndef __cdecl
# define __cdecl
#endif
#include "xaymar-vst2/vst.h"
#include "lv2/lv2.h"
#include "lv2/atom.h"
#include "lv2/state.h"
#include "lv2/worker.h"
#include "travesty/bstream.h"
#include "lv2/options.h"
#include "lv2/urid.h"

static const int kBlock = 256;
enum { P_LOWCOMP, P_LOWLEVEL, P_MIDDRIVE, P_MIDLEVEL, P_HIGHDRIVE, P_HIGHLEVEL, P_LOWMID, P_MIDHIGH,
       P_OUTPUT, P_FEED, P_LOWMUTE, P_MIDMUTE, P_HIGHMUTE, P_BYPASS, P_CABON, P_CABLOW, P_COUNT,
       P_IR = 100 };   // P_IR is not a knob: value 0 = no cabinet file, 1 or 2 = test cabinet 1 or 2
static const float kMin[P_COUNT] = { 0, -48, 0, -48, 0, -48, 70, 100, 0, 0, 0, 0, 0, 0, 0, 0 };
static const float kMax[P_COUNT] = { 100, 0, 100, 0, 100, 0, 400, 2000, 100, 1, 1, 1, 1, 1, 1, 1 };
static const float kDef[P_COUNT] = { 50, -12, 50, -12, 50, -12, 200, 800, 70, 0, 0, 0, 0, 0, 1, 0 };

// the MOD version has the two cab controls before Bypass, and two message ports before the controls
static int lv2Port(int p)
{
    const int order = p == P_BYPASS ? 15 : p == P_CABON ? 13 : p == P_CABLOW ? 14 : p;
    return 4 + order;
}

// ---------------------------------------------------------------------------------------------------------------
// Test cabinets: two made-up .wav files (24-bit 44.1 kHz stereo, and 32-bit float 48 kHz), longer than the 2048 samples used.
// The desktop version gets a copy with an accent in its name, to prove that such names work.
static const char* kIrAscii[3] = { "", "cab-test-1.wav", "cab-test-2.wav" };
static const char* kIrAccent[3] = { "", "cab-t\xC3\xA9st-1.wav", "cab-t\xC3\xA9st-2.wav" };
static const char* kIrAccentCoded[3] = { "", "cab-t%C3%A9st-1.wav", "cab-t%C3%A9st-2.wav" };   // as the pedal face sends it

static FILE* createUtf8(const char* name)
{
#ifdef _WIN32
    wchar_t w[260];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, w, 260);
    return _wfopen(w, L"wb");
#else
    return std::fopen(name, "wb");
#endif
}

static bool writeTestIr(const char* name, int which)
{
    const bool flt = which == 2;
    const uint32_t rate = flt ? 48000 : 44100, ch = flt ? 1 : 2, bytes = flt ? 4 : 3, n = 3000;
    std::vector<unsigned char> d;
    auto le = [&d](uint32_t v, int k) { for (int i = 0; i < k; ++i) d.push_back((unsigned char)(v >> (8 * i))); };
    auto tag = [&d](const char* t) { d.insert(d.end(), t, t + 4); };
    tag("RIFF"); le(36 + n * ch * bytes, 4); tag("WAVE");
    tag("fmt "); le(16, 4); le(flt ? 3 : 1, 2); le(ch, 2); le(rate, 4); le(rate * ch * bytes, 4); le(ch * bytes, 2); le(bytes * 8, 2);
    tag("data"); le(n * ch * bytes, 4);
    for (uint32_t i = 0; i < n; ++i) {
        const double t = (double)i / rate;
        const double v = 0.5 * std::exp(-t * 900.0) * std::cos(6.2831853 * 2100.0 * t)
                       + 0.3 * std::exp(-t * (flt ? 60.0 : 110.0)) * std::sin(6.2831853 * (flt ? 95.0 : 130.0) * t);
        for (uint32_t c = 0; c < ch; ++c) {
            const double x = c == 0 ? v : -v;   // the second channel must be ignored
            if (flt) { const float f = (float)x; uint32_t u; std::memcpy(&u, &f, 4); le(u, 4); }
            else le((uint32_t)(int32_t)std::lround(x * 8388607.0), 3);
        }
    }
    FILE* f = createUtf8(name);
    if (!f) return false;
    const bool ok = std::fwrite(d.data(), 1, d.size(), f) == d.size();
    std::fclose(f);
    return ok;
}

// ---------------------------------------------------------------------------------------------------------------
// Test audio: bass-like plucked notes (low E to high notes, soft to very loud), a slide, and silence.
static std::vector<float> makeTestAudio(double sr)
{
    struct Note { double hz, amp, len; };
    const Note notes[] = {
        { 41.2, 0.30, 1.0 }, { 41.2, 0.95, 1.0 }, { 55.0, 0.60, 0.7 }, { 73.4, 0.80, 0.5 }, { 98.0, 0.50, 0.5 },
        { 130.8, 0.70, 0.5 }, { 196.0, 0.90, 0.5 }, { 261.6, 0.40, 0.5 }, { 392.0, 0.99, 0.6 }, { 61.7, 0.99, 1.2 },
    };
    std::vector<float> x;
    uint32_t seed = 12345;
    for (const Note& n : notes) {
        const int len = (int)(n.len * sr);
        double ph = 0;
        for (int i = 0; i < len; ++i) {
            const double t = i / sr;
            const double env = (1.0 - std::exp(-t * 400.0)) * std::exp(-t * 2.5);
            ph += n.hz / sr;
            double s = 0;
            for (int h = 1; h <= 12; ++h) s += std::sin(6.283185307179586 * h * ph) / (h * std::sqrt((double)h));
            seed = seed * 1664525u + 1013904223u;
            const double pick = (t < 0.01 ? ((seed >> 9) / 4194304.0 - 1.0) * 0.4 * (1.0 - t / 0.01) : 0.0);
            x.push_back((float)(n.amp * 0.55 * (s * env + pick)));
        }
    }
    {   // slide from 50 Hz to 400 Hz, then silence
        const int len = (int)(2.0 * sr);
        double ph = 0;
        for (int i = 0; i < len; ++i) {
            const double hz = 50.0 * std::pow(8.0, (double)i / len);
            ph += hz / sr;
            x.push_back((float)(0.5 * std::sin(6.283185307179586 * ph) + 0.2 * std::sin(2 * 6.283185307179586 * ph)));
        }
        x.resize(x.size() + (size_t)(0.5 * sr), 0.0f);
    }
    return x;
}

// Knob moves: the same test audio is played once per "scene"; within a scene knobs also move at set blocks.
struct Move { int block; int param; float value; };
static std::vector<std::vector<Move>> makeScenes()
{
    std::vector<std::vector<Move>> s;
    s.push_back({});  // 1: all knobs at their defaults
    s.push_back({ { 0, P_LOWCOMP, 100 }, { 0, P_LOWLEVEL, 0 }, { 0, P_MIDDRIVE, 100 }, { 0, P_MIDLEVEL, 0 },
                  { 0, P_HIGHDRIVE, 100 }, { 0, P_HIGHLEVEL, 0 }, { 0, P_OUTPUT, 100 }, { 0, P_FEED, 1 } });
    s.push_back({ { 0, P_LOWCOMP, 0 }, { 0, P_LOWLEVEL, -6 }, { 0, P_MIDDRIVE, 0 }, { 0, P_MIDLEVEL, -30 },
                  { 0, P_HIGHDRIVE, 0 }, { 0, P_HIGHLEVEL, -48 }, { 0, P_LOWMID, 70 }, { 0, P_MIDHIGH, 2000 },
                  { 0, P_OUTPUT, 30 } });
    s.push_back({ { 0, P_LOWCOMP, 25 }, { 0, P_MIDDRIVE, 75 }, { 0, P_HIGHDRIVE, 33 }, { 0, P_LOWMID, 120 },
                  { 0, P_MIDHIGH, 500 }, { 0, P_LOWLEVEL, -3 }, { 0, P_MIDLEVEL, -20 }, { 0, P_HIGHLEVEL, -9 } });
    // 5: knobs moving while playing (splits, drives, mutes, feed, bypass)
    std::vector<Move> m;
    for (int b = 0; b < 1200; b += 40) {
        const int k = b / 40;
        m.push_back({ b, P_LOWMID, 70.0f + 330.0f * (float)((k * 7) % 11) / 10.0f });
        m.push_back({ b, P_MIDHIGH, 100.0f + 1900.0f * (float)((k * 3) % 7) / 6.0f });
        m.push_back({ b, P_MIDDRIVE, (float)((k * 13) % 101) });
        m.push_back({ b, P_HIGHDRIVE, (float)((k * 29) % 101) });
        m.push_back({ b, P_LOWCOMP, (float)((k * 17) % 101) });
        m.push_back({ b, P_OUTPUT, 40.0f + (float)((k * 11) % 61) });
        m.push_back({ b, P_FEED, (float)(k % 3 == 1) });
        m.push_back({ b, P_LOWMUTE, (float)(k % 5 == 2) });
        m.push_back({ b, P_MIDMUTE, (float)(k % 7 == 3) });
        m.push_back({ b, P_HIGHMUTE, (float)(k % 4 == 1) });
        m.push_back({ b, P_BYPASS, (float)(k % 9 == 4) });
    }
    s.push_back(m);
    // 6: cabinet 1, Low clean (the normal way to use it)
    s.push_back({ { 0, P_IR, 1 } });
    // 7: cabinet 2, Low through it too, loud
    s.push_back({ { 0, P_IR, 2 }, { 0, P_CABLOW, 1 }, { 0, P_MIDLEVEL, 0 }, { 0, P_HIGHLEVEL, 0 }, { 0, P_LOWLEVEL, -3 } });
    // 8: cabinet loaded but Cab off (must be like no cabinet)
    s.push_back({ { 0, P_IR, 1 }, { 0, P_CABON, 0 } });
    // 9: switching and changing files while playing
    std::vector<Move> c;
    for (int b = 0; b < 1200; b += 60) {
        const int k = b / 60;
        c.push_back({ b, P_IR, (float)(k % 3) });
        c.push_back({ b + 15, P_CABLOW, (float)(k % 2) });
        c.push_back({ b + 30, P_CABON, (float)(k % 4 != 1) });
        c.push_back({ b + 45, P_MIDMUTE, (float)(k % 5 == 2) });
    }
    s.push_back(c);
    return s;
}

// ---------------------------------------------------------------------------------------------------------------
struct Player {
    virtual ~Player() {}
    virtual bool start(double sr) = 0;
    virtual void process(const float* in, float* out, int n, const std::vector<Move>& moves) = 0;
    virtual void stop() = 0;
    virtual void setIr(int which) = 0;   // 0 = none
};

// ---- LV2 (the format the MOD version uses)
static std::vector<std::string> gUris;
static LV2_URID uridMap(LV2_URID_Map_Handle, const char* uri)
{
    for (size_t i = 0; i < gUris.size(); ++i) if (gUris[i] == uri) return (LV2_URID)(i + 1);
    gUris.push_back(uri);
    return (LV2_URID)gUris.size();
}

struct Lv2Player : Player {
    const LV2_Descriptor* d = nullptr;
    LV2_Handle h = nullptr;
    std::string bundle;
    float ports[P_COUNT];
    float lv2Enabled = 1.0f;
    float inBuf[kBlock], outBuf[kBlock];
    uint64_t evIn[256], evOut[1024];   // message ports (not used for anything here)

    static LV2_Worker_Status noWork(LV2_Worker_Schedule_Handle, uint32_t, const void*) { return LV2_WORKER_SUCCESS; }
    static const void* giveIr(LV2_State_Handle self, uint32_t key, size_t* size, uint32_t* type, uint32_t* flags)
    {
        const char* const path = *(const char**)self;
        if (key != uridMap(nullptr, "urn:mod-cookbook:bass-prism#irfile")) return nullptr;
        *size = std::strlen(path) + 1; *type = uridMap(nullptr, LV2_ATOM__Path); *flags = LV2_STATE_IS_POD;
        return path;
    }
    // hand over the file the way a saved pedalboard does
    void setIr(int which) override
    {
        auto st = (const LV2_State_Interface*)d->extension_data(LV2_STATE__interface);
        const char* path = kIrAscii[which];
        st->restore(h, giveIr, &path, 0, nullptr);
    }

    bool load(const char* path)
    {
        void* lib = openLib(path);
        if (!lib) return false;
        auto fn = (LV2_Descriptor_Function)findSym(lib, "lv2_descriptor");
        if (!fn) return false;
        d = fn(0);
        bundle = path;
        bundle = bundle.substr(0, bundle.find_last_of("/\\") + 1);
        return d != nullptr;
    }
    bool start(double sr) override
    {
        static LV2_URID_Map map = { nullptr, uridMap };
        static int32_t blk = kBlock;
        static float srf;
        srf = (float)sr;
        static LV2_Options_Option opts[4];
        const LV2_URID tInt = uridMap(nullptr, "http://lv2plug.in/ns/ext/atom#Int");
        const LV2_URID tFloat = uridMap(nullptr, "http://lv2plug.in/ns/ext/atom#Float");
        opts[0] = { LV2_OPTIONS_INSTANCE, 0, uridMap(nullptr, "http://lv2plug.in/ns/ext/buf-size#nominalBlockLength"), sizeof(int32_t), tInt, &blk };
        opts[1] = { LV2_OPTIONS_INSTANCE, 0, uridMap(nullptr, "http://lv2plug.in/ns/ext/buf-size#maxBlockLength"), sizeof(int32_t), tInt, &blk };
        opts[2] = { LV2_OPTIONS_INSTANCE, 0, uridMap(nullptr, "http://lv2plug.in/ns/lv2core#sampleRate"), sizeof(float), tFloat, &srf };
        opts[3] = { LV2_OPTIONS_INSTANCE, 0, 0, 0, 0, nullptr };
        static LV2_Feature fMap = { LV2_URID__map, &map }, fOpts = { LV2_OPTIONS__options, opts };
        static LV2_Worker_Schedule sched = { nullptr, noWork };
        static LV2_Feature fWork = { LV2_WORKER__schedule, &sched };
        static const LV2_Feature* feats[] = { &fMap, &fOpts, &fWork, nullptr };
        h = d->instantiate(d, sr, bundle.c_str(), feats);
        if (!h) return false;
        d->connect_port(h, 0, inBuf);
        d->connect_port(h, 1, outBuf);
        d->connect_port(h, 2, evIn);
        d->connect_port(h, 3, evOut);
        for (int p = 0; p < P_COUNT; ++p) { ports[p] = kDef[p]; if (p != P_BYPASS) d->connect_port(h, lv2Port(p), &ports[p]); }
        lv2Enabled = 1.0f;
        d->connect_port(h, lv2Port(P_BYPASS), &lv2Enabled);   // LV2 has "enabled" instead of "bypass"
        if (d->activate) d->activate(h);
        return true;
    }
    void process(const float* in, float* out, int n, const std::vector<Move>& moves) override
    {
        for (const Move& m : moves) {
            if (m.param == P_BYPASS) lv2Enabled = 1.0f - m.value; else ports[m.param] = m.value;
        }
        std::memcpy(inBuf, in, sizeof(float) * n);
        LV2_Atom_Sequence* const si = (LV2_Atom_Sequence*)evIn;   // "no messages"
        si->atom.size = sizeof(LV2_Atom_Sequence_Body); si->atom.type = uridMap(nullptr, LV2_ATOM__Sequence);
        si->body.unit = 0; si->body.pad = 0;
        LV2_Atom_Sequence* const so = (LV2_Atom_Sequence*)evOut;   // room for the plugin's messages
        so->atom.size = sizeof(evOut) - sizeof(LV2_Atom); so->atom.type = 0;
        d->run(h, n);
        std::memcpy(out, outBuf, sizeof(float) * n);
    }
    void stop() override { if (d->deactivate) d->deactivate(h); d->cleanup(h); h = nullptr; }
};

// ---- VST3
struct HostQueue {
    v3_param_value_queue_cpp* vt;
    v3_param_id id;
    double value;
};
static v3_result V3_API qQuery(void*, const v3_tuid, void** obj) { *obj = nullptr; return V3_NO_INTERFACE; }
static uint32_t V3_API qRef(void*) { return 1; }
static v3_param_id V3_API qId(void* self) { return ((HostQueue*)self)->id; }
static int32_t V3_API qCount(void*) { return 1; }
static v3_result V3_API qGet(void* self, int32_t idx, int32_t* off, double* v)
{
    if (idx != 0) return V3_INVALID_ARG;
    *off = 0; *v = ((HostQueue*)self)->value; return V3_OK;
}
static v3_result V3_API qAdd(void*, int32_t, double, int32_t* idx) { if (idx) *idx = 0; return V3_OK; }
static v3_param_value_queue_cpp gQueueVt;

struct HostChanges {
    v3_param_changes_cpp* vt;
    std::vector<HostQueue>* list;
};
static int32_t V3_API cCount(void* self) { return (int32_t)((HostChanges*)self)->list->size(); }
static v3_param_value_queue** V3_API cGet(void* self, int32_t i) { return (v3_param_value_queue**)&(*((HostChanges*)self)->list)[i]; }
static v3_param_changes_cpp gChangesVt;
// the plugin may report knob values back; we accept and ignore them
static HostQueue gSink;
static int32_t V3_API oCount(void*) { return 0; }
static v3_param_value_queue** V3_API cAdd(void*, const v3_param_id*, int32_t* idx) { if (idx) *idx = 0; return (v3_param_value_queue**)&gSink; }
static v3_param_changes_cpp gOutVt;

static void u16ToAscii(const int16_t* s, char* out, int max)
{
    int i = 0;
    for (; i < max - 1 && s[i]; ++i) out[i] = (char)s[i];
    out[i] = 0;
}

// a saved project, read back from memory
struct HostStream { v3_bstream_cpp* vt; std::string data; size_t pos; };
static v3_result V3_API sRead(void* self, void* buf, int32_t n, int32_t* got)
{
    HostStream* s = (HostStream*)self;
    const int32_t k = (int32_t)std::min<size_t>((size_t)n, s->data.size() - s->pos);
    std::memcpy(buf, s->data.data() + s->pos, k); s->pos += k;
    if (got) *got = k;
    return V3_OK;
}
static v3_bstream_cpp gStreamVt;

struct Vst3Player : Player {
    // hand over the file the way a saved project does
    void setIr(int which) override
    {
        gStreamVt.query_interface = qQuery; gStreamVt.ref = qRef; gStreamVt.unref = qRef; gStreamVt.stream.read = sRead;
        HostStream st = { &gStreamVt, {}, 0 };
        for (const char* t : { "__dpf_state_begin__", "irfile", kIrAccentCoded[which], "__dpf_state_end__" }) { st.data += t; st.data += '\0'; }
        st.data += '\xfe';
        if (v3_cpp_obj(comp)->set_state(comp, (v3_bstream**)&st) != V3_OK) fprintf(stderr, "set_state failed\n");
    }
    v3_component** comp = nullptr;
    v3_audio_processor** proc = nullptr;
    v3_edit_controller** ctrl = nullptr;
    v3_param_id ids[P_COUNT];
    std::vector<HostQueue> queues;
    HostChanges changes, outChanges;

    bool load(const char* path)
    {
        gQueueVt.query_interface = qQuery; gQueueVt.ref = qRef; gQueueVt.unref = qRef;
        gQueueVt.queue.get_param_id = qId; gQueueVt.queue.get_point_count = qCount;
        gQueueVt.queue.get_point = qGet; gQueueVt.queue.add_point = qAdd;
        gChangesVt.query_interface = qQuery; gChangesVt.ref = qRef; gChangesVt.unref = qRef;
        gChangesVt.changes.get_param_count = cCount; gChangesVt.changes.get_param_data = cGet;
        gChangesVt.changes.add_param_data = cAdd;
        changes.vt = &gChangesVt; changes.list = &queues;
        gOutVt = gChangesVt; gOutVt.changes.get_param_count = oCount;
        gSink.vt = &gQueueVt;
        outChanges.vt = &gOutVt; outChanges.list = &queues;

        void* lib = openLib(path);
        if (!lib) return false;
        // every VST3 has a "wake-up" call the host must make first; its name differs per system
#if defined(_WIN32)
        if (auto entry = (bool (*)())findSym(lib, "InitDll")) entry();
#elif defined(__APPLE__)
        if (auto entry = (bool (*)(void*))findSym(lib, "bundleEntry")) entry(nullptr);
#else
        if (auto entry = (bool (*)(void*))findSym(lib, "ModuleEntry")) entry(lib);
#endif
        auto getFactory = (v3_plugin_factory** (*)())findSym(lib, "GetPluginFactory");
        if (!getFactory) { fprintf(stderr, "no GetPluginFactory\n"); return false; }
        v3_plugin_factory** f = getFactory();
        v3_class_info info;
        int found = -1;
        for (int i = 0; i < v3_cpp_obj(f)->num_classes(f); ++i) {
            v3_cpp_obj(f)->get_class_info(f, i, &info);
            if (std::strcmp(info.category, "Audio Module Class") == 0) { found = i; break; }
        }
        if (found < 0) return false;
        v3_tuid cid; std::memcpy(cid, info.class_id, sizeof(v3_tuid));
        if (v3_cpp_obj(f)->create_instance(f, cid, v3_component_iid, (void**)&comp) != V3_OK) return false;
        v3_cpp_obj_initialize(comp, nullptr);
        if (v3_cpp_obj_query_interface(comp, v3_audio_processor_iid, &proc) != V3_OK) return false;

        // the knob list lives in the "controller": find each knob's number by its name
        if (v3_cpp_obj_query_interface(comp, v3_edit_controller_iid, &ctrl) != V3_OK || !ctrl) {
            v3_tuid ccid;
            v3_cpp_obj(comp)->get_controller_class_id(comp, ccid);
            if (v3_cpp_obj(f)->create_instance(f, ccid, v3_edit_controller_iid, (void**)&ctrl) != V3_OK) return false;
            v3_cpp_obj_initialize(ctrl, nullptr);
        }
        static const char* names[P_COUNT] = { "Low Comp", "Low Level", "Mid Drive", "Mid Level", "High Drive",
            "High Level", "Low/Mid Split", "Mid/High Split", "Output", "Feed", "Low Mute", "Mid Mute", "High Mute", "Bypass",
            "Cab", "Low thru Cab" };
        int got = 0;
        for (int i = 0; i < v3_cpp_obj(ctrl)->get_parameter_count(ctrl); ++i) {
            v3_param_info pi; char t[129];
            v3_cpp_obj(ctrl)->get_parameter_info(ctrl, i, &pi);
            u16ToAscii(pi.title, t, 129);
            for (int p = 0; p < P_COUNT; ++p) if (std::strcmp(t, names[p]) == 0) { ids[p] = pi.param_id; ++got; }
        }
        if (got != P_COUNT) { fprintf(stderr, "found %d of %d knobs\n", got, P_COUNT); return false; }
        return true;
    }
    bool start(double sr) override
    {
        v3_speaker_arrangement mono = 1; // V3_SPEAKER_M
        v3_cpp_obj(proc)->set_bus_arrangements(proc, &mono, 1, &mono, 1);
        v3_process_setup setup = { 0 /*realtime*/, 0 /*32-bit*/, kBlock, sr };
        if (v3_cpp_obj(proc)->setup_processing(proc, &setup) != V3_OK) return false;
        v3_cpp_obj(comp)->activate_bus(comp, 0, 0, 0, true);
        v3_cpp_obj(comp)->activate_bus(comp, 0, 1, 0, true);
        if (v3_cpp_obj(comp)->set_active(comp, true) != V3_OK) return false;
        v3_cpp_obj(proc)->set_processing(proc, true);
        // put every knob back to its default (the same plugin is reused for each scene)
        std::vector<Move> reset;
        for (int p = 0; p < P_COUNT; ++p) reset.push_back({ 0, p, kDef[p] });
        pending = reset;
        return true;
    }
    std::vector<Move> pending;
    void process(const float* in, float* out, int n, const std::vector<Move>& moves) override
    {
        queues.clear();
        std::vector<Move> all = pending;
        pending.clear();
        all.insert(all.end(), moves.begin(), moves.end());
        for (const Move& m : all) {
            const double norm = ((double)m.value - kMin[m.param]) / ((double)kMax[m.param] - kMin[m.param]);
            bool done = false;
            for (HostQueue& q : queues) if (q.id == ids[m.param]) { q.value = norm; done = true; }
            if (!done) queues.push_back({ &gQueueVt, ids[m.param], norm });
        }
        float* ib = const_cast<float*>(in);
        float* ob = out;
        v3_audio_bus_buffers bi = {}, bo = {};
        bi.num_channels = 1; bi.channel_buffers_32 = &ib;
        bo.num_channels = 1; bo.channel_buffers_32 = &ob;
        v3_param_changes* pc = (v3_param_changes*)&changes;
        v3_process_data pd = {};
        pd.process_mode = 0; pd.symbolic_sample_size = 0; pd.nframes = n;
        pd.num_input_buses = 1; pd.num_output_buses = 1; pd.inputs = &bi; pd.outputs = &bo;
        pd.input_params = queues.empty() ? nullptr : (v3_param_changes**)pc;
        pd.output_params = (v3_param_changes**)&outChanges;
        v3_cpp_obj(proc)->process(proc, &pd);
    }
    void stop() override
    {
        v3_cpp_obj(proc)->set_processing(proc, false);
        v3_cpp_obj(comp)->set_active(comp, false);
    }
};

// ---- VST2 (for older 32-bit music programs)
// The plugin is a table of functions; knob values are sent as 0..1, in the same order as the knob list above.
static double gVst2Rate = 48000;
static intptr_t VST_FUNCTION_INTERFACE vst2Host(vst_effect*, VST_HOST_OPCODE op, int32_t, int64_t, void*, float)
{
    switch ((int)op) {
    case 0x01: return 2400;               // "which VST version are you?"
    case 0x10: return (intptr_t)gVst2Rate; // sample rate
    case 0x11: return kBlock;             // block size
    default: return 0;
    }
}
typedef vst_effect* (*Vst2Main)(vst_host_callback);
// VST2 knob values travel as 0..1 in low precision, and the plugin turns them back into e.g. -30 dB.
// Pick the 0..1 value that turns back into exactly the wanted knob value, so the test compares the sound
// engine and not a rounding in the knob message (a real host knob is never that exact anyway).
static float exactNorm(int p, float value)
{
    const float range = kMax[p] - kMin[p];
    float n = (float)(((double)value - kMin[p]) / range);
    if (n <= 0.0f || n >= 1.0f) return n;
    float best = n;
    for (int dir = -1; dir <= 1; dir += 2) {
        float c = n;
        for (int i = 0; i < 64; ++i) {
            if (c * range + kMin[p] == value) return c;
            c = std::nextafter(c, dir < 0 ? 0.0f : 1.0f);
        }
    }
    return best;
}
// the knob value the VST2 plugin really receives (used to make a matching MOD reference: "render lv2-vst2knobs")
static float vst2Delivered(int p, float value)
{
    const float n = exactNorm(p, value);
    if (n <= 0.0f) return kMin[p];
    if (n >= 1.0f) return kMax[p];
    return n * (kMax[p] - kMin[p]) + kMin[p];
}

struct Vst2Player : Player {
    Vst2Main entry = nullptr;
    vst_effect* e = nullptr;
    float inBuf[kBlock], outBuf[kBlock];

    bool load(const char* path)
    {
        void* lib = openLib(path);
        if (!lib) return false;
        entry = (Vst2Main)findSym(lib, "VSTPluginMain");
        if (!entry) entry = (Vst2Main)findSym(lib, "main");
        return entry != nullptr;
    }
    void setIr(int which) override
    {
        std::string c = std::string("irfile") + '\0' + kIrAccentCoded[which] + '\0' + '\0';
        e->control(e, (VST_EFFECT_OPCODE)0x18, 0, (intptr_t)c.size(), (void*)c.data(), 0.0f);   // "load this project data"
    }
    bool start(double sr) override
    {
        // a fresh copy of the plugin for each scene, so every knob starts at its own default
        gVst2Rate = sr;
        e = entry((vst_host_callback)vst2Host);
        if (!e || e->magic_number != (int32_t)VST_MAGICNUMBER) return false;
        if (e->num_params != P_COUNT || e->num_inputs != 1 || e->num_outputs != 1) {
            fprintf(stderr, "unexpected VST2 layout: %d knobs, %d in, %d out\n", e->num_params, e->num_inputs, e->num_outputs);
            return false;
        }
        e->control(e, VST_EFFECT_OPCODE_CREATE, 0, 0, nullptr, 0.0f);
        e->control(e, VST_EFFECT_OPCODE_SET_SAMPLE_RATE, 0, 0, nullptr, (float)sr);
        e->control(e, VST_EFFECT_OPCODE_SET_BLOCK_SIZE, 0, kBlock, nullptr, 0.0f);
        e->control(e, VST_EFFECT_OPCODE_SUSPEND, 0, 1, nullptr, 0.0f);   // 1 = switch on
        return true;
    }
    void process(const float* in, float* out, int n, const std::vector<Move>& moves) override
    {
        for (const Move& m : moves) e->set_parameter(e, (uint32_t)m.param, exactNorm(m.param, m.value));
        std::memcpy(inBuf, in, sizeof(float) * n);
        const float* ins[1] = { inBuf };
        float* outs[1] = { outBuf };
        e->process_float(e, ins, outs, n);
        std::memcpy(out, outBuf, sizeof(float) * n);
    }
    void stop() override
    {
        e->control(e, VST_EFFECT_OPCODE_SUSPEND, 0, 0, nullptr, 0.0f);
        e->control(e, VST_EFFECT_OPCODE_DESTROY, 0, 0, nullptr, 0.0f);
        e = nullptr;
    }
};

// ---------------------------------------------------------------------------------------------------------------
static int compareFiles(const char* pa, const char* pb, int scenes)
{
    auto readAll = [](const char* p, std::vector<float>& v) {
        FILE* f = std::fopen(p, "rb");
        if (!f) return false;
        float buf[4096]; size_t n;
        while ((n = std::fread(buf, sizeof(float), 4096, f)) > 0) v.insert(v.end(), buf, buf + n);
        std::fclose(f);
        return true;
    };
    std::vector<float> a, b;
    if (!readAll(pa, a) || !readAll(pb, b)) { fprintf(stderr, "could not read files\n"); return 2; }
    if (a.size() != b.size() || a.empty()) { printf("different lengths: %zu and %zu\n", a.size(), b.size()); return 1; }
    const size_t n = a.size() / scenes;
    double worst = 0;
    for (int s = 0; s < scenes; ++s) {
        size_t same = 0; double d = 0, peak = 0;
        for (size_t i = s * n; i < (s + 1) * n; ++i) {
            if (a[i] == b[i]) ++same;
            d = std::max(d, std::fabs((double)a[i] - b[i]));
            peak = std::max(peak, std::fabs((double)a[i]));
        }
        printf("scene %d: %zu of %zu samples identical, biggest difference %.3g", s + 1, same, n, d);
        if (d > 0) printf(" (%.1f dBFS)", 20.0 * std::log10(d));
        printf(", loudest sample %.3f\n", peak);
        worst = std::max(worst, d);
    }
    // scenes 1, 6 and 8 use the same knobs: 6 has a cabinet (must differ from 1), 8 has it switched off (must equal 1)
    const bool cabHeard = std::memcmp(&b[0], &b[5 * n], n * sizeof(float)) != 0;
    const bool offClean = std::memcmp(&b[0], &b[7 * n], n * sizeof(float)) == 0;
    if (!cabHeard || !offClean) { printf("RESULT: cabinet test failed (heard: %d, off is clean: %d)\n", cabHeard, offClean); return 1; }
    if (worst == 0) { printf("RESULT: IDENTICAL\n"); return 0; }
    printf("RESULT: NOT identical, biggest difference %.3g (%.1f dBFS)\n", worst, 20.0 * std::log10(worst));
    return 1;
}

int main(int argc, char** argv)
{
    if (argc == 4 && std::string(argv[1]) == "compare") return compareFiles(argv[2], argv[3], (int)makeScenes().size());
    if (argc < 5) { fprintf(stderr, "usage: render lv2|vst3|vst2 <plugin binary> <sample rate> <out.raw>\n"); return 1; }
    const std::string fmt = argv[1];
    const double sr = std::atof(argv[3]);
    Player* pl = nullptr;
    if (fmt == "lv2" || fmt == "lv2-vst2knobs") { auto* p = new Lv2Player; if (!p->load(argv[2])) { fprintf(stderr, "could not load LV2\n"); return 2; } pl = p; }
    else if (fmt == "vst3") { auto* p = new Vst3Player; if (!p->load(argv[2])) { fprintf(stderr, "could not load VST3\n"); return 2; } pl = p; }
    else if (fmt == "vst2") { auto* p = new Vst2Player; if (!p->load(argv[2])) { fprintf(stderr, "could not load VST2\n"); return 2; } pl = p; }
    else return 1;

    const std::vector<float> x = makeTestAudio(sr);
    auto scenes = makeScenes();
    if (fmt == "lv2-vst2knobs")
        for (auto& scene : scenes) for (Move& m : scene) if (m.param != P_IR) m.value = vst2Delivered(m.param, m.value);
    for (int i = 1; i <= 2; ++i)
        if (!writeTestIr(kIrAscii[i], i) || !writeTestIr(kIrAccent[i], i)) { fprintf(stderr, "could not write the test cabinets\n"); return 3; }
    FILE* fo = std::fopen(argv[4], "wb");
    if (!fo) return 3;
    std::vector<float> y(kBlock);
    for (const auto& scene : scenes) {
        if (!pl->start(sr)) { fprintf(stderr, "could not start\n"); return 4; }
        pl->setIr(0);
        for (size_t pos = 0, b = 0; pos < x.size(); pos += kBlock, ++b) {
            const int n = (int)std::min<size_t>(kBlock, x.size() - pos);
            std::vector<Move> now;
            for (const Move& m : scene) if (m.block == (int)b) { if (m.param == P_IR) pl->setIr((int)m.value); else now.push_back(m); }
            pl->process(&x[pos], y.data(), n, now);
            std::fwrite(y.data(), sizeof(float), n, fo);
        }
        pl->stop();
    }
    std::fclose(fo);
    fprintf(stderr, "ok: %zu scenes x %zu samples\n", scenes.size(), x.size());
    return 0;
}
