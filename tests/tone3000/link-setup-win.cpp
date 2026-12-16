// Windows: can the pedal set up Bass Prism Link by itself, with no installer? (run by link-setup-win.sh)
#include "../../plugins/bass-prism/T3KLink.hpp"
#include <cstdio>
namespace T3K { bool setUpLinkForTest(); }
int main()
{
    const bool ok = T3K::setUpLinkForTest();
    printf("set up: %s\nin: %s\n", ok ? "OK" : "FAILED", T3K::dataDir().c_str());
    return ok ? 0 : 1;
}
