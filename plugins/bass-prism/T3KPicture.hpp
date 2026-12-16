// Opens the pictures of TONE3000 tones. Players upload them, so they are treated with care: only JPEG and PNG of a
// sensible size, opened by a current picture reader (stb_image.h here, not the older copy inside DPF).
#pragma once
#include <string>
#include <vector>

namespace T3K {

struct Picture {
    int width = 0, height = 0;
    std::vector<unsigned char> rgba;   // 4 bytes for each dot, row by row
};

// false = not a JPEG or PNG, too big, or broken
bool openPicture(const std::string& file, Picture& out);

} // namespace T3K
