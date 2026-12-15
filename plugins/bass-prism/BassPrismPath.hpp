// File-path helpers for the cabinet IR, shared by the sound engine and the pedal face (desktop only).
// Why: DPF's VST3 messages drop every non-English letter, so "C:\Users\José\IRs\cab.wav" would arrive broken.
// We send and save the path written in plain ASCII (é becomes %C3%A9) and turn it back before opening the file.
#pragma once
#include <cstdio>
#include <string>

namespace BassPrismPath {

static inline std::string encode(const char* path)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char* p = (const unsigned char*)path; *p; ++p) {
        if (*p < 0x20 || *p >= 0x7F || *p == '%') { out += '%'; out += hex[*p >> 4]; out += hex[*p & 15]; }
        else out += (char)*p;
    }
    return out;
}

static inline int hexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static inline std::string decode(const char* text)
{
    std::string out;
    for (const char* p = text; *p; ++p) {
        if (*p == '%' && hexDigit(p[1]) >= 0 && hexDigit(p[2]) >= 0) {
            out += (char)(hexDigit(p[1]) * 16 + hexDigit(p[2]));
            p += 2;
        } else out += *p;
    }
    return out;
}

// opens a file for reading; the path is UTF-8 on every system (plain fopen on Windows does not understand UTF-8).
// windows.h is left out on purpose: its names (near, Rectangle...) clash with the drawing code.
static inline FILE* openRead(const char* utf8)
{
#ifdef _WIN32
    std::wstring w;
    for (const unsigned char* p = (const unsigned char*)utf8; *p;) {
        unsigned int c = *p++;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3Fu >> more;
        for (; more > 0 && (*p & 0xC0) == 0x80; --more) c = (c << 6) | (*p++ & 0x3Fu);
        if (c >= 0x10000u) { c -= 0x10000u; w += (wchar_t)(0xD800u + (c >> 10)); w += (wchar_t)(0xDC00u + (c & 0x3FFu)); }
        else w += (wchar_t)c;
    }
    return _wfopen(w.c_str(), L"rb");
#else
    return std::fopen(utf8, "rb");
#endif
}

} // namespace BassPrismPath
