// Mac: does the pedal find Bass Prism Link inside its own plugin, with no installer? (built by build.yml into a plugin)
#include <cstdio>
namespace T3K { bool setUpLinkForTest(); }
extern "C" int test()
{
    const bool ok = T3K::setUpLinkForTest();
    printf("set up from inside the plugin: %s\n", ok ? "OK" : "FAILED");
    return ok ? 0 : 1;
}
