// TONE3000 link for the pedal face: sign in, pick a cabinet IR on tone3000.com, download it, load it.
// How it works, in short:
//  1. "Browse TONE3000" opens the TONE3000 web page in the browser (the Select flow, cabinet IRs only).
//  2. After the player picks an IR, the browser opens bassprismfree://callback?... The small "Bass Prism Link"
//     helper (installed with the plugin) catches that address and drops it in a file in the TONE3000 folder.
//  3. The pedal face sees that file, signs in with the code in it, downloads the IR (with the curl program that
//     comes with Windows 10, macOS and Linux), saves it in the TONE3000 folder and loads it as the cabinet.
// All of this runs on a background thread of the pedal face; the sound engine only ever sees a file path.
#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace T3K {

// TONE3000 app key for Bass Prism: the "publishable" key, which is safe to ship (the secret key never is).
static const char* const kClientId = "t3k_pub_pBvWsrV6SRI0kTWK8LCXzsFgaNPzB6_2";
static const char* const kRedirect = "bassprismfree://callback";
#ifndef T3K_SITE
# define T3K_SITE "https://www.tone3000.com"   // (the tests point this at a pretend server)
#endif
static const char* const kSite = T3K_SITE;

// a tone (a pack of one or more IRs) that was downloaded before, read from its folder
struct ToneInfo {
    std::string id, title, gear, format, creator, license, url, description, imagePath;
    std::vector<std::pair<std::string, std::string>> models;   // id, name
};

std::string dataDir();                                    // the TONE3000 folder (made when missing)
std::string toneDir(const std::string& toneId);
bool readFile(const std::string& path, std::string& out, size_t maxBytes = 64u << 20);
bool fileExists(const std::string& path);
bool loadTone(const std::string& toneId, ToneInfo& out);
// a cabinet file that came from TONE3000 lives in .../TONE3000/irs/<tone>/<model>.wav
bool parseIrPath(const std::string& path, std::string& toneId, std::string& modelId);
bool signedIn();

// the IRs this computer already has, for the menu of the IR button: the player's own files (copied to the IRs folder
// when they are picked, so moving the original breaks nothing) and the IRs downloaded from TONE3000
struct IrItem { std::string path, name, tone; };          // tone: the TONE3000 tone it belongs to, "" = own file
std::string libraryDir();
std::vector<IrItem> listIrs();
std::string addToLibrary(const std::string& path);        // returns the copy ("" = not a WAV file, or it could not be copied)
void signOut();
void openInBrowser(const std::string& url);
std::string gearLabel(const std::string& gear);           // "cab" -> "Cab", "amp-cab" -> "Amp + Cab"
std::string formatLabel(const std::string& format);       // "ir" -> "IR" (also licences: "cc-by" -> "CC BY")

class Link {
public:
    enum Phase { kIdle, kBrowser, kWorking, kDone, kFailed };

    Link();
    ~Link();

    void browse();                                                  // pick a cabinet IR on TONE3000
    void load(const std::string& toneId, const std::string& modelId);   // get one IR of a known tone
    void cancel();
    void idle();               // call often from the pedal face (checks for the browser's answer)
    void clear();              // after kDone / kFailed was shown: back to kIdle

    Phase phase() const;
    std::string message() const;
    std::string resultPath() const;   // kDone: the downloaded IR file
#ifdef T3K_TESTING
    std::string testState() const { return fState; }
#endif

private:
    void startBrowser(const char* prompt, const std::string& toneId, const std::string& modelId);
    void startWorker(int job, const std::string& a, const std::string& b, const std::string& c);
    void work(int job, std::string a, std::string b, std::string c);
    void finish(Phase ph, const std::string& msg, const std::string& path = std::string());
    void joinWorker();

    mutable std::mutex fLock;
    Phase fPhase = kIdle;
    std::string fMessage, fResult;
    std::string fState, fVerifier, fWantTone, fWantModel;
    double fBrowserStart = 0.0, fLastPoll = 0.0;
    bool fNeedSignIn = false;
    std::thread fWorker;
    std::atomic<bool> fWorkerDone { true };
    std::atomic<bool> fCancel { false };
    std::mutex fProcLock;
    intptr_t fProc = 0;   // the running curl program (so Cancel can stop it)

    friend struct Worker;
};

} // namespace T3K
