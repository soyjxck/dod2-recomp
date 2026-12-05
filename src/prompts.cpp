// Drakengard 2 (SLUS-21373): button prompts that match the device in use.
//
// The game draws thirteen button icons: circle, triangle, square, cross,
// START and SELECT (32x22), L1, L2, R1, R2, L3, R3 and the directional
// buttons (48x30), and over each of those four directions a red mark (8x10
// or 16x8) when it can be used. They are textures of sixteen colours in its
// interface pack, each stored as a ready-made GS upload followed by one for
// its palette, and the pack is loaded as it is. An icon is uploaded afresh
// every time it is drawn, so new pixels and a new palette written over the
// copy in memory show at once and can change while the game runs.
//
// All of that is as in Drakengard, whose file this is: ten of its eleven
// icons are here again, the same to the pixel. SELECT is another drawing,
// and the shoulder buttons and the sticks are this game's.
//
// [input] prompts in settings.ini (DRAKENGARD2_PROMPTS):
//   auto         by the device in use (the default): the game's own for a
//                PlayStation pad or one of no known make, A B X Y (and LB,
//                RB, LT, RT, LS, RS) for an Xbox pad, B A Y X (and L, R,
//                ZL, ZR, + and -) for a Nintendo Switch pad, the bound keys
//                for the keyboard and mouse
//   playstation  always the game's own
//   xbox, switch, keyboard
// A Switch pad's letters go by where the buttons sit, as the pad is read:
// B is the lower one, where the game has cross.
// The settings menu changes it while the game runs (src/settings_rows.cpp has
// its line, drakengard2::setButtonPrompts is what the line calls).
//
// Nothing of the game's art is in here: the icons are found by a hash of
// their pixels, the originals are kept from memory to put back, and the
// replacements are drawn by this file.
//
// The few sentences that name a button in words ("Press the START button
// to skip.", the lines about the analog sticks) are left as the game has
// them. Its strings are packed as Drakengard's are (KPS), with other codes
// between the words, and nearly every line of this game shows the button's
// picture and not its name.

#include "game.h"
#include "game_overrides.h"
#include "game_settings.h"
#include "runtime/ps2_input.h"
#include "runtime/ps2_settings.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
    constexpr uint32_t kPadRead = 0x0037FF30u; // scePad2Read: once a frame, on the game's thread
    constexpr uint32_t kRamSize = 0x02000000u;
    constexpr uint32_t kPaletteBytes = 64u;

    enum Style { PlayStation, Xbox, Switch, Keyboard, kStyles };

    // The PS2 pad's buttons as the runtime's input names them (active-high masks).
    constexpr uint16_t kCross = 0x4000u, kCircle = 0x2000u, kSquare = 0x8000u, kTriangle = 0x1000u;
    constexpr uint16_t kStart = 0x0008u, kSelect = 0x0001u;
    constexpr uint16_t kUp = 0x0010u, kDown = 0x0040u, kLeft = 0x0080u, kRight = 0x0020u;
    constexpr uint16_t kL3 = 0x0002u, kR3 = 0x0004u, kL2 = 0x0100u, kR2 = 0x0200u, kL1 = 0x0400u, kR1 = 0x0800u;

    // An icon in one style: its pixels (four bits each) and sixteen colours.
    struct Art
    {
        std::vector<uint8_t> pixels;
        std::array<uint8_t, kPaletteBytes> palette{};
        uint64_t hash = 0; // of the pixels
        bool made = false;
    };

    // A copy of an icon in the game's memory and what it shows now.
    struct Place
    {
        uint32_t pixelsAt, paletteAt;
        Style shown;
    };

    // What an icon is of: one button, the four directional buttons together,
    // or the red mark laid over one of those four.
    enum Part { Button, Directions, Mark };

    struct Icon
    {
        const char *name;
        uint64_t pixelHash; // FNV-1a of the game's own pixels
        uint32_t width, height;
        Part part;
        uint16_t button; // the button, or the mark's direction
        // The game's own art is kept from memory, to put back; the others
        // are drawn when first wanted.
        Art art[kStyles];
        std::vector<Place> places;
    };

    Icon g_icons[] = {
        {"circle", 0x5EA1E705D9708F15ull, 32, 22, Button, kCircle},
        {"triangle", 0xB08EEF4A6AA54755ull, 32, 22, Button, kTriangle},
        {"square", 0x02ECA388DDD17C8Full, 32, 22, Button, kSquare},
        {"cross", 0x473711A881E6B1DCull, 32, 22, Button, kCross},
        {"start", 0xCCD3A55BE99D699Aull, 32, 22, Button, kStart},
        {"select", 0xD9439A41B2C1D80Aull, 32, 22, Button, kSelect},
        {"l1", 0x20961E8F825DF2D8ull, 48, 30, Button, kL1},
        {"l2", 0x9532ABC37E55587Eull, 48, 30, Button, kL2},
        {"r1", 0xBADBFBE1BA1DCCB2ull, 48, 30, Button, kR1},
        {"r2", 0xBFA1BF82F2FCA492ull, 48, 30, Button, kR2},
        {"l3", 0x531E262D1F94932Cull, 48, 30, Button, kL3},
        {"r3", 0xBD300C02A189E4D1ull, 48, 30, Button, kR3},
        {"directions", 0x815C0F69FC8DE2E6ull, 48, 30, Directions, 0},
        {"up", 0x2A3250BC2075A050ull, 8, 10, Mark, kUp},
        {"right", 0x8B9A708EFAE8B3A9ull, 16, 8, Mark, kRight},
        {"down", 0x5317A009F4E87FD0ull, 8, 10, Mark, kDown},
        {"left", 0x1C8A40A10B529E74ull, 16, 8, Mark, kLeft},
    };

    uint32_t pixelBytes(const Icon &icon) { return icon.width * icon.height / 2u; }

    uint64_t fnv(const uint8_t *data, size_t size)
    {
        uint64_t hash = 14695981039346656037ull;
        for (size_t i = 0; i < size; ++i)
            hash = (hash ^ data[i]) * 1099511628211ull;
        return hash;
    }

    // ---- drawing ---------------------------------------------------------
    //
    // The game's art sits against the left of its texture and the text that
    // follows a prompt is placed for that: the round buttons fill columns 1
    // to 21 and rows 1 to 20, the directional buttons fill 1 to 28 both ways,
    // and the text starts at column 24. The shoulder buttons are bars over
    // columns 1 to 44 and rows 1 to 19, and a stick with its name takes
    // columns 0 to 36 and rows 1 to 23. What is drawn here keeps to the same.

    using Colour = std::array<float, 3>;
    using Point = std::array<float, 2>;
    constexpr Colour kShadow{12, 12, 12}, kRim{20, 20, 20}, kFace{86, 88, 90}, kLegend{242, 242, 242};
    constexpr Colour kMark{206, 33, 24}; // the red of the game's own marks
    constexpr float kButtonX = 11.0f, kButtonY = 10.5f; // the middle of a round button

    // An image being put together: every pixel a colour with coverage,
    // turned into sixteen colours and indices at the end.
    struct Canvas
    {
        int width, height;
        std::vector<float> r, g, b, a; // straight colour 0..255, alpha 0..1

        Canvas(int w, int h) : width(w), height(h), r(w * h), g(w * h), b(w * h), a(w * h) {}

        void blend(int x, int y, const Colour &colour, float coverage)
        {
            if (x < 0 || y < 0 || x >= width || y >= height || coverage <= 0.0f)
                return;
            const int i = y * width + x;
            const float out = coverage + a[i] * (1.0f - coverage);
            if (out <= 0.0f)
                return;
            r[i] = (colour[0] * coverage + r[i] * a[i] * (1.0f - coverage)) / out;
            g[i] = (colour[1] * coverage + g[i] * a[i] * (1.0f - coverage)) / out;
            b[i] = (colour[2] * coverage + b[i] * a[i] * (1.0f - coverage)) / out;
            a[i] = out;
        }

        // Another canvas laid over this one, its corner at (dx, dy).
        void paste(const Canvas &from, int dx, int dy)
        {
            for (int y = 0; y < from.height; ++y)
                for (int x = 0; x < from.width; ++x)
                {
                    const int i = y * from.width + x;
                    blend(x + dx, y + dy, {from.r[i], from.g[i], from.b[i]}, from.a[i]);
                }
        }

        // A shape given by its signed distance in pixels (negative inside),
        // with a pixel-wide soft edge.
        template <class Distance>
        void fill(Distance distance, const Colour &colour, float opacity = 1.0f)
        {
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                    blend(x, y, colour, std::clamp(0.5f - distance(x + 0.5f, y + 0.5f), 0.0f, 1.0f) * opacity);
        }
    };

    float disc(float x, float y, float cx, float cy, float radius)
    {
        return std::hypot(x - cx, y - cy) - radius;
    }

    float box(float x, float y, float cx, float cy, float halfWidth, float halfHeight, float round)
    {
        const float dx = std::fabs(x - cx) - (halfWidth - round), dy = std::fabs(y - cy) - (halfHeight - round);
        return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - round;
    }

    float segment(float x, float y, float ax, float ay, float bx, float by, float halfThickness)
    {
        const float vx = bx - ax, vy = by - ay, wx = x - ax, wy = y - ay;
        const float along = std::clamp((wx * vx + wy * vy) / std::max(vx * vx + vy * vy, 1e-6f), 0.0f, 1.0f);
        return std::hypot(wx - vx * along, wy - vy * along) - halfThickness;
    }

    // Lines joined end to end, round at the ends.
    void strokes(Canvas &canvas, std::initializer_list<Point> points, float halfThickness, const Colour &colour)
    {
        canvas.fill(
            [&](float x, float y)
            {
                float nearest = 1e9f;
                for (const Point *p = points.begin(); p + 1 < points.end(); ++p)
                    nearest = std::min(nearest, segment(x, y, p[0][0], p[0][1], p[1][0], p[1][1], halfThickness));
                return nearest;
            },
            colour);
    }

    // An arrow through (cx, cy) pointing along (dx, dy), `reach` to each side.
    void arrow(Canvas &canvas, float cx, float cy, float dx, float dy, float reach, float halfThickness,
               const Colour &colour)
    {
        const Point tip{cx + dx * reach, cy + dy * reach};
        const float head = reach * 0.8f;
        strokes(canvas, {{cx - dx * reach, cy - dy * reach}, tip}, halfThickness, colour);
        strokes(canvas,
                {{tip[0] - (dx - dy) * head, tip[1] - (dy + dx) * head}, tip,
                 {tip[0] - (dx + dy) * head, tip[1] - (dy - dx) * head}},
                halfThickness, colour);
    }

    // Capital letters, digits and two signs as strokes on a grid four wide and
    // six high (x to the right, y down): four digits a stroke, x y x y.
    struct Glyph
    {
        char letter;
        const char *strokes;
    };
    constexpr Glyph kGlyphs[] = {
        {'A', "062020461333"},
        {'B', "0006003030414142423303333344444545360636"},
        {'C', "4130301010010105051616363645"},
        {'D', "000600202042424444260626"},
        {'E', "0006004003330646"},
        {'F', "000600400333"},
        {'G', "413030101001010505161636364545434323"},
        {'H', "000640460343"},
        {'I', "202610301636"},
        {'J', "4045453636161605"},
        {'K', "000603400346"},
        {'L', "00060646"},
        {'M', "0600002323404046"},
        {'N', "060000464640"},
        {'O', "10303041414545363616160505010110"},
        {'P', "000600303041414242330333"},
        {'Q', "103030414145453636161605050101102446"},
        {'R', "0006003030414142423303332346"},
        {'S', "41303010100101020213133333444445453636161605"},
        {'T', "00402026"},
        {'U', "00050516163636454540"},
        {'V', "00262640"},
        {'W', "0016162323363640"},
        {'X', "00464006"},
        {'Y', "002340232326"},
        {'Z', "004040060646"},
        {'0', "10303041414545363616160505010110"},
        {'1', "112020261636"},
        {'2', "011010303041414242060646"},
        {'3', "01101030304141424233133333444445453636161605"},
        {'4', "300404443036"},
        {'5', "40000003033333444445453636161605"},
        {'6', "4130301010010105051616363645454444333303"},
        {'7', "00404016"},
        {'8', "103030414142423333131302020101103344444545363616160505040413"},
        {'9', "4313130202010110103030414145453636161605"},
        {'-', "0343"},
        {'+', "03432125"},
    };

    // The distance to a letter drawn `size` high with its top left at (left, top).
    float glyphDistance(char letter, float x, float y, float left, float top, float size, float halfThickness)
    {
        float nearest = 1e9f;
        for (const Glyph &glyph : kGlyphs)
        {
            if (glyph.letter != letter)
                continue;
            const float unit = size / 6.0f;
            for (const char *s = glyph.strokes; s[0] && s[1] && s[2] && s[3]; s += 4)
                nearest = std::min(nearest, segment(x, y, left + (s[0] - '0') * unit, top + (s[1] - '0') * unit,
                                                    left + (s[2] - '0') * unit, top + (s[3] - '0') * unit,
                                                    halfThickness));
            break;
        }
        return nearest;
    }

    // A word centred on (cx, cy), its letters `size` high.
    void drawText(Canvas &canvas, const std::string &text, float cx, float cy, float size, float halfThickness,
                  const Colour &colour)
    {
        if (text.empty())
            return;
        const float wide = size * (4.0f / 6.0f), advance = std::round(wide + 2.0f * halfThickness + 1.0f);
        float left = cx - (advance * static_cast<float>(text.size() - 1u) + wide) * 0.5f;
        for (const char letter : text)
        {
            canvas.fill([&](float x, float y)
                        { return glyphDistance(letter, x, y, left, cy - size * 0.5f, size, halfThickness); },
                        colour);
            left += advance;
        }
    }

    // Sixteen colours for a canvas: transparent first, then the fifteen that
    // serve it best, found by cutting the colours in use along their widest
    // spread. Alpha is as the game's own icons have it, 0 to 255.
    Art quantised(const Canvas &canvas)
    {
        struct Sample
        {
            float v[4];
        };
        std::vector<Sample> samples;
        for (int i = 0; i < canvas.width * canvas.height; ++i)
            if (canvas.a[i] > 0.02f)
                samples.push_back({{canvas.r[i], canvas.g[i], canvas.b[i], canvas.a[i] * 255.0f}});
        std::vector<std::vector<Sample>> boxes;
        boxes.push_back(samples);
        while (boxes.size() < 15u)
        {
            size_t widest = 0;
            int widestAxis = 0;
            float widestSpread = -1.0f;
            for (size_t n = 0; n < boxes.size(); ++n)
                for (int axis = 0; axis < 4; ++axis)
                {
                    float low = 1e9f, high = -1e9f;
                    for (const Sample &sample : boxes[n])
                        low = std::min(low, sample.v[axis]), high = std::max(high, sample.v[axis]);
                    if (boxes[n].size() > 1u && high - low > widestSpread)
                        widestSpread = high - low, widest = n, widestAxis = axis;
                }
            if (widestSpread <= 0.5f)
                break;
            std::vector<Sample> &from = boxes[widest];
            std::sort(from.begin(), from.end(),
                      [widestAxis](const Sample &a, const Sample &b) { return a.v[widestAxis] < b.v[widestAxis]; });
            std::vector<Sample> upper(from.begin() + static_cast<long>(from.size() / 2u), from.end());
            from.resize(from.size() / 2u);
            boxes.push_back(std::move(upper));
        }

        float colours[16][4] = {{12.0f, 12.0f, 12.0f, 0.0f}};
        const size_t used = std::min<size_t>(boxes.size(), 15u);
        for (size_t n = 0; n < used; ++n)
        {
            float sum[4] = {};
            for (const Sample &sample : boxes[n])
                for (int axis = 0; axis < 4; ++axis)
                    sum[axis] += sample.v[axis];
            const float count = static_cast<float>(std::max<size_t>(boxes[n].size(), 1u));
            for (int axis = 0; axis < 4; ++axis)
                colours[n + 1u][axis] = sum[axis] / count;
        }

        Art art;
        for (size_t n = 0; n < 16u; ++n)
            for (int axis = 0; axis < 4; ++axis)
                art.palette[n * 4u + axis] = static_cast<uint8_t>(std::clamp(colours[n][axis] + 0.5f, 0.0f, 255.0f));
        std::vector<uint8_t> indices(static_cast<size_t>(canvas.width) * canvas.height, 0u);
        for (int i = 0; i < canvas.width * canvas.height; ++i)
        {
            if (canvas.a[i] <= 0.02f)
                continue;
            float best = 1e18f;
            for (size_t n = 1; n <= used; ++n)
            {
                const float dr = canvas.r[i] - colours[n][0], dg = canvas.g[i] - colours[n][1];
                const float db = canvas.b[i] - colours[n][2], da = canvas.a[i] * 255.0f - colours[n][3];
                const float distance = dr * dr + dg * dg + db * db + da * da * 2.0f;
                if (distance < best)
                    best = distance, indices[i] = static_cast<uint8_t>(n);
            }
        }
        // Four bits a pixel, the low half of a byte first.
        art.pixels.resize(indices.size() / 2u);
        for (size_t i = 0; i < art.pixels.size(); ++i)
            art.pixels[i] = static_cast<uint8_t>(indices[i * 2u] | (indices[i * 2u + 1u] << 4));
        art.hash = fnv(art.pixels.data(), art.pixels.size());
        art.made = true;
        return art;
    }

    // The round button the game's own icons sit on: a dark rim, a grey face.
    void buttonFace(Canvas &canvas, float cx, float cy, float radius)
    {
        canvas.fill([&](float x, float y) { return disc(x, y, cx, cy, radius + 1.0f); }, kShadow, 0.55f);
        canvas.fill([&](float x, float y) { return disc(x, y, cx, cy, radius); }, kRim);
        canvas.fill([&](float x, float y) { return disc(x, y, cx, cy, radius - 1.5f); }, kFace);
    }

    // A key of a keyboard between two columns and two rows; the middle of
    // its top, where the legend goes, is returned.
    Point keyCap(Canvas &canvas, float left, float right, float top = 1.5f, float bottom = 19.5f)
    {
        const float cx = (left + right) * 0.5f, cy = (top + bottom) * 0.5f;
        const float halfWidth = (right - left) * 0.5f, halfHeight = (bottom - top) * 0.5f;
        canvas.fill([&](float x, float y) { return box(x, y, cx, cy, halfWidth + 1.0f, halfHeight + 1.0f, 3.5f); },
                    kShadow, 0.55f);
        canvas.fill([&](float x, float y) { return box(x, y, cx, cy, halfWidth, halfHeight, 3.0f); }, kRim);
        // The top is raised: more of the body shows below it.
        canvas.fill([&](float x, float y) { return box(x, y, cx, cy - 0.6f, halfWidth - 1.4f, halfHeight - 2.0f, 2.0f); },
                    kFace);
        return {cx, cy - 0.6f};
    }

    // A mouse with a button lit: 0 the left one, 1 the right, 2 the wheel.
    void mouse(Canvas &canvas, int lit)
    {
        const float cx = kButtonX, cy = kButtonY, split = cy - 1.5f;
        const auto body = [=](float x, float y, float inset)
        { return box(x, y, cx, cy, 6.8f - inset, 9.2f - inset, 6.0f - inset); };
        canvas.fill([&](float x, float y) { return body(x, y, -1.0f); }, kShadow, 0.55f);
        canvas.fill([&](float x, float y) { return body(x, y, 0.0f); }, kRim);
        canvas.fill([&](float x, float y) { return body(x, y, 1.5f); }, kFace);
        if (lit < 2)
            canvas.fill(
                [&](float x, float y)
                { return std::max({body(x, y, 1.5f), y - split, lit == 0 ? x - cx : cx - x}); },
                kLegend);
        // The line under the buttons and the one between them.
        canvas.fill(
            [&](float x, float y)
            {
                const float under = std::fabs(y - split) - 0.6f;
                const float between = std::max(std::fabs(x - cx) - 0.6f, y - split);
                return std::max(body(x, y, 1.5f), std::min(under, between));
            },
            kRim);
        if (lit == 2)
        {
            canvas.fill([&](float x, float y) { return box(x, y, cx, cy - 5.6f, 2.6f, 3.8f, 2.6f); }, kRim);
            canvas.fill([&](float x, float y) { return box(x, y, cx, cy - 5.6f, 1.4f, 2.6f, 1.4f); }, kLegend);
        }
    }

    // What the keyboard and mouse show for a pad button: `label` is the
    // runtime's short name of the first key bound to it (ps2_input.h).
    void keyPrompt(Canvas &canvas, const std::string &label)
    {
        constexpr float kLine = 0.8f;
        if (label == "LMB" || label == "RMB" || label == "MMB")
            return mouse(canvas, label[0] == 'L' ? 0 : label[0] == 'R' ? 1 : 2);
        if (label == "SPC")
        {
            const Point at = keyCap(canvas, 1.0f, 22.5f);
            const float x = at[0], y = at[1];
            return strokes(canvas, {{x - 6.5f, y - 0.5f}, {x - 6.5f, y + 3.0f}, {x + 6.5f, y + 3.0f}, {x + 6.5f, y - 0.5f}},
                           kLine, kLegend);
        }
        if (label == "ENT" || label == "TAB" || label == "SHF" || label == "BKS")
        {
            const Point at = keyCap(canvas, 1.0f, 22.5f);
            const float x = at[0], y = at[1];
            if (label == "ENT")
            {
                strokes(canvas, {{x + 5.0f, y - 4.5f}, {x + 5.0f, y + 1.0f}, {x - 5.0f, y + 1.0f}}, kLine, kLegend);
                strokes(canvas, {{x - 2.0f, y - 2.0f}, {x - 5.0f, y + 1.0f}, {x - 2.0f, y + 4.0f}}, kLine, kLegend);
            }
            else if (label == "TAB")
            {
                arrow(canvas, x - 1.0f, y, 1.0f, 0.0f, 4.0f, kLine, kLegend);
                strokes(canvas, {{x + 5.5f, y - 3.5f}, {x + 5.5f, y + 3.5f}}, kLine, kLegend);
            }
            else if (label == "SHF")
                strokes(canvas,
                        {{x, y - 5.0f}, {x + 5.0f, y}, {x + 2.5f, y}, {x + 2.5f, y + 4.5f}, {x - 2.5f, y + 4.5f},
                         {x - 2.5f, y}, {x - 5.0f, y}, {x, y - 5.0f}},
                        0.7f, kLegend);
            else
                arrow(canvas, x, y, -1.0f, 0.0f, 5.0f, kLine, kLegend);
            return;
        }
        if (label == "UP" || label == "DN" || label == "LT" || label == "RT")
        {
            const Point at = keyCap(canvas, 2.0f, 20.0f);
            return arrow(canvas, at[0], at[1], label == "LT" ? -1.0f : label == "RT" ? 1.0f : 0.0f,
                         label == "UP" ? -1.0f : label == "DN" ? 1.0f : 0.0f, 4.5f, 0.9f, kLegend);
        }
        const std::string text = label.empty() ? "-" : label;
        if (text.size() == 1u)
        {
            const Point at = keyCap(canvas, 2.0f, 20.0f);
            drawText(canvas, text, at[0], at[1], 10.0f, 1.0f, kLegend);
        }
        else if (text.size() == 2u)
        {
            const Point at = keyCap(canvas, 1.0f, 22.5f);
            drawText(canvas, text, at[0], at[1], 8.5f, 0.85f, kLegend);
        }
        else
        {
            const Point at = keyCap(canvas, 1.0f, 22.5f);
            drawText(canvas, text.substr(0, 3), at[0], at[1], 6.0f, 0.62f, kLegend);
        }
    }

    // The four keys of the directions. They stand where the game's four
    // directional buttons do, because the game lays its red mark for a
    // direction at a fixed place over this icon: `markX`, `markY` is where
    // that mark's texture goes, and a key's top has to lie within it.
    struct DirectionKey
    {
        uint16_t button;
        float left, top, right, bottom; // the top of the key
        float dx, dy;
        float markX, markY;
    };
    constexpr DirectionKey kDirectionKeys[] = {
        {kUp, 11.0f, 3.0f, 19.0f, 11.0f, 0.0f, -1.0f, 11.0f, 3.0f},
        {kLeft, 1.5f, 11.0f, 9.5f, 19.0f, -1.0f, 0.0f, -1.0f, 11.0f},
        {kDown, 11.0f, 18.0f, 19.0f, 26.0f, 0.0f, 1.0f, 11.0f, 16.0f},
        {kRight, 20.5f, 11.0f, 28.5f, 19.0f, 1.0f, 0.0f, 18.0f, 11.0f},
    };

    // One of them with its corner at (-ox, -oy): the whole key, or only its
    // top in the mark's red.
    void directionKey(Canvas &canvas, const DirectionKey &key, float ox, float oy, bool mark)
    {
        const float cx = (key.left + key.right) * 0.5f - ox, cy = (key.top + key.bottom) * 0.5f - oy;
        const float halfWidth = (key.right - key.left) * 0.5f, halfHeight = (key.bottom - key.top) * 0.5f;
        if (!mark)
        {
            canvas.fill([&](float x, float y) { return box(x, y, cx, cy + 0.4f, halfWidth + 2.0f, halfHeight + 2.2f, 3.0f); },
                        kShadow, 0.55f);
            canvas.fill([&](float x, float y) { return box(x, y, cx, cy + 0.4f, halfWidth + 1.0f, halfHeight + 1.3f, 2.4f); },
                        kRim);
        }
        canvas.fill([&](float x, float y) { return box(x, y, cx, cy, halfWidth, halfHeight, 1.6f); }, mark ? kMark : kFace);
        std::string label = ps2xInputKeyLabel(key.button);
        if (label.size() == 2u && label[0] == 'K')
            label.erase(0, 1); // a key of the number pad: its digit
        if (label.size() == 1u)
            drawText(canvas, label, cx, cy, 6.0f, 0.65f, kLegend);
        else
            arrow(canvas, cx, cy, key.dx, key.dy, 2.5f, 0.65f, kLegend);
    }

    // What an icon shows in a style other than the game's own.
    Art drawn(const Icon &icon, Style style)
    {
        Canvas canvas(static_cast<int>(icon.width), static_cast<int>(icon.height));
        const bool nintendo = style == Switch;
        // (An Xbox or a Switch pad's directional buttons and their marks stay
        // the game's own.)
        if (icon.part == Directions)
            for (const DirectionKey &key : kDirectionKeys)
                directionKey(canvas, key, 0.0f, 0.0f, false);
        else if (icon.part == Mark)
        {
            for (const DirectionKey &key : kDirectionKeys)
                if (key.button == icon.button)
                    directionKey(canvas, key, key.markX, key.markY, true);
        }
        else if (style == Keyboard && icon.width == 32u)
            keyPrompt(canvas, ps2xInputKeyLabel(icon.button));
        else if (style == Keyboard)
        {
            // A shoulder button or a stick: its key, in the middle of the
            // room the game's own picture takes.
            Canvas key(32, 22);
            keyPrompt(key, ps2xInputKeyLabel(icon.button));
            canvas.paste(key, 11, 0);
        }
        else if (icon.button == kL1 || icon.button == kR1 || icon.button == kL2 || icon.button == kR2)
        {
            // LB, RB, LT, RT, on a bar the size of the game's own; L, R, ZL,
            // ZR on a Switch pad.
            const float cx = 22.5f, cy = 10.0f;
            canvas.fill([&](float x, float y) { return box(x, y, cx, cy, 22.5f, 10.0f, 4.5f); }, kShadow, 0.55f);
            canvas.fill([&](float x, float y) { return box(x, y, cx, cy, 21.5f, 9.0f, 4.0f); }, kRim);
            canvas.fill([&](float x, float y) { return box(x, y, cx, cy, 20.0f, 7.5f, 3.0f); }, kFace);
            const char *name = icon.button == kL1   ? (nintendo ? "L" : "LB")
                               : icon.button == kR1 ? (nintendo ? "R" : "RB")
                               : icon.button == kL2 ? (nintendo ? "ZL" : "LT")
                                                    : (nintendo ? "ZR" : "RT");
            drawText(canvas, name, cx, cy, 10.0f, 1.1f, kLegend);
        }
        else if (icon.button == kL3 || icon.button == kR3)
        {
            // LS, RS: the top of a stick, seen from above, and its name
            // where the game has its own.
            const float cx = 11.5f, cy = 12.0f;
            buttonFace(canvas, cx, cy, 10.0f);
            canvas.fill([&](float x, float y) { return std::fabs(disc(x, y, cx, cy, 5.5f)) - 0.6f; }, kRim);
            drawText(canvas, icon.button == kL3 ? "LS" : "RS", 30.0f, 11.0f, 9.0f, 1.0f, kLegend);
        }
        else if (nintendo && (icon.button == kStart || icon.button == kSelect))
        {
            // Plus and minus, where START and SELECT are.
            const float cx = kButtonX + 1.0f, cy = kButtonY;
            buttonFace(canvas, cx, cy, 8.4f);
            drawText(canvas, icon.button == kStart ? "+" : "-", cx, cy, 9.0f, 1.0f, kLegend);
        }
        else if (icon.button == kStart)
        {
            // Menu: three bars.
            const float cx = kButtonX + 1.0f, cy = kButtonY;
            buttonFace(canvas, cx, cy, 8.4f);
            for (int bar = -1; bar <= 1; ++bar)
                canvas.fill([&](float x, float y) { return box(x, y, cx, cy + bar * 3.0f, 4.0f, 0.9f, 0.4f); }, kLegend);
        }
        else if (icon.button == kSelect)
        {
            // View: two windows, one over the other.
            const float cx = kButtonX + 1.0f, cy = kButtonY;
            buttonFace(canvas, cx, cy, 8.4f);
            const auto window = [](float x, float y, float wx, float wy) { return box(x, y, wx, wy, 3.4f, 2.8f, 0.4f); };
            canvas.fill([&](float x, float y) { return std::fabs(window(x, y, cx - 1.3f, cy - 1.3f)) - 0.55f; }, kLegend);
            canvas.fill([&](float x, float y) { return window(x, y, cx + 1.3f, cy + 1.3f); }, kFace);
            canvas.fill([&](float x, float y) { return std::fabs(window(x, y, cx + 1.3f, cy + 1.3f)) - 0.55f; }, kLegend);
        }
        else
        {
            // By where the button sits: cross is the lower one (A), circle
            // the right (B), square the left (X), triangle the upper (Y).
            // A Switch pad has B, A, Y and X there, and no colours.
            const int which = icon.button == kCross ? 0 : icon.button == kCircle ? 1 : icon.button == kSquare ? 2 : 3;
            static constexpr char letters[] = "ABXY", switchLetters[] = "BAYX";
            static constexpr Colour colours[4] = {{{108, 196, 60}}, {{226, 62, 54}}, {{56, 138, 232}}, {{240, 196, 44}}};
            buttonFace(canvas, kButtonX, kButtonY, 9.6f);
            drawText(canvas, std::string(1, (nintendo ? switchLetters : letters)[which]), kButtonX, kButtonY, 10.0f, 1.1f,
                     nintendo ? kLegend : colours[which]);
        }
        return quantised(canvas);
    }

    const Art &artOf(Icon &icon, Style style)
    {
        if (!icon.art[style].made)
            icon.art[style] = drawn(icon, style);
        return icon.art[style];
    }

    // ---- finding and writing ---------------------------------------------

    // A packed texture's upload ends: TRXREG (width and height; register
    // 0x52), TRXDIR (0x53), a DMA tag, the IMAGE tag, the pixels. So the
    // pixels are 0x40 bytes on from the TRXREG qword.
    bool uploadOf(const uint8_t *rdram, uint32_t trxreg, uint32_t width, uint32_t height)
    {
        if (trxreg + 0x40u > kRamSize)
            return false;
        uint32_t size[2];
        uint64_t reg, next;
        std::memcpy(size, rdram + trxreg, sizeof(size));
        std::memcpy(&reg, rdram + trxreg + 8u, sizeof(reg));
        std::memcpy(&next, rdram + trxreg + 24u, sizeof(next));
        return size[0] == width && size[1] == height && reg == 0x52u && next == 0x53u;
    }

    // Look for copies of the icons not yet known: every packed texture of the
    // right size whose pixels are the game's own (or what was written over
    // them, where the game has moved a copy), and the palette's upload after
    // it. A slice of memory each call, so that the game's thread is never
    // held up; the whole of it in half a second.
    void locate(const uint8_t *rdram)
    {
        constexpr uint32_t kFirst = 0x00400000u, kSlice = 0x00100000u, kLast = kRamSize - 0x1000u;
        static uint32_t cursor = kFirst;
        const uint32_t end = std::min(cursor + kSlice, kLast);
        for (uint32_t at = cursor; at < end; at += 8u)
        {
            if (rdram[at + 8u] != 0x52u || rdram[at + 24u] != 0x53u)
                continue;
            const uint32_t pixels = at + 0x40u;
            // A copy an icon has already is that icon's, whatever it shows:
            // two buttons bound to one key, or to none, are drawn alike.
            if (std::any_of(std::begin(g_icons), std::end(g_icons), [pixels](const Icon &icon) {
                    return std::any_of(icon.places.begin(), icon.places.end(),
                                       [pixels](const Place &place) { return place.pixelsAt == pixels; });
                }))
                continue;
            bool taken = false;
            for (Icon &icon : g_icons)
            {
                if (taken || !uploadOf(rdram, at, icon.width, icon.height))
                    continue;
                const uint64_t hash = fnv(rdram + pixels, pixelBytes(icon));
                Style shown = PlayStation;
                if (hash != icon.pixelHash)
                {
                    if (!icon.art[PlayStation].made)
                        continue;
                    for (const Style drawnAs : {Xbox, Switch, Keyboard})
                        if (shown == PlayStation && icon.art[drawnAs].made && hash == icon.art[drawnAs].hash)
                            shown = drawnAs;
                    if (shown == PlayStation)
                        continue;
                    // Which of two drawn alike a moved copy was cannot be
                    // told from it, and it is left as it is.
                    if (std::count_if(std::begin(g_icons), std::end(g_icons), [&](const Icon &other) {
                            return other.width == icon.width && other.height == icon.height &&
                                   other.art[shown].made && other.art[shown].hash == hash;
                        }) > 1)
                        break;
                }
                // The palette: the next upload of 8 by 2, a few qwords on.
                const uint32_t after = pixels + pixelBytes(icon);
                for (uint32_t next = after; next < after + 0x100u; next += 8u)
                {
                    if (!uploadOf(rdram, next, 8u, 2u))
                        continue;
                    Art &own = icon.art[PlayStation];
                    if (!own.made)
                    {
                        own.pixels.assign(rdram + pixels, rdram + after);
                        std::memcpy(own.palette.data(), rdram + next + 0x40u, kPaletteBytes);
                        own.hash = icon.pixelHash;
                        own.made = true;
                    }
                    icon.places.push_back({pixels, next + 0x40u, shown});
                    taken = true;
                    break;
                }
            }
        }
        cursor = end >= kLast ? kFirst : end;
    }

    // What [input] prompts asks for: a style, or -1 for the device's.
    std::atomic<int> g_asked{-1};

    int askedBy(const std::string &value)
    {
        const std::string setting = ps2x::settings_detail::lowered(value);
        return setting == "auto"       ? -1
               : setting == "xbox"     ? Xbox
               : setting == "switch"   ? Switch
               : setting == "keyboard" ? Keyboard
                                       : PlayStation;
    }

    Style wanted()
    {
        const int asked = g_asked.load(std::memory_order_relaxed);
        if (asked >= 0)
            return static_cast<Style>(asked);
        const int device = ps2xInputDevice();
        if (device == -1)
            return Keyboard;
        if (device < 0)
            return PlayStation;
        const std::string name = ps2x::settings_detail::lowered(ps2xInputDeviceName());
        const auto named = [&name](const char *word) { return name.find(word) != std::string::npos; };
        if (named("xbox") || named("xinput"))
            return Xbox;
        // ("Pro Controller" and no more is what the Switch's own pad calls itself.)
        if (named("nintendo") || named("switch") || named("joy-con") || name == "pro controller")
            return Switch;
        return PlayStation;
    }

    void frame(uint8_t *rdram)
    {
        // Nothing is looked for or touched until something other than the
        // game's own icons has been wanted once.
        static bool active = false;
        const Style style = wanted();
        active = active || style != PlayStation;
        if (!active)
            return;
        locate(rdram);
        for (Icon &icon : g_icons)
        {
            // An Xbox pad's directional buttons look like the game's own,
            // and a Switch pad's.
            const Style target = (style == Xbox || style == Switch) && icon.part != Button ? PlayStation : style;
            for (size_t n = 0; n < icon.places.size();)
            {
                // A copy is written to only while it still holds what was
                // last seen there. The pack is loaded with a mission's or a
                // menu's other data and can go, leaving its memory to
                // something else; loaded again in the same place it is the
                // game's own art once more.
                Place &place = icon.places[n];
                const bool whole = uploadOf(rdram, place.pixelsAt - 0x40u, icon.width, icon.height) &&
                                   uploadOf(rdram, place.paletteAt - 0x40u, 8u, 2u);
                const uint64_t hash = whole ? fnv(rdram + place.pixelsAt, pixelBytes(icon)) : 0u;
                if (whole && hash == icon.pixelHash)
                    place.shown = PlayStation;
                else if (!whole || hash != icon.art[place.shown].hash)
                {
                    icon.places.erase(icon.places.begin() + static_cast<long>(n));
                    continue;
                }
                if (place.shown != target)
                {
                    // The pixels and the sixteen colours, and nothing
                    // between them: that is the palette's upload, where the
                    // game writes the upload's destination every time it
                    // draws the icon.
                    const Art &art = artOf(icon, target);
                    std::memcpy(rdram + place.pixelsAt, art.pixels.data(), pixelBytes(icon));
                    std::memcpy(rdram + place.paletteAt, art.palette.data(), kPaletteBytes);
                    place.shown = target;
                }
                ++n;
            }
        }
    }

    PS2Runtime::RecompiledFunction g_padRead = nullptr;

    void padRead(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_padRead(rdram, ctx, runtime);
        frame(rdram);
    }

    void apply(PS2Runtime &runtime)
    {
        const char *value = ps2x::setting("DRAKENGARD2_PROMPTS", "input.prompts");
        drakengard2::setButtonPrompts(value ? value : "auto");
        if (const auto original = drakengard2::hook(runtime, kPadRead, &padRead))
            g_padRead = original;
    }
}

void drakengard2::setButtonPrompts(const std::string &asked)
{
    g_asked.store(askedBy(asked), std::memory_order_relaxed);
}

PS2_REGISTER_GAME_OVERRIDE("Drakengard 2 (USA): button prompts", "SLUS_213.73", drakengard2::kEntryPoint, 0u, apply)
