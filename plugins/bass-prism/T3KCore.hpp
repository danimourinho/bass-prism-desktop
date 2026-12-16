// TONE3000 link, small building blocks with no system calls: SHA-256 and base64url (for the PKCE sign-in check),
// a small JSON reader, and web-address helpers. Used only by the pedal face, never by the sound engine.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace T3K {

// ---- SHA-256 (FIPS 180-4)
static inline std::string sha256(const std::string& msg)
{
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    std::string m = msg;
    const uint64_t bits = (uint64_t)msg.size() * 8;
    m += (char)0x80;
    while (m.size() % 64 != 56) m += (char)0;
    for (int i = 7; i >= 0; --i) m += (char)((bits >> (i * 8)) & 0xff);
    auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
    for (size_t off = 0; off < m.size(); off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = ((uint32_t)(unsigned char)m[off + 4 * i] << 24) | ((uint32_t)(unsigned char)m[off + 4 * i + 1] << 16)
                 | ((uint32_t)(unsigned char)m[off + 4 * i + 2] << 8) | (uint32_t)(unsigned char)m[off + 4 * i + 3];
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    std::string out;
    for (int i = 0; i < 8; ++i)
        for (int j = 3; j >= 0; --j) out += (char)((h[i] >> (j * 8)) & 0xff);
    return out;
}

// base64url without padding (RFC 4648 section 5), as PKCE wants
static inline std::string base64url(const std::string& in)
{
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        const uint32_t v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8) | (unsigned char)in[i + 2];
        out += t[v >> 18]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63]; out += t[v & 63];
    }
    if (i + 1 == in.size()) {
        const uint32_t v = (unsigned char)in[i] << 16;
        out += t[v >> 18]; out += t[(v >> 12) & 63];
    } else if (i + 2 == in.size()) {
        const uint32_t v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8);
        out += t[v >> 18]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63];
    }
    return out;
}

// ---- web addresses
static inline std::string urlEncode(const std::string& s)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
            out += (char)c;
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

static inline std::string urlDecode(const std::string& s)
{
    auto hv = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && hv(s[i + 1]) >= 0 && hv(s[i + 2]) >= 0) { out += (char)(hv(s[i + 1]) * 16 + hv(s[i + 2])); i += 2; }
        else if (s[i] == '+') out += ' ';
        else out += s[i];
    }
    return out;
}

// one value from the query part of an address (after ?), "" when missing
static inline std::string queryValue(const std::string& url, const char* name)
{
    size_t q = url.find('?');
    if (q == std::string::npos) return std::string();
    const size_t hash = url.find('#', q);
    const std::string query = url.substr(q + 1, hash == std::string::npos ? std::string::npos : hash - q - 1);
    const std::string want = name;
    size_t p = 0;
    while (p <= query.size()) {
        size_t amp = query.find('&', p);
        if (amp == std::string::npos) amp = query.size();
        const std::string part = query.substr(p, amp - p);
        const size_t eq = part.find('=');
        if (urlDecode(part.substr(0, eq)) == want) return eq == std::string::npos ? std::string() : urlDecode(part.substr(eq + 1));
        p = amp + 1;
    }
    return std::string();
}

// only letters, digits, - and _ (safe as a file name); anything else is dropped
static inline std::string safeId(const std::string& s, size_t maxLen = 80)
{
    std::string out;
    for (char c : s)
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') out += c;
    return out.substr(0, maxLen);
}

// ---- a small JSON reader (enough for the TONE3000 answers)
struct Json {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    std::string text;   // string value, or the number / true / false as written
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> members;

    const Json& operator[](const char* key) const
    {
        for (const auto& m : members) if (m.first == key) return m.second;
        return none();
    }
    const Json& at(size_t i) const { return i < items.size() ? items[i] : none(); }
    bool isNull() const { return type == Null; }
    // strings and numbers as text ("" for anything else)
    std::string str() const { return (type == String || type == Number || type == Bool) ? text : std::string(); }
    static const Json& none() { static const Json n; return n; }

    static Json parse(const std::string& s)
    {
        size_t p = 0;
        Json j;
        if (!value(s, p, j, 0)) return Json();
        return j;
    }

private:
    static void ws(const std::string& s, size_t& p) { while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p; }

    static void utf8(std::string& o, uint32_t c)
    {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
        else { o += (char)(0xF0 | (c >> 18)); o += (char)(0x80 | ((c >> 12) & 63)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
    }

    static bool hex4(const std::string& s, size_t p, uint32_t& v)
    {
        if (p + 4 > s.size()) return false;
        v = 0;
        for (size_t i = p; i < p + 4; ++i) {
            const char c = s[i];
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            v = v * 16 + (uint32_t)d;
        }
        return true;
    }

    static bool string(const std::string& s, size_t& p, std::string& o)
    {
        if (p >= s.size() || s[p] != '"') return false;
        ++p;
        while (p < s.size()) {
            const char c = s[p++];
            if (c == '"') return true;
            if (c != '\\') { o += c; continue; }
            if (p >= s.size()) return false;
            const char e = s[p++];
            switch (e) {
                case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break;
                case 'b': o += '\b'; break; case 'f': o += '\f'; break;
                case 'u': {
                    uint32_t v;
                    if (!hex4(s, p, v)) return false;
                    p += 4;
                    if (v >= 0xD800 && v < 0xDC00 && p + 6 <= s.size() && s[p] == '\\' && s[p + 1] == 'u') {
                        uint32_t lo;
                        if (hex4(s, p + 2, lo) && lo >= 0xDC00 && lo < 0xE000) { v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00); p += 6; }
                    }
                    utf8(o, v);
                    break;
                }
                default: o += e;
            }
        }
        return false;
    }

    static bool value(const std::string& s, size_t& p, Json& j, int depth)
    {
        if (depth > 64) return false;
        ws(s, p);
        if (p >= s.size()) return false;
        const char c = s[p];
        if (c == '{') {
            j.type = Object; ++p; ws(s, p);
            if (p < s.size() && s[p] == '}') { ++p; return true; }
            for (;;) {
                ws(s, p);
                std::string key;
                if (!string(s, p, key)) return false;
                ws(s, p);
                if (p >= s.size() || s[p] != ':') return false;
                ++p;
                Json v;
                if (!value(s, p, v, depth + 1)) return false;
                j.members.emplace_back(std::move(key), std::move(v));
                ws(s, p);
                if (p < s.size() && s[p] == ',') { ++p; continue; }
                if (p < s.size() && s[p] == '}') { ++p; return true; }
                return false;
            }
        }
        if (c == '[') {
            j.type = Array; ++p; ws(s, p);
            if (p < s.size() && s[p] == ']') { ++p; return true; }
            for (;;) {
                Json v;
                if (!value(s, p, v, depth + 1)) return false;
                j.items.push_back(std::move(v));
                ws(s, p);
                if (p < s.size() && s[p] == ',') { ++p; continue; }
                if (p < s.size() && s[p] == ']') { ++p; return true; }
                return false;
            }
        }
        if (c == '"') { j.type = String; return string(s, p, j.text); }
        if (s.compare(p, 4, "null") == 0) { p += 4; j.type = Null; return true; }
        if (s.compare(p, 4, "true") == 0) { p += 4; j.type = Bool; j.text = "true"; return true; }
        if (s.compare(p, 5, "false") == 0) { p += 5; j.type = Bool; j.text = "false"; return true; }
        const size_t start = p;
        while (p < s.size() && (std::strchr("+-.eE", s[p]) != nullptr || (s[p] >= '0' && s[p] <= '9'))) ++p;
        if (p == start) return false;
        j.type = Number; j.text = s.substr(start, p - start);
        return true;
    }
};

} // namespace T3K
