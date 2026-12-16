// Opens good pictures, then thousands of damaged copies of them: the picture reader must refuse them or cope,
// and never crash. Build it with the memory checker (see picture-test.sh).
#include "../../plugins/bass-prism/T3KPicture.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

static std::string slurp(const char* p) { std::ifstream f(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); }

int main(int argc, char** argv)
{
    std::mt19937 rnd(1);
    int fails = 0;
    T3K::Picture pic;
    for (int a = 1; a < argc; ++a) {
        const std::string name = argv[a], good = slurp(argv[a]);
        const bool want = name.find("refuse") == std::string::npos;
        const bool opened = T3K::openPicture(good, pic);
        const bool right = opened == want && (!opened || pic.rgba.size() == (size_t)pic.width * pic.height * 4);
        if (!right) ++fails;
        int coped = 0, refused = 0;
        for (int i = 0; want && i < 20000; ++i) {
            std::string bad = good;
            for (unsigned k = 1 + rnd() % 8; k > 0; --k)   // mostly near the start, where the sizes and tables are
                bad[rnd() % (rnd() % 3 ? std::min<size_t>(bad.size(), 700) : bad.size())] = (char)(rnd() % 4 ? rnd() : rnd() % 2 ? 255 : 0);
            if (rnd() % 6 == 0) bad.resize(1 + rnd() % bad.size());
            T3K::openPicture(std::string(bad.data(), bad.size()), pic) ? ++coped : ++refused;
        }
        printf("%s  %s: %s; damaged copies: %d opened, %d refused\n", right ? "ok  " : "FAIL",
               name.substr(name.find_last_of('/') + 1).c_str(), opened ? "opened" : "refused", coped, refused);
        fflush(stdout);
    }
    printf(fails ? "RESULT: %d FAILED\n" : "RESULT: ALL OK\n", fails);
    return fails != 0;
}
