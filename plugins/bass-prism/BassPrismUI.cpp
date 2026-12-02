// Bass Prism pedal face for the desktop plugin.
// It draws the same pictures as the MOD pedal face, and only moves the plugin's controls:
// it never touches the sound engine.
#include "DistrhoUI.hpp"
#include "BassPrismArt.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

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
static const float kLedX = 493.5f, kLedY = 42.0f, kLedR = 12.0f;

// control ranges (the same as the plugin's)
struct Range { float min, max, def; bool log; };
static const Range kRanges[kParameterCount] = {
    { 0, 100, 50, false }, { -48, 0, -12, false }, { 0, 100, 50, false }, { -48, 0, -12, false },
    { 0, 100, 50, false }, { -48, 0, -12, false }, { 70, 400, 200, true }, { 100, 2000, 800, true },
    { 0, 100, 70, false }, { 0, 1, 0, false }, { 0, 1, 0, false }, { 0, 1, 0, false }, { 0, 1, 0, false },
    { 0, 1, 0, false },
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
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT)
    {
        for (uint32_t i = 0; i < kParameterCount; ++i) fValues[i] = kRanges[i].def;

        loadSharedResources();
        fBg = createImageFromMemory(BassPrismArt::bgData, BassPrismArt::bgSize, IMAGE_GENERATE_MIPMAPS);
        fKnob = createImageFromMemory(BassPrismArt::knobData, BassPrismArt::knobSize, IMAGE_GENERATE_MIPMAPS);
        fFoot = createImageFromMemory(BassPrismArt::footData, BassPrismArt::footSize, IMAGE_GENERATE_MIPMAPS);
        fRocker = createImageFromMemory(BassPrismArt::rockerData, BassPrismArt::rockerSize, IMAGE_GENERATE_MIPMAPS);

        // bigger on high-resolution screens; keep the pedal's shape when the window is resized
        const double sf = getScaleFactor();
        if (d_isNotEqual(sf, 1.0))
            setSize(DISTRHO_UI_DEFAULT_WIDTH * sf, DISTRHO_UI_DEFAULT_HEIGHT * sf);
        setGeometryConstraints(DISTRHO_UI_DEFAULT_WIDTH / 2, DISTRHO_UI_DEFAULT_HEIGHT / 2, true, false);
    }

protected:
    // the plugin (or the music program) changed a control: show it
    void parameterChanged(uint32_t index, float value) override
    {
        if (index < kParameterCount) { fValues[index] = value; repaint(); }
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
        for (const KnobSpot& k : kKnobs)
            if ((int)k.param == fDrag || ((int)k.param == fHover && fDrag < 0))
                drawValue(s, k);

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
    }

    bool onMouse(const MouseEvent& ev) override
    {
        if (ev.button != 1) return false;
        const float s = scale();
        const float mx = ev.pos.getX() / s, my = ev.pos.getY() / s;

        if (!ev.press) {
            if (fDrag >= 0) {
                editParameter(fDrag, false);
                fDrag = -1;
                fHover = knobAt(mx, my);
                repaint();
                return true;
            }
            return false;
        }

        for (const KnobSpot& k : kKnobs) {
            const float cx = k.x + k.size / 2, cy = k.y + k.size / 2, r = k.size / 2;
            if ((mx - cx) * (mx - cx) + (my - cy) * (my - cy) > r * r) continue;
            // double-click: back to the starting value
            if ((int)k.param == fLastClickParam && ev.time - fLastClickTime < 400) {
                setValue(k.param, kRanges[k.param].def, true);
                fLastClickParam = -1;
                return true;
            }
            fLastClickParam = (int)k.param; fLastClickTime = ev.time;
            fDrag = (int)k.param; fDragLastY = my;
            editParameter(k.param, true);
            return true;
        }
        fLastClickParam = -1;

        for (const BandSpot& b : kBands) {
            const float r = kMuteRadius + 4.0f;
            if ((mx - b.bx) * (mx - b.bx) + (my - b.by) * (my - b.by) <= r * r) { toggle(b.param); return true; }
        }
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
        const float fine = (ev.mod & (kModifierShift | kModifierControl)) ? 0.1f : 1.0f;
        const float n = toNorm(fDrag, fValues[fDrag]) - (my - fDragLastY) / 250.0f * fine;
        fDragLastY = my;
        setValue(fDrag, fromNorm(fDrag, n), false);
        return true;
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
    NanoImage fBg, fKnob, fFoot, fRocker;
    int fDrag = -1;
    int fHover = -1;   // the knob the mouse is over, or -1
    float fDragLastY = 0.0f;
    int fLastClickParam = -1;
    uint fLastClickTime = 0;

    float scale() const { return (float)getWidth() / kFaceW; }

    static bool inside(float x, float y, float rx, float ry, float rw, float rh)
    {
        return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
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
