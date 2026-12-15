// Tests the TONE3000 link of the pedal face against the pretend server (see run.sh).
#include "../../plugins/bass-prism/T3KLink.hpp"
#include "../../plugins/bass-prism/T3KCore.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <unistd.h>
using namespace T3K;
static int fails = 0;
static void check(const char* what, bool ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) ++fails; fflush(stdout); }
static void ctl(const std::string& q) { if (system(("curl -s --noproxy '*' '" T3K_SITE "/ctl?" + q + "' > /dev/null").c_str())) {} }
static Link::Phase wait(Link& l, double sec)   // until the link is done, failed or idle again
{
    for (int i = 0; i < sec * 50; ++i) {
        l.idle();
        const Link::Phase p = l.phase();
        if (p != Link::kBrowser && p != Link::kWorking) return p;
        usleep(20000);
    }
    return l.phase();
}
static void until(Link& l, Link::Phase p, double sec) { for (int i = 0; i < sec * 50 && l.phase() != p; ++i) { l.idle(); usleep(20000); } }

int main()
{
    check("SHA-256 and base64url (example from the PKCE standard)",
          base64url(sha256("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk")) == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM");
    std::string t, m;
    check("a TONE3000 file is recognised, also from Windows", parseIrPath("C:\\Users\\Jos\xC3\xA9\\TONE3000\\irs\\42\\7.wav", t, m) && t == "42" && m == "7");
    check("any other file is not", !parseIrPath("/home/me/irs/42/7.wav", t, m));
    check("not signed in at first", !signedIn());

    Link l;
    l.browse();
    { std::ofstream((dataDir() + "/inbox/somebody-else.url").c_str()) << "bassprismfree://callback?code=x&state=somebody-else&tone_id=1"; }
    check("sign in, pick and download", wait(l, 15) == Link::kDone);
    const std::string first = l.resultPath();
    std::string wav; readFile(first, wav);
    check("the file is a WAV in the right folder", parseIrPath(first, t, m) && t == "4242" && m == "900" && wav.compare(0, 4, "RIFF") == 0);
    check("an answer for another pedal is left alone", fileExists(dataDir() + "/inbox/somebody-else.url"));
    ToneInfo info; const bool got = loadTone("4242", info);
    check("tone details", got && info.title == "Vintage 8x10 Fridge" && info.gear == "Cab" && info.format == "IR" && info.creator == "lowend_lab"
          && info.models.size() == 10 && info.models[9].second == "Caf\xC3\xA9 blend" && !info.imagePath.empty());
    l.clear();
    l.load("4242", "903");
    check("switch to another IR (no browser)", wait(l, 10) == Link::kDone && l.resultPath().find("903.wav") != std::string::npos);
    l.clear(); ctl("expire=1"); l.load("4242", "904");
    check("old token is refreshed by itself", wait(l, 10) == Link::kDone && l.resultPath().find("904.wav") != std::string::npos);
    l.clear(); ctl("revoke=1"); l.load("4242", "905");
    check("sign-in ran out: browser again, same IR", wait(l, 15) == Link::kDone && l.resultPath().find("905.wav") != std::string::npos);
    l.clear(); ctl("pick=cancel"); l.browse();
    check("Select page closed: back to normal", wait(l, 10) == Link::kIdle);
    ctl("pick=yes");

    ctl("expire=1&slow=3"); l.load("4242", "906"); usleep(700000); l.cancel();
    check("Cancel while the token is refreshed", wait(l, 2) == Link::kIdle);
    l.load("4242", "906");
    check("...and the next download works", (ctl("slow=0"), wait(l, 15)) == Link::kDone);
    l.clear(); ctl("slow=3"); l.load("4242", "907"); usleep(900000); l.cancel();
    check("Cancel during a download", wait(l, 2) == Link::kIdle);

    setenv("T3K_PICK_DELAY", "60", 1); l.browse(); until(l, Link::kBrowser, 1); l.cancel();
    check("Cancel while the browser is open", l.phase() == Link::kIdle);

    // closing the pedal at any moment of a download must never take the music program down with it
    ctl("slow=0"); unsetenv("T3K_PICK_DELAY"); signOut(); l.browse();
    { const Link::Phase p = wait(l, 15); check("sign in again", p == Link::kDone); if (p != Link::kDone) printf("      phase %d: %s\n", (int)p, l.message().c_str()); }
    for (int i = 0; i < 150; ++i) { Link x; x.load("4242", "908"); usleep((i * 1117) % 60000); }
    check("pedal closed 150 times during downloads", true);

    // the IR menu: own files are copied into the IRs folder, next to the TONE3000 ones
    const std::string home = getenv("HOME");
    const std::string mine = home + "/Caf\xC3\xA9 cab.WAV";
    { std::ofstream f(mine.c_str()); f << wav; }
    const std::string kept = addToLibrary(mine);
    check("own file is copied to the IRs folder", kept == libraryDir() + "/Caf\xC3\xA9 cab.wav" && fileExists(kept) && fileExists(mine));
    check("the same file is not copied twice", addToLibrary(mine) == kept && addToLibrary(kept) == kept && addToLibrary(first) == first);
    { std::ofstream f(mine.c_str()); f << wav << "x"; }
    check("another file with the same name keeps both", addToLibrary(mine) == libraryDir() + "/Caf\xC3\xA9 cab (2).wav");
    { std::ofstream f((home + "/notes.wav").c_str()); f << "this is not a WAV file, whatever its name says, so it must stay out"; }
    check("a file that is not a WAV is not copied", addToLibrary(home + "/notes.wav").empty());
    const std::vector<IrItem> all = listIrs();
    bool named = false;
    for (const IrItem& i : all) if (i.name == "57 edge of cone" && i.tone == "Vintage 8x10 Fridge" && i.path == first) named = true;
    check("the list has own files first, then TONE3000 with names", all.size() > 4 && all[0].path == kept && all[1].tone.empty() && !all[2].tone.empty() && named);

    signOut();
    check("sign out", !signedIn());
    printf(fails ? "RESULT: %d FAILED\n" : "RESULT: ALL OK\n", fails);
    return fails != 0;
}
