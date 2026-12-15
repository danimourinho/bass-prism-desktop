// Bass Prism pedal face for the desktop plugin.
// It draws the same pictures as the MOD pedal face, and only moves the plugin's controls:
// it never touches the sound engine.
#include "DistrhoUI.hpp"
#include "BassPrismArt.hpp"
#include "BassPrismPath.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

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
        loadCab(filename);
    }

    void onNanoDisplay() override
    {
        const float s = scale();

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
    }

    bool onMouse(const MouseEvent& ev) override
    {
        const float s = scale();
        const float mx = ev.pos.getX() / s, my = ev.pos.getY() / s;
        const bool onIr = onCab(mx, my, kCabIrX, kCabY)
                       || inside(mx, my, kCabNameX - kCabNameW / 2, kCabNameY - 7.0f, kCabNameW, 13.0f);
        // right-click on IR (or on the file name): take the cabinet file out
        if (ev.button == kMouseButtonRight && ev.press && onIr) { loadCab(""); return true; }
        if (ev.button != 1) return false;

        if (!ev.press) {
            if (fIrDown) {   // IR button released: open the file window
                fIrDown = false;
                repaint();
                if (onIr) browseCab();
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
        if (slash != std::string::npos) { dir = fCabPath.substr(0, slash + 1); opts.startDir = dir.c_str(); }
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

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassPrismUI)
};

UI* createUI()
{
    return new BassPrismUI();
}

END_NAMESPACE_DISTRHO
