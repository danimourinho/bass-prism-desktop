// Bass Prism pedal face for the desktop plugin.
// It draws the same pictures as the MOD pedal face, and only moves the plugin's controls:
// it never touches the sound engine. The TONE3000 link (T3KLink.cpp) also lives here: the engine only gets a file path.
#include "DistrhoUI.hpp"
#include "BassPrismArt.hpp"
#include "BassPrismPath.hpp"
#include "T3KArt.hpp"
#include "T3KLink.hpp"
#include "T3KPicture.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

START_NAMESPACE_DISTRHO

// All positions are in the face picture's own pixels (540 x 986); everything is scaled to the window size.
static const float kFaceW = 540.0f, kFaceH = 986.0f;

// each knob, and the centre and width of the name printed under it (COMP, DRIVE, LEVEL...)
struct KnobSpot { uint32_t param; float x, y, size; float lx, ly, lw; };
static const KnobSpot kKnobs[] = {
    { kLowComp,      45.0f, 370.5f, 96.0f,  96.0f, 490.0f, 43.0f }, { kLowLevel,    45.0f, 541.5f, 96.0f,  96.0f, 658.5f, 45.0f },
    { kMidDrive,    222.0f, 370.5f, 96.0f, 270.5f, 490.0f, 44.0f }, { kMidLevel,   222.0f, 541.5f, 96.0f, 270.5f, 658.5f, 46.0f },
    { kHighDrive,  400.5f, 370.5f, 96.0f, 446.5f, 490.0f, 44.0f }, { kHighLevel,  400.5f, 541.5f, 96.0f, 447.0f, 658.5f, 45.0f },
    { kLowMidSplit,  61.5f, 771.0f, 75.0f, 100.0f, 865.5f, 79.0f }, { kMidHighSplit, 403.5f, 771.0f, 75.0f, 441.5f, 865.5f, 82.0f },
    { kOutput,      228.0f, 766.5f, 84.0f, 270.5f, 865.0f, 60.0f },
};

// the three band panels, and the mute button at the top right of each
struct BandSpot { uint32_t param; float px, py, pw, ph; float bx, by; };
static const BandSpot kBands[] = {
    { kLowMute,   25.0f, 315.0f, 145.0f, 379.0f, 148.0f, 334.0f },
    { kMidMute,  199.0f, 315.0f, 145.0f, 379.0f, 323.0f, 334.0f },
    { kHighMute, 373.0f, 315.0f, 147.0f, 379.0f, 499.0f, 334.0f },
};
static const float kMuteRadius = 10.0f;

static const float kFootX = 234.0f, kFootY = 895.5f, kFootSize = 69.0f;
static const float kFeedX = 91.5f, kFeedY = 923.25f, kFeedW = 45.0f, kFeedH = 25.5f;
// the Feed switch also reacts to clicks on its DI and PRE-DRIVEN labels
static const float kFeedHitX = 60.0f, kFeedHitY = 915.0f, kFeedHitW = 145.0f, kFeedHitH = 40.0f;
// CAB section (bottom right): ON and LOW THRU glass switches, the IR button, and the file name under CAB
static const float kCabOnX = 351.0f, kCabLowX = 396.0f, kCabIrX = 444.0f, kCabY = 936.0f, kCabSize = 36.0f;
static const float kCabHitR = 17.0f;
static const float kCabNameX = 398.0f, kCabNameY = 918.0f, kCabNameW = 118.0f;

// TONE3000, on the empty part of the face above the blue beam: the block that shows a TONE3000 IR, or what the link is
// doing (nothing is drawn there the rest of the time)
struct Box {
    float x, y, w, h;
    bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
// the block of a loaded IR fades out this long after the mouse leaves it; pointing at its place brings it back
static const double kBlockStay = 5.0, kBlockFadeOut = 0.8, kBlockFadeIn = 0.15;   // seconds
static const double kMouseGone = 15.0;   // no mouse movement for so long: the mouse may have left the window unnoticed
static const Box kBlock = { 338.0f, 102.0f, 178.0f, 90.0f };
static const Box kBlockAction = { 448.0f, 170.0f, 64.0f, 20.0f };
// the menu of the IR button, just above the CAB section
static const float kMenuX = 150.0f, kMenuW = 360.0f, kMenuBottom = 906.0f, kMenuRowH = 28.0f, kMenuActionH = 34.0f;
static const int kMenuRows = 10;   // IRs shown at once
enum { kOnFiles = 1000000, kOnTone };
// the welcome window (shown before signing in)
static const Box kSplash = { 36.0f, 300.0f, 468.0f, 330.0f };
static const Box kSplashClose = { 470.0f, 306.0f, 28.0f, 28.0f };
static const Box kSplashGo = { 175.0f, 530.0f, 190.0f, 40.0f };
static const Box kSplashLink = { 110.0f, 586.0f, 320.0f, 24.0f };
// the tone details window
static const Box kInfo = { 24.0f, 222.0f, 492.0f, 590.0f };
static const Box kInfoClose = { 482.0f, 228.0f, 28.0f, 28.0f };
static const Box kInfoImage = { 42.0f, 278.0f, 140.0f, 140.0f };
static const float kRowH = 24.0f;   // one IR in the MODEL list
static const int kRows = 8;         // IRs shown at once
static const Box kInfoList = { 42.0f, 518.0f, 456.0f, kRowH * kRows };
static const Box kInfoView = { 42.0f, 762.0f, 160.0f, 34.0f };
static const Box kInfoBrowse = { 210.0f, 762.0f, 166.0f, 34.0f };
static const Box kInfoSignOut = { 384.0f, 762.0f, 114.0f, 34.0f };
static const float kLedX = 493.5f, kLedY = 42.0f, kLedR = 12.0f;

// control ranges (the same as the plugin's)
struct Range { float min, max, def; bool log; };
static const Range kRanges[kParameterCount] = {
    { 0, 100, 50, false }, { -48, 0, -12, false }, { 0, 100, 50, false }, { -48, 0, -12, false },
    { 0, 100, 50, false }, { -48, 0, -12, false }, { 70, 400, 200, true }, { 100, 2000, 800, true },
    { 0, 100, 70, false }, { 0, 1, 0, false }, { 0, 1, 0, false }, { 0, 1, 0, false }, { 0, 1, 0, false },
    { 0, 1, 0, false },
    { 0, 1, 1, false }, { 0, 1, 0, false },   // Cab (on), Low thru Cab (off)
};

static float toNorm(uint32_t p, float v)
{
    const Range& r = kRanges[p];
    float n = r.log ? std::log(v / r.min) / std::log(r.max / r.min) : (v - r.min) / (r.max - r.min);
    return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n);
}

static float fromNorm(uint32_t p, float n)
{
    const Range& r = kRanges[p];
    n = n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n);
    return r.log ? r.min * std::pow(r.max / r.min, n) : r.min + n * (r.max - r.min);
}

class BassPrismUI : public UI
{
public:
    BassPrismUI()
        : UI()   // DPF opens the window at the default size, made bigger on high-resolution screens
    {
        for (uint32_t i = 0; i < kParameterCount; ++i) fValues[i] = kRanges[i].def;

        loadSharedResources();
        fBg = createImageFromMemory(BassPrismArt::bgData, BassPrismArt::bgSize, IMAGE_GENERATE_MIPMAPS);
        fKnob = createImageFromMemory(BassPrismArt::knobData, BassPrismArt::knobSize, IMAGE_GENERATE_MIPMAPS);
        fFoot = createImageFromMemory(BassPrismArt::footData, BassPrismArt::footSize, IMAGE_GENERATE_MIPMAPS);
        fRocker = createImageFromMemory(BassPrismArt::rockerData, BassPrismArt::rockerSize, IMAGE_GENERATE_MIPMAPS);

        fCabOnImg = createImageFromMemory(BassPrismArt::cabonData, BassPrismArt::cabonSize, IMAGE_GENERATE_MIPMAPS);
        fCabLowImg = createImageFromMemory(BassPrismArt::cablowData, BassPrismArt::cablowSize, IMAGE_GENERATE_MIPMAPS);
        fIrDownImg = createImageFromMemory(BassPrismArt::irdownData, BassPrismArt::irdownSize, IMAGE_GENERATE_MIPMAPS);
        fT3kLogo = createImageFromMemory(T3KArt::logoData, T3KArt::logoSize, IMAGE_GENERATE_MIPMAPS);
        fT3kMark = createImageFromMemory(T3KArt::markData, T3KArt::markSize, IMAGE_GENERATE_MIPMAPS);

        // keep the pedal's shape when the window is resized
        setGeometryConstraints(DISTRHO_UI_DEFAULT_WIDTH / 2, DISTRHO_UI_DEFAULT_HEIGHT / 2, true, false);
    }

protected:
    // the plugin (or the music program) changed a control: show it
    void parameterChanged(uint32_t index, float value) override
    {
        if (index < kParameterCount) { fValues[index] = value; repaint(); }
    }

    // the cabinet file changed (a project was opened, or a file was picked)
    void stateChanged(const char* key, const char* value) override
    {
        if (std::strcmp(key, "irfile") != 0) return;
        setCabPath(BassPrismPath::decode(value));
    }

    // the file window was closed: filename is null when it was cancelled
    void uiFileBrowserSelected(const char* filename) override
    {
        if (filename == nullptr) return;
        const std::string picked = filename, copy = T3K::addToLibrary(picked);   // keep a copy, so it stays in the IR menu
        const size_t slash = picked.find_last_of("/\\");
        if (slash != std::string::npos) fPickedDir = picked.substr(0, slash + 1);
        loadCab(copy.empty() ? picked.c_str() : copy.c_str());
    }

    // a few times a second: the TONE3000 link checks for the browser's answer and for finished downloads
    void uiIdle() override
    {
        fT3k.idle();
        const T3K::Link::Phase ph = fT3k.phase();
        if (ph == T3K::Link::kDone) {
            const std::string path = fT3k.resultPath();
            fT3k.clear();
            fShownPhase = T3K::Link::kIdle; fShownMsg.clear();
            loadCab(path.c_str());
            return;
        }
        const std::string msg = fT3k.message();
        if (ph != fShownPhase || msg != fShownMsg) { fShownPhase = ph; fShownMsg = msg; repaint(); }
        fadeBlock();
    }

    void onNanoDisplay() override
    {
        const float s = scale();

        if (fToneImgDirty) {
            fToneImgDirty = false;
            fToneImg.reset();
            if (!fToneImgBytes.empty()) {
                T3K::Picture pic;
                if (T3K::openPicture(fToneImgBytes, pic))     // otherwise the block shows the T3K mark
                    fToneImg.reset(new NanoImage(createImageFromRGBA((uint)pic.width, (uint)pic.height, pic.rgba.data(),
                                                                     IMAGE_GENERATE_MIPMAPS)));
                if (fToneImg && !fToneImg->isValid()) fToneImg.reset();
            }
            fToneImgBytes.clear();
        }

        // the face
        beginPath();
        rect(0, 0, kFaceW * s, kFaceH * s);
        fillPaint(imagePattern(0, 0, kFaceW * s, kFaceH * s, 0, fBg, 1.0f));
        fill();

        // knobs: pick the picture frame that matches the knob's position
        const int frames = BassPrismArt::kKnobFrames, cols = BassPrismArt::kKnobColumns;
        const int rows = (frames + cols - 1) / cols;
        for (const KnobSpot& k : kKnobs) {
            const int fr = (int)std::lround(toNorm(k.param, fValues[k.param]) * (frames - 1));
            const float x = k.x * s, y = k.y * s, sz = k.size * s;
            beginPath();
            rect(x, y, sz, sz);
            fillPaint(imagePattern(x - (fr % cols) * sz, y - (fr / cols) * sz, cols * sz, rows * sz, 0, fKnob, 1.0f));
            fill();
        }

        // the knob under the mouse (or being turned) shows its number in place of its name
        for (const KnobSpot& k : kKnobs) {
            if ((int)k.param == fEdit)
                drawEditBox(s, k);
            else if ((int)k.param == fDrag || ((int)k.param == fHover && fDrag < 0))
                drawValue(s, k);
        }

        // Feed rocker: left picture = DI, right picture = PRE-DRIVEN
        {
            const int fr = fValues[kFeed] > 0.5f ? 1 : 0;
            const float x = kFeedX * s, y = kFeedY * s, w = kFeedW * s, h = kFeedH * s;
            beginPath();
            rect(x, y, w, h);
            fillPaint(imagePattern(x - fr * w, y, 2 * w, h, 0, fRocker, 1.0f));
            fill();
        }

        // footswitch (Bypass)
        {
            const bool active = fValues[kBypass] < 0.5f;
            const int fr = active ? 1 : 0;
            const float x = kFootX * s, y = kFootY * s, sz = kFootSize * s;
            beginPath();
            rect(x, y, sz, sz);
            fillPaint(imagePattern(x - fr * sz, y, 2 * sz, sz, 0, fFoot, 1.0f));
            fill();
        }

        drawLed(s, fValues[kBypass] < 0.5f);

        // mute buttons: lit red when the band is muted
        for (const BandSpot& b : kBands)
            drawMuteButton(s, b.bx * s, b.by * s, fValues[b.param] > 0.5f);

        // CAB section
        drawCabSwitch(s, fCabOnImg, kCabOnX, fValues[kCabOn] > 0.5f);
        drawCabSwitch(s, fCabLowImg, kCabLowX, fValues[kCabLow] > 0.5f);
        if (fIrDown) {
            const float x = (kCabIrX - kCabSize / 2) * s, y = (kCabY - kCabSize / 2) * s, sz = kCabSize * s;
            beginPath();
            rect(x, y, sz, sz);
            fillPaint(imagePattern(x, y, sz, sz, 0, fIrDownImg, 1.0f));
            fill();
        }
        drawCabName(s);

        drawT3kBlock(s);
        if (fWindow == kMenuWindow) drawMenu(s);
        else if (fWindow == kSplashWindow) drawSplash(s);
        else if (fWindow == kInfoWindow) drawInfo(s);
    }

    bool onMouse(const MouseEvent& ev) override
    {
        const float s = scale();
        const float mx = ev.pos.getX() / s, my = ev.pos.getY() / s;
        // a menu or window is open: it takes every click
        if (fWindow != kNoWindow) {
            if (ev.press && ev.button == 1) clickWindow(mx, my);
            return true;
        }
        const bool onIr = onCab(mx, my, kCabIrX, kCabY)
                       || inside(mx, my, kCabNameX - kCabNameW / 2, kCabNameY - 7.0f, kCabNameW, 13.0f);
        // right-click on IR (or on the file name): take the cabinet file out
        if (ev.button == kMouseButtonRight && ev.press && onIr) { loadCab(""); return true; }
        if (ev.button != 1) return false;

        if (!ev.press) {
            if (fIrDown) {   // IR button released: open its menu
                fIrDown = false;
                repaint();
                if (onIr) openMenu();
                return true;
            }
            if (fDrag >= 0) {
                const uint32_t p = (uint32_t)fDrag;
                editParameter(p, false);
                fDrag = -1;
                // a click without moving opens the typing box
                if (!fDragMoved) openEdit(p);
                fHover = knobAt(mx, my);
                repaint();
                return true;
            }
            return false;
        }

        if (fEdit < 0 && clickT3k(mx, my)) return true;

        const int hit = knobAt(mx, my);

        // double-click on a knob: back to its starting value
        if (hit >= 0 && hit == fLastClickParam && ev.time - fLastClickTime < 400) {
            fEdit = -1;
            setValue((uint32_t)hit, kRanges[hit].def, true);
            fLastClickParam = -1;
            return true;
        }

        // typing a number, and clicked somewhere: keep what was typed
        if (fEdit >= 0) {
            commitEdit();
            if (hit < 0) return true;
        }

        if (hit >= 0) {
            fLastClickParam = hit; fLastClickTime = ev.time;
            fDrag = hit; fDragStartY = fDragLastY = my; fDragMoved = false;
            editParameter((uint32_t)hit, true);
            return true;
        }
        fLastClickParam = -1;

        for (const BandSpot& b : kBands) {
            const float r = kMuteRadius + 4.0f;
            if ((mx - b.bx) * (mx - b.bx) + (my - b.by) * (my - b.by) <= r * r) { toggle(b.param); return true; }
        }
        if (onCab(mx, my, kCabOnX, kCabY)) { toggle(kCabOn); return true; }
        if (onCab(mx, my, kCabLowX, kCabY)) { toggle(kCabLow); return true; }
        if (onIr) { fIrDown = true; repaint(); return true; }
        if (inside(mx, my, kFeedHitX, kFeedHitY, kFeedHitW, kFeedHitH)) { toggle(kFeed); return true; }
        if (inside(mx, my, kFootX, kFootY, kFootSize, kFootSize)) { toggle(kBypass); return true; }
        return false;
    }

    // drag up or down to turn a knob; hold Shift (or Ctrl) for fine moves
    bool onMotion(const MotionEvent& ev) override
    {
        fMouseTime = now();
        fOnBlock = fWindow == kNoWindow && fDrag < 0 && kBlock.has(ev.pos.getX() / scale(), ev.pos.getY() / scale());
        if (fWindow == kMenuWindow) {
            const int h = menuAt(ev.pos.getX() / scale(), ev.pos.getY() / scale());
            if (h != fMenuHover) { fMenuHover = h; repaint(); }
        }
        if (fWindow != kNoWindow) return true;
        if (fDrag < 0) {
            // not turning anything: just follow which knob the mouse is over
            const int h = knobAt(ev.pos.getX() / scale(), ev.pos.getY() / scale());
            if (h != fHover) { fHover = h; repaint(); }
            return false;
        }
        const float my = ev.pos.getY() / scale();
        if (!fDragMoved) {
            if (std::fabs(my - fDragStartY) < 3.0f) return true;   // still a click, not a drag
            fDragMoved = true;
            fDragLastY = my;
            return true;
        }
        const float fine = (ev.mod & (kModifierShift | kModifierControl)) ? 0.1f : 1.0f;
        const float n = toNorm(fDrag, fValues[fDrag]) - (my - fDragLastY) / 250.0f * fine;
        fDragLastY = my;
        setValue(fDrag, fromNorm(fDrag, n), false);
        return true;
    }

    // typing a number: digits, minus, dot (or comma); Enter keeps it, Esc cancels, Backspace deletes
    bool onKeyboard(const KeyboardEvent& ev) override
    {
        if (fWindow != kNoWindow && ev.press && ev.key == kKeyEscape) { fWindow = kNoWindow; repaint(); return true; }
        if (fEdit < 0) return false;
        if (!ev.press) return true;
        const uint k = ev.key;
        if (k == kKeyEscape) { fEdit = -1; repaint(); return true; }
        if (k == '\r' || k == '\n' || k == 3) { commitEdit(); return true; }
        if (k == kKeyBackspace || k == kKeyDelete) {
            if (fEditFresh) fEditBuf[0] = 0;
            else if (const size_t n = std::strlen(fEditBuf)) fEditBuf[n - 1] = 0;
            fEditFresh = false;
            repaint();
            return true;
        }
        if ((k >= '0' && k <= '9') || k == '.' || k == ',' || k == '-') {
            if (fEditFresh) { fEditBuf[0] = 0; fEditFresh = false; }
            const size_t n = std::strlen(fEditBuf);
            if (n < sizeof(fEditBuf) - 1) { fEditBuf[n] = (k == ',') ? '.' : (char)k; fEditBuf[n + 1] = 0; }
            repaint();
            return true;
        }
        return true;   // while typing, other keys do nothing here
    }

    // the mouse wheel turns a knob a little; hold Shift (or Ctrl) for very small steps
    bool onScroll(const ScrollEvent& ev) override
    {
        if (fWindow == kMenuWindow) {   // scroll the IR menu
            fMenuTop = std::max(0, std::min(std::max(0, (int)fIrs.size() - kMenuRows), fMenuTop - (ev.delta.getY() > 0 ? 1 : -1)));
            fMenuHover = menuAt(ev.pos.getX() / scale(), ev.pos.getY() / scale());
            repaint();
            return true;
        }
        if (fWindow == kInfoWindow) {   // scroll the MODEL list
            const int maxTop = std::max(0, (int)fTone.models.size() - kRows);
            fListTop = std::max(0, std::min(maxTop, fListTop - (ev.delta.getY() > 0 ? 1 : -1)));
            repaint();
            return true;
        }
        if (fWindow != kNoWindow) return true;
        const float s = scale();
        const float mx = ev.pos.getX() / s, my = ev.pos.getY() / s;
        for (const KnobSpot& k : kKnobs) {
            if (!inside(mx, my, k.x, k.y, k.size, k.size)) continue;
            fHover = (int)k.param;
            const float step = (ev.mod & (kModifierShift | kModifierControl)) ? 0.002f : 0.02f;
            const float n = toNorm(k.param, fValues[k.param]) + (float)ev.delta.getY() * step;
            setValue(k.param, fromNorm(k.param, n), true);
            return true;
        }
        return false;
    }

private:
    float fValues[kParameterCount];
    NanoImage fBg, fKnob, fFoot, fRocker, fCabOnImg, fCabLowImg, fIrDownImg;
    // TONE3000
    T3K::Link fT3k;
    NanoImage fT3kLogo, fT3kMark;              // official TONE3000 logo and T3K mark
    std::unique_ptr<NanoImage> fToneImg;       // the picture of the TONE3000 tone that is loaded
    std::string fToneImgBytes;                 // ...its file, waiting to be turned into a picture
    bool fToneImgDirty = false;
    T3K::ToneInfo fTone;
    std::string fToneModel;                    // the IR (model) of that tone that is loaded
    float fBlockAlpha = 1.0f;                  // how visible the block is (1 = fully, 0 = faded out)
    double fBlockTime = 0, fMouseTime = 0, fFadeTime = 0;   // when the block was last needed, the mouse moved, the fade ran
    bool fOnBlock = false;                     // the mouse is over the block
    bool fToneShown = false;                   // the cabinet file came from TONE3000
    bool fToneMissing = false;                 // ...but it is not on this computer (project from another computer)
    enum { kNoWindow, kMenuWindow, kSplashWindow, kInfoWindow } fWindow = kNoWindow;
    std::vector<T3K::IrItem> fIrs;             // the IRs in the menu of the IR button
    int fMenuTop = 0, fMenuHover = -1;         // first IR shown, and the part under the mouse
    std::string fPickedDir;                    // the folder of the last file picked with "Browse your files"
    int fListTop = 0;                          // first IR shown in the MODEL list
    T3K::Link::Phase fShownPhase = T3K::Link::kIdle;
    std::string fShownMsg;
    std::string fCabPath, fCabLabel = "no IR loaded";   // the cabinet file (full path), and the name shown on the face
    bool fIrDown = false;              // IR button held down
    int fDrag = -1;
    int fHover = -1;   // the knob the mouse is over, or -1
    float fDragStartY = 0.0f;
    bool fDragMoved = false;
    int fEdit = -1;        // the knob whose number is being typed, or -1
    char fEditBuf[12] = {};
    bool fEditFresh = false;   // true until the first key: the first key replaces the old number
    float fDragLastY = 0.0f;
    int fLastClickParam = -1;
    uint fLastClickTime = 0;

    float scale() const { return (float)getWidth() / kFaceW; }

    static bool inside(float x, float y, float rx, float ry, float rw, float rh)
    {
        return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
    }

    static bool onCab(float x, float y, float cx, float cy)
    {
        return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= kCabHitR * kCabHitR;
    }

    void browseCab()
    {
        FileBrowserOptions opts;
        opts.title = "Bass Prism: pick a cabinet IR (.wav)";
        std::string dir;
        const size_t slash = fCabPath.find_last_of("/\\");
        if (!fPickedDir.empty()) dir = fPickedDir;
        else if (slash != std::string::npos && !fToneShown && fCabPath.compare(0, slash, T3K::libraryDir()) != 0) dir = fCabPath.substr(0, slash + 1);
        if (!dir.empty()) opts.startDir = dir.c_str();
        openFileBrowser(opts);
    }

    // send the file to the sound engine ("" = no cabinet) and show its name
    void loadCab(const char* path)
    {
        setState("irfile", BassPrismPath::encode(path).c_str());
        setCabPath(path);
    }

    void setCabPath(const std::string& path)
    {
        fCabPath = path;
        if (path.empty()) fCabLabel = "no IR loaded";
        else {
            const size_t slash = path.find_last_of("/\\");
            fCabLabel = slash == std::string::npos ? path : path.substr(slash + 1);
            FILE* const f = BassPrismPath::openRead(path.c_str());
            char h[12] = {};
            const bool opened = f != nullptr;
            const bool wav = opened && std::fread(h, 1, 12, f) == 12
                          && std::memcmp(h, "RIFF", 4) == 0 && std::memcmp(h + 8, "WAVE", 4) == 0;
            if (opened) std::fclose(f);
            if (!opened) fCabLabel = "IR file not found";
            else if (!wav) fCabLabel = "IR not loaded";
        }
        updateTone();
        repaint();
    }

    // send a new value to the plugin (and the music program, for automation)
    void setValue(uint32_t p, float v, bool wholeGesture)
    {
        if (wholeGesture) editParameter(p, true);
        fValues[p] = v;
        setParameterValue(p, v);
        if (wholeGesture) editParameter(p, false);
        repaint();
    }

    // which knob is at this point of the face (or -1)
    static int knobAt(float x, float y)
    {
        for (const KnobSpot& k : kKnobs) {
            const float cx = k.x + k.size / 2, cy = k.y + k.size / 2, r = k.size / 2;
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) return (int)k.param;
        }
        return -1;
    }

    // the number, written the way people read it: 62 %, -12.0 dB, 250 Hz
    void formatValue(uint32_t p, char* buf, size_t n) const
    {
        const float v = fValues[p];
        switch (p) {
        case kLowLevel: case kMidLevel: case kHighLevel:
            std::snprintf(buf, n, "%.1f dB", std::fabs(v) < 0.05f ? 0.0f : v); break;
        case kLowMidSplit: case kMidHighSplit:
            std::snprintf(buf, n, "%d Hz", (int)std::lround(v)); break;
        default:
            std::snprintf(buf, n, "%d %%", (int)std::lround(v)); break;
        }
    }

    static const char* unitOf(uint32_t p)
    {
        switch (p) {
        case kLowLevel: case kMidLevel: case kHighLevel: return "dB";
        case kLowMidSplit: case kMidHighSplit: return "Hz";
        default: return "%";
        }
    }

    void openEdit(uint32_t p)
    {
        const float v = fValues[p];
        if (p == kLowLevel || p == kMidLevel || p == kHighLevel)
            std::snprintf(fEditBuf, sizeof(fEditBuf), "%.1f", std::fabs(v) < 0.05f ? 0.0f : v);
        else
            std::snprintf(fEditBuf, sizeof(fEditBuf), "%d", (int)std::lround(v));
        fEdit = (int)p;
        fEditFresh = true;
        repaint();
    }

    // use the typed number (kept inside the knob's range); nothing typed = no change
    void commitEdit()
    {
        if (fEdit < 0) return;
        const uint32_t p = (uint32_t)fEdit;
        fEdit = -1;
        char* end = nullptr;
        float v = std::strtof(fEditBuf, &end);
        if (end != fEditBuf) {
            // the Level knobs only go down from 0 dB, so "6" means -6 dB
            if ((p == kLowLevel || p == kMidLevel || p == kHighLevel) && v > 0.0f) v = -v;
            const Range& r = kRanges[p];
            v = v < r.min ? r.min : (v > r.max ? r.max : v);
            setValue(p, v, true);
        }
        repaint();
    }

    // the typing box: sits where the knob's name is printed
    void drawEditBox(float s, const KnobSpot& k)
    {
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(15.0f * s);
        textLetterSpacing(1.0f * s);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        const char* unit = unitOf(k.param);
        Rectangle<float> bn, bu;
        textBounds(0, 0, fEditBuf[0] ? fEditBuf : " ", nullptr, bn);
        textBounds(0, 0, unit, nullptr, bu);
        const float numW = fEditBuf[0] ? bn.getWidth() : 0.0f, gap = 5.0f * s;
        const float total = numW + gap + bu.getWidth();

        const float pw = std::max(total, k.lw * s) + 18.0f * s, ph = 24.0f * s;
        const float px = k.lx * s - pw / 2, py = k.ly * s - ph / 2;
        beginPath();
        roundedRect(px, py, pw, ph, 4.0f * s);
        fillColor(Color(14, 15, 16, 0.96f));
        fill();
        strokeColor(Color(208, 200, 186, 0.55f));
        strokeWidth(1.2f * s);
        stroke();

        const float tx = k.lx * s - total / 2, ty = k.ly * s + 0.5f * s;
        if (fEditFresh && numW > 0) {   // the old number is "selected": the first key replaces it
            beginPath();
            rect(tx - 2.0f * s, ty - 9.0f * s, numW + 4.0f * s, 18.0f * s);
            fillColor(Color(90, 120, 140, 0.75f));
            fill();
        }
        fillColor(Color(235, 228, 214));
        if (fEditBuf[0]) {
            text(tx, ty, fEditBuf, nullptr);
            text(tx + 0.45f * s, ty, fEditBuf, nullptr);
        }
        if (!fEditFresh) {   // typing cursor
            beginPath();
            rect(tx + numW + 1.0f * s, ty - 8.0f * s, 1.5f * s, 16.0f * s);
            fill();
        }
        fillColor(Color(208, 200, 186, 0.6f));
        text(tx + numW + gap, ty, unit, nullptr);
    }

    // cover the printed name with a soft dark patch, and write the number in the same light colour
    void drawValue(float s, const KnobSpot& k)
    {
        char buf[32];
        formatValue(k.param, buf, sizeof(buf));

        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(15.0f * s);
        textLetterSpacing(1.0f * s);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        Rectangle<float> bounds;
        textBounds(0, 0, buf, nullptr, bounds);
        const float tw = std::max(bounds.getWidth(), k.lw * s);

        const float pw = tw + 16.0f * s, ph = 22.0f * s;
        const float px = k.lx * s - pw / 2, py = k.ly * s - ph / 2;
        beginPath();
        rect(px - 6.0f * s, py - 6.0f * s, pw + 12.0f * s, ph + 12.0f * s);
        fillPaint(boxGradient(px, py, pw, ph, 5.0f * s, 6.0f * s, Color(27, 28, 28, 0.97f), Color(27, 28, 28, 0.0f)));
        fill();

        // drawn twice, a hair apart, so it is as bold as the printed names
        fillColor(Color(208, 200, 186));
        text(k.lx * s, k.ly * s + 0.5f * s, buf, nullptr);
        text(k.lx * s + 0.45f * s, k.ly * s + 0.5f * s, buf, nullptr);
    }

    void toggle(uint32_t p) { setValue(p, fValues[p] > 0.5f ? 0.0f : 1.0f, true); }

    void drawLed(float s, bool on)
    {
        const float cx = kLedX * s, cy = kLedY * s, r = kLedR * s;
        if (on) {
            beginPath();
            circle(cx, cy, r * 2.2f);
            fillPaint(radialGradient(cx, cy, r * 0.6f, r * 2.2f, Color(40, 200, 235, 0.45f), Color(40, 200, 235, 0.0f)));
            fill();
            beginPath();
            circle(cx, cy, r);
            fillPaint(radialGradient(cx - r * 0.16f, cy - r * 0.24f, r * 0.1f, r, Color(244, 255, 255), Color(25, 184, 208)));
            fill();
        } else {
            beginPath();
            circle(cx, cy, r);
            fillPaint(radialGradient(cx - r * 0.08f, cy - r * 0.12f, r * 0.1f, r, Color(59, 109, 118), Color(11, 29, 36)));
            fill();
            strokeColor(Color(38, 78, 86, 0.78f));
            strokeWidth(2.5f * s);
            stroke();
        }
    }

    // glass switch: left half of the picture = off, right half = on
    void drawCabSwitch(float s, const NanoImage& img, float cx, bool on)
    {
        const float x = (cx - kCabSize / 2) * s, y = (kCabY - kCabSize / 2) * s, sz = kCabSize * s;
        beginPath();
        rect(x, y, sz, sz);
        fillPaint(imagePattern(x - (on ? sz : 0.0f), y, 2 * sz, sz, 0, img, 1.0f));
        fill();
    }

    // the file name, printed on the plate under CAB; a long name is cut with "..."
    void drawCabName(float s)
    {
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(10.5f * s);
        textLetterSpacing(0.0f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        std::string t = fCabLabel;
        Rectangle<float> b;
        textBounds(0, 0, t.c_str(), nullptr, b);
        bool cut = false;
        while (b.getWidth() > kCabNameW * s && !t.empty()) {
            // drop one whole letter (an accented letter takes more than one byte)
            do { const unsigned char c = (unsigned char)t.back(); t.pop_back(); if ((c & 0xC0) != 0x80) break; } while (!t.empty());
            cut = true;
            textBounds(0, 0, (t + "...").c_str(), nullptr, b);
        }
        if (cut) t += "...";
        fillColor(Color(0, 0, 0, 0.9f));
        text(kCabNameX * s, (kCabNameY + 0.9f) * s, t.c_str(), nullptr);
        fillColor(Color(196, 184, 160));
        text(kCabNameX * s, kCabNameY * s, t.c_str(), nullptr);
    }

    void drawMuteButton(float s, float cx, float cy, bool muted)
    {
        const float r = kMuteRadius * s;
        if (muted) {
            beginPath();
            circle(cx, cy, r * 2.0f);
            fillPaint(radialGradient(cx, cy, r * 0.5f, r * 2.0f, Color(255, 60, 40, 0.5f), Color(255, 60, 40, 0.0f)));
            fill();
        }
        beginPath();
        circle(cx, cy, r);
        if (muted)
            fillPaint(radialGradient(cx - r * 0.2f, cy - r * 0.3f, r * 0.1f, r, Color(255, 170, 150), Color(200, 30, 15)));
        else
            fillPaint(radialGradient(cx - r * 0.2f, cy - r * 0.3f, r * 0.1f, r, Color(70, 72, 78), Color(16, 17, 20)));
        fill();
        strokeColor(Color(0, 0, 0, 0.7f));
        strokeWidth(1.5f * s);
        stroke();
        beginPath();
        circle(cx, cy, r + 1.8f * s);
        strokeColor(Color(150, 130, 105, 0.45f));
        strokeWidth(1.0f * s);
        stroke();

        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(11.0f * s);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(muted ? Color(255, 255, 255) : Color(200, 194, 180, 0.85f));
        text(cx, cy + 0.5f * s, "M", nullptr);
    }

    // ---------------------------------------------------------------- TONE3000

    // the cabinet file changed: is it an IR from TONE3000? Then read what we know about its tone.
    void updateTone()
    {
        std::string toneId, modelId;
        fToneShown = !fCabPath.empty() && T3K::parseIrPath(fCabPath, toneId, modelId);
        if (!fToneShown) return;
        showBlock();
        fToneModel = modelId;
        fToneMissing = !T3K::fileExists(fCabPath);
        if (!T3K::loadTone(toneId, fTone)) {   // a project from another computer: only the numbers are known
            fTone = T3K::ToneInfo();
            fTone.id = toneId;
        }
        // the picture is made at the next drawing (pictures can only be made while the face is drawing)
        fToneImgBytes.clear();
        if (fTone.imagePath.empty() || !T3K::readFile(fTone.imagePath, fToneImgBytes, 16u << 20)) fToneImgBytes.clear();
        fToneImgDirty = true;
        const std::string name = modelName();
        if (!name.empty() && !fToneMissing) fCabLabel = name;
        fListTop = 0;
        for (size_t i = 0; i < fTone.models.size(); ++i)
            if (fTone.models[i].first == fToneModel) fListTop = std::max(0, std::min((int)i - 3, (int)fTone.models.size() - kRows));
    }

    std::string modelName() const
    {
        for (const auto& m : fTone.models) if (m.first == fToneModel) return m.second;
        return std::string();
    }

    std::string toneTitle() const { return fTone.title.empty() ? std::string("TONE3000 tone") : fTone.title; }

    static double now()   // seconds
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    void showBlock() { fBlockAlpha = 1.0f; fBlockTime = now(); }

    // the block of a loaded IR fades out when nobody looks at it. Messages never fade: they need an answer
    void fadeBlock()
    {
        const double t = now(), dt = t - fFadeTime;
        fFadeTime = t;
        if (!fToneShown || dt > 1.0) return;
        const bool hover = fOnBlock && t - fMouseTime < kMouseGone;
        if (hover || fToneMissing || fWindow == kInfoWindow || fShownPhase != T3K::Link::kIdle) fBlockTime = t;
        const bool show = t - fBlockTime < kBlockStay;
        const float a = show ? std::min(1.0f, fBlockAlpha + (float)(dt / kBlockFadeIn))
                             : std::max(0.0f, fBlockAlpha - (float)(dt / kBlockFadeOut));
        if (a != fBlockAlpha) { fBlockAlpha = a; repaint(); }
    }

    bool linkBusy() const
    {
        const T3K::Link::Phase ph = fT3k.phase();
        return ph == T3K::Link::kBrowser || ph == T3K::Link::kWorking;
    }

    void startBrowse()
    {
        if (fT3k.phase() == T3K::Link::kBrowser) fT3k.cancel();   // open the browser again
        if (!T3K::signedIn()) {   // welcome window first
            if (!linkBusy()) fT3k.clear();   // an old problem does not matter any more
            fWindow = kSplashWindow; fHover = -1;
            repaint();
            return;
        }
        fT3k.clear();
        fT3k.browse();
        repaint();
    }

    // clicks on the TONE3000 block; true = handled
    bool clickT3k(float x, float y)
    {
        const T3K::Link::Phase ph = fT3k.phase();
        const bool status = ph == T3K::Link::kBrowser || ph == T3K::Link::kWorking
                         || (ph == T3K::Link::kFailed && !fT3k.message().empty());
        if (status && kBlock.has(x, y)) {
            if (kBlockAction.has(x, y)) {
                if (ph == T3K::Link::kFailed) fT3k.clear(); else fT3k.cancel();
                repaint();
            }
            return true;
        }
        if (!status && fToneShown && kBlock.has(x, y)) {
            if (fBlockAlpha < 0.5f) { showBlock(); repaint(); return true; }   // faded out: only bring it back
            if (fToneMissing) { fT3k.clear(); fT3k.load(fTone.id, fToneModel); }   // get it again
            else { fWindow = kInfoWindow; fHover = -1; }
            repaint();
            return true;
        }
        return false;
    }

    void clickWindow(float x, float y)
    {
        if (fWindow == kMenuWindow) { clickMenu(x, y); return; }
        if (fWindow == kSplashWindow) {
            if (kSplashClose.has(x, y)) fWindow = kNoWindow;
            else if (kSplashGo.has(x, y)) {
                fT3k.clear();
                fT3k.browse();
                if (fT3k.phase() != T3K::Link::kFailed) fWindow = kNoWindow;   // a problem is shown right here, above the button
            }
            else if (kSplashLink.has(x, y)) T3K::openInBrowser(T3K::kSite);
            else if (!kSplash.has(x, y)) fWindow = kNoWindow;
            repaint();
            return;
        }
        if (kInfoClose.has(x, y) || !kInfo.has(x, y)) { fWindow = kNoWindow; repaint(); return; }
        if (kInfoView.has(x, y)) {
            const std::string url = fTone.url.compare(0, 8, "https://") == 0 ? fTone.url : std::string(T3K::kSite);
            T3K::openInBrowser(url);
            return;
        }
        if (kInfoBrowse.has(x, y)) { fWindow = kNoWindow; startBrowse(); return; }
        if (kInfoSignOut.has(x, y) && T3K::signedIn()) { T3K::signOut(); repaint(); return; }
        if (kInfoList.has(x, y) && !linkBusy()) {
            const int row = fListTop + (int)((y - kInfoList.y) / kRowH);
            if (row >= 0 && row < (int)fTone.models.size() && fTone.models[(size_t)row].first != fToneModel) {
                fT3k.clear();
                fT3k.load(fTone.id, fTone.models[(size_t)row].first);
                repaint();
            }
        }
    }

    // a text cut with "..." to fit maxW (with the font already set)
    std::string fitText(const std::string& in, float maxW)
    {
        std::string t = in;
        Rectangle<float> b;
        textBounds(0, 0, t.c_str(), nullptr, b);
        bool cut = false;
        while (b.getWidth() > maxW && !t.empty()) {
            do { const unsigned char c = (unsigned char)t.back(); t.pop_back(); if ((c & 0xC0) != 0x80) break; } while (!t.empty());
            cut = true;
            textBounds(0, 0, (t + "\xE2\x80\xA6").c_str(), nullptr, b);
        }
        return cut ? t + "\xE2\x80\xA6" : t;
    }

    void label(float s, float x, float y, const std::string& t, float size, const Color& c, int align, float maxW)
    {
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(size * s);
        textLetterSpacing(0.0f);
        textAlign(align | ALIGN_MIDDLE);
        fillColor(c);
        const std::string f = fitText(t, maxW * s);
        text(x * s, y * s, f.c_str(), nullptr);
    }

    // a picture fitted inside a box, keeping its shape (align: 0 left, 1 centre, 2 right); returns its width
    float drawFitted(const NanoImage& img, float x, float y, float w, float h, int align)
    {
        const Size<uint> sz = img.getSize();
        if (!img.isValid() || sz.getWidth() == 0 || sz.getHeight() == 0) return 0.0f;
        const float k = std::min(w / sz.getWidth(), h / sz.getHeight());
        const float dw = sz.getWidth() * k, dh = sz.getHeight() * k;
        const float dx = align == 1 ? x + (w - dw) / 2 : align == 2 ? x + w - dw : x, dy = y + (h - dh) / 2;
        beginPath();
        rect(dx, dy, dw, dh);
        fillPaint(imagePattern(dx, dy, dw, dh, 0, img, 1.0f));
        fill();
        return dw;
    }

    // the T3K mark (official file), h tall; returns its width. A plain stand-in only if the file is missing.
    float drawMark(float s, float x, float y, float h)
    {
        if (fT3kMark.isValid()) return drawFitted(fT3kMark, x * s, y * s, h * 3.0f * s, h * s, 0) / s;
        label(s, x, y + h / 2, "T3K", h * 0.9f, Color(250, 220, 60), ALIGN_LEFT, h * 3.0f);
        return h * 2.0f;
    }

    float drawLogo(float s, float x, float y, float h, int align, float maxW)
    {
        if (fT3kLogo.isValid()) return drawFitted(fT3kLogo, x * s, y * s, maxW * s, h * s, align) / s;
        label(s, align == 1 ? x + maxW / 2 : x, y + h / 2, "TONE3000", h * 0.9f, Color(250, 220, 60), align == 1 ? ALIGN_CENTER : ALIGN_LEFT, maxW);
        return h * 5.0f;
    }

    void panel(float s, const Box& b, float radius, float alpha)
    {
        beginPath();
        roundedRect(b.x * s, b.y * s, b.w * s, b.h * s, radius * s);
        fillColor(Color(16, 16, 18, alpha));
        fill();
        strokeColor(Color(200, 182, 148, 0.45f));
        strokeWidth(1.0f * s);
        stroke();
    }

    void button(float s, const Box& b, const char* t, bool strong)
    {
        beginPath();
        roundedRect(b.x * s, b.y * s, b.w * s, b.h * s, b.h / 2 * s);
        fillColor(strong ? Color(232, 222, 200, 0.95f) : Color(30, 30, 33, 0.95f));
        fill();
        strokeColor(Color(200, 182, 148, strong ? 0.9f : 0.55f));
        strokeWidth(1.0f * s);
        stroke();
        label(s, b.x + b.w / 2, b.y + b.h / 2 + 0.5f, t, strong ? 14.0f : 12.0f, strong ? Color(20, 20, 22) : Color(232, 222, 200), ALIGN_CENTER, b.w - 10.0f);
    }

    void closeCross(float s, const Box& b)
    {
        const float cx = (b.x + b.w / 2) * s, cy = (b.y + b.h / 2) * s, r = 6.0f * s;
        beginPath();
        moveTo(cx - r, cy - r); lineTo(cx + r, cy + r);
        moveTo(cx + r, cy - r); lineTo(cx - r, cy + r);
        strokeColor(Color(232, 222, 200, 0.85f));
        strokeWidth(1.6f * s);
        stroke();
    }

    // the tone picture, filling a rounded square (a dark square with the T3K mark if there is no picture)
    void tonePicture(float s, const Box& b)
    {
        beginPath();
        roundedRect(b.x * s, b.y * s, b.w * s, b.h * s, 4.0f * s);
        if (fToneImg && fToneImg->isValid()) {
            const Size<uint> sz = fToneImg->getSize();
            const float k = std::max(b.w / sz.getWidth(), b.h / sz.getHeight());
            const float dw = sz.getWidth() * k, dh = sz.getHeight() * k;
            fillPaint(imagePattern((b.x + (b.w - dw) / 2) * s, (b.y + (b.h - dh) / 2) * s, dw * s, dh * s, 0, *fToneImg, 1.0f));
            fill();
        } else {
            fillColor(Color(38, 38, 42));
            fill();
            const float h = b.h * 0.22f;
            drawMark(s, b.x + (b.w - h * 2.9f) / 2, b.y + (b.h - h) / 2, h);
        }
    }

    // the menu of the IR button: the IRs on this computer, then "Browse your files" and "Browse TONE3000"
    int menuRows() const { return std::max(1, std::min(kMenuRows, (int)fIrs.size())); }
    Box menuBox() const { const float h = menuRows() * kMenuRowH + 2 * kMenuActionH + 20.0f; return { kMenuX, kMenuBottom - h, kMenuW, h }; }
    Box menuList() const { const Box b = menuBox(); return { b.x + 6.0f, b.y + 6.0f, b.w - 12.0f, menuRows() * kMenuRowH }; }
    Box menuFiles() const { const Box l = menuList(); return { l.x, l.y + l.h + 8.0f, l.w, kMenuActionH }; }
    Box menuTone() const { const Box f = menuFiles(); return { f.x, f.y + f.h, f.w, kMenuActionH }; }

    // the part of the menu at this point: 0, 1, 2... = an IR, kOnFiles, kOnTone, or -1
    int menuAt(float x, float y) const
    {
        if (menuFiles().has(x, y)) return kOnFiles;
        if (menuTone().has(x, y)) return kOnTone;
        const Box l = menuList();
        if (!l.has(x, y)) return -1;
        const int i = fMenuTop + (int)((y - l.y) / kMenuRowH);
        return i < (int)fIrs.size() ? i : -1;
    }

    void openMenu()
    {
        fIrs = T3K::listIrs();
        fMenuTop = 0;
        for (size_t i = 0; i < fIrs.size(); ++i)
            if (fIrs[i].path == fCabPath) fMenuTop = (int)i - kMenuRows / 2;
        fMenuTop = std::max(0, std::min(fMenuTop, (int)fIrs.size() - kMenuRows));
        fMenuHover = -1;
        fHover = -1;
        fWindow = kMenuWindow;
        repaint();
    }

    void clickMenu(float x, float y)
    {
        const int at = menuAt(x, y);
        if (at < 0 && menuBox().has(x, y)) return;   // between the rows
        fWindow = kNoWindow;
        repaint();
        if (at == kOnFiles) browseCab();
        else if (at == kOnTone) startBrowse();
        else if (at >= 0) { const std::string path = fIrs[(size_t)at].path; loadCab(path.c_str()); }
    }

    void menuHighlight(float s, const Box& b, float alpha)
    {
        beginPath();
        roundedRect(b.x * s, (b.y + 1.0f) * s, b.w * s, (b.h - 2.0f) * s, 4.0f * s);
        fillColor(Color(200, 182, 148, alpha));
        fill();
    }

    void drawMenu(float s)
    {
        panel(s, menuBox(), 8.0f, 0.97f);
        const Box l = menuList(), f = menuFiles(), t = menuTone();
        const int count = (int)fIrs.size();
        const bool scrolls = count > kMenuRows;
        if (count == 0) label(s, l.x + 10.0f, l.y + l.h / 2, "No IRs yet", 13.5f, Color(150, 144, 132), ALIGN_LEFT, l.w - 20.0f);
        for (int r = 0; r < kMenuRows && fMenuTop + r < count; ++r) {
            const int i = fMenuTop + r;
            const T3K::IrItem& it = fIrs[(size_t)i];
            const bool cur = it.path == fCabPath;
            const Box row = { l.x, l.y + r * kMenuRowH, l.w - (scrolls ? 10.0f : 0.0f), kMenuRowH };
            if (cur || fMenuHover == i) menuHighlight(s, row, cur ? 0.28f : 0.14f);
            const float my = row.y + row.h / 2 + 0.5f;
            const bool own = it.tone.empty();
            label(s, row.x + 10.0f, my, it.name, 13.5f, cur ? Color(250, 242, 224) : Color(222, 214, 198), ALIGN_LEFT,
                  own ? row.w - 20.0f : row.w * 0.5f - 14.0f);
            if (!own) label(s, row.x + row.w - 10.0f, my, it.tone, 11.5f, Color(170, 160, 142), ALIGN_RIGHT, row.w * 0.5f - 10.0f);
        }
        if (scrolls) {   // where we are in the list
            const float h = l.h * kMenuRows / count, y = l.y + (l.h - h) * fMenuTop / (count - kMenuRows);
            beginPath();
            roundedRect((l.x + l.w - 6.0f) * s, y * s, 4.0f * s, h * s, 2.0f * s);
            fillColor(Color(200, 182, 148, 0.5f));
            fill();
        }
        beginPath();
        rect(l.x * s, (f.y - 4.5f) * s, l.w * s, 1.0f * s);
        fillColor(Color(200, 182, 148, 0.35f));
        fill();
        if (fMenuHover == kOnFiles) menuHighlight(s, f, 0.14f);
        if (fMenuHover == kOnTone) menuHighlight(s, t, 0.14f);
        label(s, f.x + 10.0f, f.y + f.h / 2 + 0.5f, "Browse your files...", 14.0f, Color(240, 232, 214), ALIGN_LEFT, f.w - 20.0f);
        label(s, t.x + 10.0f, t.y + t.h / 2 + 0.5f, "Browse TONE3000", 14.0f, Color(240, 232, 214), ALIGN_LEFT, t.w - 70.0f);
        drawMark(s, t.x + t.w - 10.0f - 13.0f * 2.94f, t.y + (t.h - 13.0f) / 2, 13.0f);
    }

    // a text on several lines
    void paragraph(float s, float x, float y, float w, const std::string& t, float size, float lineHeight, const Color& c, int align)
    {
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        fontSize(size * s);
        textLetterSpacing(0.0f);
        textLineHeight(lineHeight);
        textAlign(align | ALIGN_TOP);
        fillColor(c);
        textBox(x * s, y * s, w * s, t.c_str(), nullptr);
    }

    std::string toneKind() const
    {
        return fTone.gear + (fTone.gear.empty() || fTone.format.empty() ? "" : " \xC2\xB7 ") + fTone.format;
    }

    // above the blue beam: what the link is doing, or the TONE3000 IR that is loaded
    void drawT3kBlock(float s)
    {
        const T3K::Link::Phase ph = fT3k.phase();
        const std::string msg = fT3k.message();
        const Box& b = kBlock;
        if (linkBusy() || (ph == T3K::Link::kFailed && !msg.empty())) {
            panel(s, b, 6.0f, 0.92f);
            paragraph(s, b.x + 10.0f, b.y + 9.0f, b.w - 20.0f, ph == T3K::Link::kWorking ? msg + "..." : msg, 12.0f, 1.2f,
                      ph == T3K::Link::kFailed ? Color(240, 170, 140) : Color(232, 222, 200), ALIGN_LEFT);
            label(s, kBlockAction.x + kBlockAction.w - 5.0f, kBlockAction.y + kBlockAction.h / 2, ph == T3K::Link::kFailed ? "OK" : "CANCEL",
                  12.0f, Color(220, 200, 160), ALIGN_RIGHT, kBlockAction.w);
            return;
        }
        if (!fToneShown || fBlockAlpha <= 0.0f) return;
        save();
        globalAlpha(fBlockAlpha);
        drawToneBlock(s);
        restore();
    }

    void drawToneBlock(float s)
    {
        const Box& b = kBlock;
        panel(s, b, 6.0f, 0.9f);
        const Box pic = { b.x + 7.0f, b.y + 7.0f, 48.0f, 48.0f };
        tonePicture(s, pic);
        const float tx = pic.x + pic.w + 8.0f, tw = b.x + b.w - tx - 7.0f, lx = pic.x, lw = b.w - 14.0f;
        drawMark(s, tx, b.y + 8.0f, 10.0f);   // this IR comes from TONE3000
        label(s, tx, b.y + 30.0f, toneTitle(), 12.5f, Color(240, 232, 214), ALIGN_LEFT, tw);
        label(s, tx, b.y + 47.0f, toneKind(), 11.0f, Color(200, 182, 148), ALIGN_LEFT, tw);
        if (fToneMissing) {
            label(s, lx, b.y + 67.0f, "Not on this computer:", 11.0f, Color(240, 170, 140), ALIGN_LEFT, lw);
            label(s, lx, b.y + 81.0f, "click to get it", 11.0f, Color(240, 170, 140), ALIGN_LEFT, lw);
            return;
        }
        if (!fTone.creator.empty()) label(s, lx, b.y + 67.0f, "by " + fTone.creator, 11.0f, Color(214, 206, 190), ALIGN_LEFT, lw);
        label(s, lx, b.y + 81.0f, "Details and more IRs \xE2\x80\xBA", 11.0f, Color(180, 172, 158), ALIGN_LEFT, lw);
    }

    void scrim(float s)
    {
        beginPath();
        rect(0, 0, kFaceW * s, kFaceH * s);
        fillColor(Color(0, 0, 0, 0.62f));
        fill();
    }

    // the welcome window, shown before the first sign-in (TONE3000's partnership screen)
    void drawSplash(float s)
    {
        scrim(s);
        const Box& b = kSplash;
        panel(s, b, 8.0f, 0.97f);
        closeCross(s, kSplashClose);
        const float cx = b.x + b.w / 2, rowY = b.y + 62.0f;
        label(s, cx - 18.0f, rowY, "BASS PRISM", 22.0f, Color(232, 222, 200), ALIGN_RIGHT, 190.0f);
        label(s, cx, rowY, "\xC3\x97", 18.0f, Color(200, 182, 148), ALIGN_CENTER, 20.0f);
        drawLogo(s, cx + 18.0f, rowY - 13.0f, 26.0f, 0, 190.0f);
        paragraph(s, b.x + 34.0f, b.y + 104.0f, b.w - 68.0f,
                  "Bass Prism has partnered with TONE3000 to give you access to a huge library of cabinet IRs, "
                  "shared by players around the world. Sign in on TONE3000, pick a cabinet, and it loads straight "
                  "into the pedal.", 15.0f, 1.35f, Color(226, 218, 200), ALIGN_CENTER);
        if (fT3k.phase() == T3K::Link::kFailed)
            paragraph(s, b.x + 34.0f, kSplashGo.y - 38.0f, b.w - 68.0f, fT3k.message(), 12.5f, 1.2f, Color(240, 170, 140), ALIGN_CENTER);
        button(s, kSplashGo, "CONTINUE", true);
        label(s, cx, kSplashLink.y + kSplashLink.h / 2, "Powered by TONE3000  \xC2\xB7  tone3000.com", 12.5f,
              Color(200, 182, 148, 0.9f), ALIGN_CENTER, kSplashLink.w);
    }

    // the tone details window: picture, name, kind, creator, licence, description, and the MODEL list to switch IRs
    void drawInfo(float s)
    {
        scrim(s);
        const Box& b = kInfo;
        panel(s, b, 8.0f, 0.97f);
        closeCross(s, kInfoClose);
        drawLogo(s, kInfoImage.x, b.y + 18.0f, 24.0f, 0, 200.0f);
        tonePicture(s, kInfoImage);

        const float x = kInfoImage.x + kInfoImage.w + 16.0f, w = kInfoList.x + kInfoList.w - x;
        label(s, x, 294.0f, toneTitle(), 18.0f, Color(240, 232, 214), ALIGN_LEFT, w);
        label(s, x, 322.0f, toneKind(), 14.0f, Color(200, 182, 148), ALIGN_LEFT, w);
        if (!fTone.creator.empty()) label(s, x, 346.0f, "by " + fTone.creator, 14.0f, Color(226, 218, 200), ALIGN_LEFT, w);
        if (!fTone.license.empty()) label(s, x, 370.0f, "Licence: " + T3K::formatLabel(fTone.license), 13.0f, Color(180, 172, 158), ALIGN_LEFT, w);
        if (!fTone.description.empty()) {
            save();
            scissor(kInfoList.x * s, 428.0f * s, kInfoList.w * s, 50.0f * s);   // at most three lines
            paragraph(s, kInfoList.x, 429.0f, kInfoList.w, fTone.description, 13.0f, 1.1f, Color(200, 194, 182), ALIGN_LEFT);
            restore();
        }

        // MODEL: every IR of this tone; click one to load it
        const Box& l = kInfoList;
        const int count = (int)fTone.models.size();
        label(s, l.x, l.y - 13.0f, "MODEL", 13.0f, Color(200, 182, 148), ALIGN_LEFT, 100.0f);
        if (count > kRows)
            label(s, l.x + l.w, l.y - 13.0f, std::to_string(count) + " IRs: scroll for more", 12.0f, Color(180, 172, 158), ALIGN_RIGHT, 260.0f);
        beginPath();
        rect(l.x * s, l.y * s, l.w * s, l.h * s);
        fillColor(Color(8, 8, 9, 0.9f));
        fill();
        strokeColor(Color(200, 182, 148, 0.3f));
        strokeWidth(1.0f * s);
        stroke();
        for (int r = 0; r < kRows && fListTop + r < count; ++r) {
            const int i = fListTop + r;
            const bool cur = fTone.models[(size_t)i].first == fToneModel;
            const float ry = l.y + r * kRowH;
            if (cur) {
                beginPath();
                rect((l.x + 1.0f) * s, (ry + 1.0f) * s, (l.w - 2.0f) * s, (kRowH - 2.0f) * s);
                fillColor(Color(200, 182, 148, 0.25f));
                fill();
            }
            const std::string& name = fTone.models[(size_t)i].second;
            label(s, l.x + 10.0f, ry + kRowH / 2 + 0.5f, name.empty() ? "IR " + std::to_string(i + 1) : name, 13.5f,
                  cur ? Color(250, 242, 224) : Color(214, 206, 190), ALIGN_LEFT, l.w - 20.0f);
        }

        // what the link is doing (a new IR on its way, or a problem)
        const std::string msg = fT3k.message();
        if (!msg.empty())
            label(s, l.x, l.y + l.h + 24.0f, msg, 13.0f,
                  fT3k.phase() == T3K::Link::kFailed ? Color(240, 170, 140) : Color(226, 218, 200), ALIGN_LEFT, l.w);

        button(s, kInfoView, "VIEW ON TONE3000", false);
        button(s, kInfoBrowse, "BROWSE TONE3000", false);
        if (T3K::signedIn()) button(s, kInfoSignOut, "SIGN OUT", false);
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassPrismUI)
};

UI* createUI()
{
    return new BassPrismUI();
}

END_NAMESPACE_DISTRHO
