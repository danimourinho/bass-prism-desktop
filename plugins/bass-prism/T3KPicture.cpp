// See T3KPicture.hpp.
#include "T3KPicture.hpp"
// everything stb_image.h includes itself, so that it can live in a namespace of its own
// (DPF has an older copy with the same names)
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#if defined(__SSE2__) || defined(__x86_64__)
# include <emmintrin.h>
#endif
#if defined(__ARM_NEON)
# include <arm_neon.h>
#endif

#if defined(__GNUC__)
# pragma GCC diagnostic ignored "-Wunused-function"
# pragma GCC diagnostic ignored "-Wunused-value"
#endif

namespace T3KStb {
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_FAILURE_STRINGS
#define STBI_ASSERT(x)
#define STBI_MAX_DIMENSIONS 4096
#include "stb_image.h"
}

namespace T3K {

bool openPicture(const std::string& file, Picture& out)
{
    static const size_t kMaxFile = 12u << 20;        // 12 MB
    static const int kMaxDots = 4096 * 3072;         // about 12 million
    out = Picture();
    if (file.size() < 16 || file.size() > kMaxFile) return false;
    const bool jpeg = std::memcmp(file.data(), "\xFF\xD8\xFF", 3) == 0;
    const bool png = std::memcmp(file.data(), "\x89PNG\r\n\x1A\n", 8) == 0;
    if (!jpeg && !png) return false;

    const unsigned char* const data = (const unsigned char*)file.data();
    const int size = (int)file.size();
    int w = 0, h = 0, n = 0;
    // the size comes first: a tiny file can claim to be enormous
    if (!T3KStb::stbi_info_from_memory(data, size, &w, &h, &n)) return false;
    if (w < 1 || h < 1 || w > 4096 || h > 4096 || w > kMaxDots / h) return false;

    unsigned char* const dots = T3KStb::stbi_load_from_memory(data, size, &w, &h, &n, 4);
    if (dots == nullptr) return false;
    out.width = w;
    out.height = h;
    out.rgba.assign(dots, dots + (size_t)w * (size_t)h * 4);
    T3KStb::stbi_image_free(dots);
    return true;
}

} // namespace T3K
