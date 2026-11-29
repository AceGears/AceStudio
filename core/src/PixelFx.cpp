#include "acestudio/core/PixelFx.h"

#include "acestudio/core/AnimCodec.h"
#include "acestudio/core/FileUtil.h"
#include "acestudio/core/PngCodec.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace acestudio::pixelfx {

namespace {

constexpr double kPi = 3.14159265358979323846, kTau = 2 * kPi;

using Ramp = std::array<Rgba8, 6>;   // dark to light

constexpr Rgba8 hex(std::uint32_t v) {
    return Rgba8{static_cast<std::uint8_t>(v >> 16), static_cast<std::uint8_t>(v >> 8), static_cast<std::uint8_t>(v), 255};
}
constexpr Rgba8 kWhite = hex(0xffffff);

struct Pal {
    const char* name;
    Ramp ramp;
};
constexpr Pal kPals[] = {
    {"gold", {hex(0x4a2a08), hex(0x8a4f0c), hex(0xc98a14), hex(0xf2b92e), hex(0xffe27a), hex(0xfff6cf)}},
    {"fire", {hex(0x4a1410), hex(0x9c2a12), hex(0xd9521a), hex(0xf58a1f), hex(0xffc93c), hex(0xfff3a8)}},
    {"ice", {hex(0x16305c), hex(0x2456a0), hex(0x3d8fd6), hex(0x76c5f0), hex(0xbfeaff), hex(0xf0fbff)}},
    {"magic", {hex(0x2a1248), hex(0x55208a), hex(0x8a3fd0), hex(0xb872f0), hex(0xdcaeff), hex(0xf6e6ff)}},
    {"pink", {hex(0x4a1038), hex(0x8f1c6a), hex(0xd235a2), hex(0xf268c6), hex(0xffa6e2), hex(0xffe0f5)}},
    {"toxic", {hex(0x12301a), hex(0x1f5a24), hex(0x3b8f2c), hex(0x74c53a), hex(0xb8ec5e), hex(0xeaffb0)}},
    {"heal", {hex(0x0f3a2e), hex(0x17694a), hex(0x25a468), hex(0x58d68a), hex(0xa4f2b6), hex(0xe6ffe8)}},
    {"water", {hex(0x10244f), hex(0x1c4690), hex(0x2f76c8), hex(0x5aa9e8), hex(0xa3d8fa), hex(0xe8f7ff)}},
    {"storm", {hex(0x1c1c50), hex(0x3a3aa0), hex(0x6a78e0), hex(0xa8bcff), hex(0xfff7a0), hex(0xffffff)}},
    {"blood", {hex(0x2e0a10), hex(0x5c0f18), hex(0x98161e), hex(0xcc2a2a), hex(0xee6a5a), hex(0xffc0b0)}},
    {"smoke", {hex(0x24222c), hex(0x3c3a46), hex(0x5a5866), hex(0x82808c), hex(0xb0aeb8), hex(0xdedce4)}},
    {"dust", {hex(0x4a3a2a), hex(0x6e5840), hex(0x937a5a), hex(0xb89e7a), hex(0xd8c4a0), hex(0xf2e6cc)}},
    {"steel", {hex(0x2a3040), hex(0x4a5670), hex(0x7888a4), hex(0xa8b8d0), hex(0xd8e4f2), hex(0xffffff)}},
    {"autumn", {hex(0x4a1c10), hex(0x8a3414), hex(0xc25a18), hex(0xe48a24), hex(0xf2b648), hex(0xfbe08a)}},
    {"snow", {hex(0x5a6a8c), hex(0x8496b8), hex(0xaabcd8), hex(0xcad8ec), hex(0xe6eef8), hex(0xffffff)}},
};

const Ramp* rampByName(std::string_view n) {
    for (const Pal& p : kPals)
        if (n == p.name) return &p.ramp;
    return nullptr;
}

double clamp01(double v) { return std::clamp(v, 0.0, 1.0); }
double lerp(double a, double b, double k) { return a + (b - a) * k; }
double fract(double v) { return v - std::floor(v); }
double smooth(double a, double b, double x) {
    const double k = clamp01((x - a) / (b - a));
    return k * k * (3 - 2 * k);
}
double easeOut(double x) {
    const double k = 1 - clamp01(x);
    return 1 - k * k * k;
}
Rgba8 at(const Ramp& r, double k) { return r[static_cast<std::size_t>(std::clamp(static_cast<int>(k * 6), 0, 5))]; }

// A repeatable random number in [0, 1) for particle `i`, stream `salt`.
double hash01(unsigned i, unsigned salt, unsigned seed) {
    std::uint32_t h = i * 0x9E3779B1u ^ (salt + 0x7F4A7C15u) * 0x85EBCA6Bu ^ seed * 0xC2B2AE35u;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return (h >> 8) / 16777216.0;
}

constexpr int kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

// Draws in unit coordinates: the canvas spans -1..1 both ways, y up.
class Painter {
public:
    explicit Painter(int size)
        : m_n(size), m_r(size / 2.0), m_img(size, size), m_glow(static_cast<std::size_t>(size * size), 0.0f),
          m_glowBest(static_cast<std::size_t>(size * size), 0.0f), m_glowColour(static_cast<std::size_t>(size * size)) {}

    int size() const { return m_n; }
    double unit() const { return 1.0 / m_r; }   // one pixel
    int px(double x) const { return static_cast<int>(std::floor(m_r + x * m_r)); }
    int py(double y) const { return static_cast<int>(std::floor(m_r - y * m_r)); }
    double ux(int X) const { return (X + 0.5 - m_r) / m_r; }
    double uy(int Y) const { return (m_r - Y - 0.5) / m_r; }

    // A pixel fades by dropping out in an ordered pattern, never by alpha.
    static bool pass(int X, int Y, double a) {
        if (a >= 1) return true;
        if (a <= 0) return false;
        return a > (kBayer[Y & 3][X & 3] + 0.5) / 16.0;
    }
    void put(int X, int Y, Rgba8 c, double a = 1) {
        if (X < 0 || Y < 0 || X >= m_n || Y >= m_n || !pass(X, Y, a)) return;
        m_img.setPixel(X, Y, c);
    }
    void dot(double x, double y, Rgba8 c, double a = 1) { put(px(x), py(y), c, a); }
    // A sparkle: a centre and four arms.
    void plus(double x, double y, Rgba8 centre, Rgba8 arms, double a = 1, int arm = 1) {
        const int X = px(x), Y = py(y);
        for (int k = arm; k >= 1; --k) {
            put(X - k, Y, arms, a);
            put(X + k, Y, arms, a);
            put(X, Y - k, arms, a);
            put(X, Y + k, arms, a);
        }
        put(X, Y, centre, a);
    }
    // A line from the tail (x0, y0) to the head (x1, y1): colour and
    // strength run along it.
    void streak(double x0, double y0, double x1, double y1, const Ramp& r, double k0, double k1, double a0 = 1, double a1 = 1) {
        int X0 = px(x0), Y0 = py(y0);
        const int X1 = px(x1), Y1 = py(y1);
        const int dx = std::abs(X1 - X0), dy = -std::abs(Y1 - Y0), sx = X0 < X1 ? 1 : -1, sy = Y0 < Y1 ? 1 : -1;
        const int steps = std::max(dx, -dy);
        if (steps > 4 * m_n) return;
        int err = dx + dy;
        for (int i = 0;; ++i) {
            const double k = steps ? static_cast<double>(i) / steps : 1.0;
            put(X0, Y0, at(r, lerp(k0, k1, k)), lerp(a0, a1, k));
            if (X0 == X1 && Y0 == Y1) break;
            const int e2 = 2 * err;
            if (e2 >= dy) { err += dy; X0 += sx; }
            if (e2 <= dx) { err += dx; Y0 += sy; }
        }
    }
    void line(double x0, double y0, double x1, double y1, Rgba8 c, double a = 1) {
        const Ramp r{c, c, c, c, c, c};
        streak(x0, y0, x1, y1, r, 0, 0, a, a);
    }
    // Calls f(X, Y, x, y) for every pixel in the unit box.
    template <class F> void each(double x0, double y0, double x1, double y1, F f) {
        const int X0 = std::max(0, px(std::min(x0, x1)) - 1), X1 = std::min(m_n - 1, px(std::max(x0, x1)) + 1);
        const int Y0 = std::max(0, py(std::max(y0, y1)) - 1), Y1 = std::min(m_n - 1, py(std::min(y0, y1)) + 1);
        for (int Y = Y0; Y <= Y1; ++Y)
            for (int X = X0; X <= X1; ++X) f(X, Y, ux(X), uy(Y));
    }
    // A filled ellipse (rx = ry: a disc). Radii below a pixel still draw one.
    void disc(double x, double y, double rx, double ry, Rgba8 c, double a = 1) {
        if (rx * m_r < 0.75 || ry * m_r < 0.75) {
            dot(x, y, c, a);
            return;
        }
        each(x - rx, y - ry, x + rx, y + ry, [&](int X, int Y, double u, double v) {
            const double dx = (u - x) / rx, dy = (v - y) / ry;
            if (dx * dx + dy * dy <= 1.0) put(X, Y, c, a);
        });
    }
    void disc(double x, double y, double r, Rgba8 c, double a = 1) { disc(x, y, r, r, c, a); }
    // An elliptical ring of thickness th (in units, at least a pixel).
    void ring(double x, double y, double rx, double ry, double th, Rgba8 c, double a = 1) {
        if (rx <= 0 || ry <= 0) return;
        th = std::max(th, 1.3 * unit());
        const double ix = std::max(1e-6, rx - th), iy = std::max(1e-6, ry - th * ry / rx);
        each(x - rx, y - ry, x + rx, y + ry, [&](int X, int Y, double u, double v) {
            const double ox = (u - x) / rx, oy = (v - y) / ry, jx = (u - x) / ix, jy = (v - y) / iy;
            if (ox * ox + oy * oy <= 1.0 && jx * jx + jy * jy > 1.0) put(X, Y, c, a);
        });
    }
    void tri(double x0, double y0, double x1, double y1, double x2, double y2, Rgba8 c, double a = 1) {
        auto side = [](double ax, double ay, double bx, double by, double qx, double qy) { return (bx - ax) * (qy - ay) - (by - ay) * (qx - ax); };
        each(std::min({x0, x1, x2}), std::min({y0, y1, y2}), std::max({x0, x1, x2}), std::max({y0, y1, y2}), [&](int X, int Y, double u, double v) {
            const double d0 = side(x0, y0, x1, y1, u, v), d1 = side(x1, y1, x2, y2, u, v), d2 = side(x2, y2, x0, y0, u, v);
            if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) put(X, Y, c, a);
        });
    }
    // Light around a point: resolved after the pixels are drawn.
    void glow(double x, double y, double r, Rgba8 c, double strength) {
        if (strength <= 0 || r <= 0) return;
        each(x - r, y - r, x + r, y + r, [&](int X, int Y, double u, double v) {
            const double d = std::hypot(u - x, v - y) / r;
            if (d >= 1) return;
            const float g = static_cast<float>((1 - d) * (1 - d) * strength);
            const std::size_t i = static_cast<std::size_t>(Y * m_n + X);
            m_glow[i] += g;
            if (g > m_glowBest[i]) {   // the strongest light gives the colour: no mixing, no new colours
                m_glowBest[i] = g;
                m_glowColour[i] = c;
            }
        });
    }

    // After finish(): true where the pixel is glow, not something drawn.
    bool isGlow(int X, int Y) const { return !m_isGlow.empty() && m_isGlow[static_cast<std::size_t>(Y * m_n + X)] != 0; }

    Image finish(Glow mode, bool outline = false) {
        m_isGlow.assign(static_cast<std::size_t>(m_n) * static_cast<std::size_t>(m_n), 0);
        if (outline) {
            // Around shapes only: pieces of four or more pixels joined by
            // their sides. A lone spark keeps its look, pixels that are
            // fading out in the dither pattern are not boxed in, and the glow
            // (added after) stays outside the line.
            const std::size_t count = static_cast<std::size_t>(m_n) * static_cast<std::size_t>(m_n);
            std::vector<std::uint8_t> big(count, 0), seen(count, 0);
            std::vector<int> stack, piece;
            for (int start = 0; start < static_cast<int>(count); ++start) {
                if (seen[static_cast<std::size_t>(start)] || !m_img.pixel(start % m_n, start / m_n).a) continue;
                piece.clear();
                stack.assign(1, start);
                seen[static_cast<std::size_t>(start)] = 1;
                while (!stack.empty()) {
                    const int at = stack.back();
                    stack.pop_back();
                    piece.push_back(at);
                    const int X = at % m_n, Y = at / m_n;
                    const int next[4][2] = {{X - 1, Y}, {X + 1, Y}, {X, Y - 1}, {X, Y + 1}};
                    for (const auto& q : next) {
                        if (q[0] < 0 || q[1] < 0 || q[0] >= m_n || q[1] >= m_n) continue;
                        const std::size_t k = static_cast<std::size_t>(q[1] * m_n + q[0]);
                        if (seen[k] || !m_img.pixel(q[0], q[1]).a) continue;
                        seen[k] = 1;
                        stack.push_back(static_cast<int>(k));
                    }
                }
                if (piece.size() >= 4)
                    for (int at : piece) big[static_cast<std::size_t>(at)] = 1;
            }
            auto shape = [&](int X, int Y) { return X >= 0 && Y >= 0 && X < m_n && Y < m_n && big[static_cast<std::size_t>(Y * m_n + X)] != 0; };
            for (int Y = 0; Y < m_n; ++Y)
                for (int X = 0; X < m_n; ++X)
                    if (!m_img.pixel(X, Y).a && (shape(X - 1, Y) || shape(X + 1, Y) || shape(X, Y - 1) || shape(X, Y + 1)))
                        m_img.setPixel(X, Y, kOutlineColour);
        }
        if (mode == Glow::None) return m_img;
        for (int Y = 0; Y < m_n; ++Y)
            for (int X = 0; X < m_n; ++X) {
                const std::size_t i = static_cast<std::size_t>(Y * m_n + X);
                const float g = m_glow[i];
                if (g <= 0.02f || m_img.pixel(X, Y).a) continue;
                const Rgba8 c = m_glowColour[i];
                m_isGlow[i] = 1;
                if (mode == Glow::Dither) {
                    // Sparse light: at most a quarter of the pixels, thinning
                    // outwards, so it reads as a haze and not as a grid.
                    if (pass(X, Y, std::min(0.27, static_cast<double>(g) * 0.3))) m_img.setPixel(X, Y, c);
                } else {
                    m_img.setPixel(X, Y, Rgba8{c.r, c.g, c.b, static_cast<std::uint8_t>(std::min(1.0f, g) * 170.0f)});
                }
            }
        return m_img;
    }

private:
    int m_n;
    double m_r;
    Image m_img;
    std::vector<float> m_glow, m_glowBest;
    std::vector<Rgba8> m_glowColour;
    std::vector<std::uint8_t> m_isGlow;
};

struct Ctx {
    Ramp A, B, S;        // main colours, accent, smoke
    unsigned seed = 1;
    int size = 64;
    int frame = 0, frames = 1;
    double n(int i, int salt) const { return hash01(static_cast<unsigned>(i), static_cast<unsigned>(salt), seed); }
    // More pixels, more particles.
    int count(int base) const { return std::max(3, static_cast<int>(std::lround(base * size / 64.0))); }
};

// A cloud of lumps shaded in three tones, lit from the upper left.
struct Lump {
    double x, y, r;
};
void cloud(Painter& p, const std::vector<Lump>& lumps, Rgba8 dark, Rgba8 mid, Rgba8 light, double a = 1, bool core = true) {
    for (const Lump& l : lumps) p.disc(l.x, l.y, l.r, dark, a);
    for (const Lump& l : lumps) p.disc(l.x - l.r * 0.12, l.y + l.r * 0.14, l.r * 0.72, mid, a);
    if (core)
        for (const Lump& l : lumps) p.disc(l.x - l.r * 0.22, l.y + l.r * 0.26, l.r * 0.4, light, a);
}

// Sparks thrown out from a point: fast at first, slowing, sinking, each
// with a trail; they fade by dropping pixels.
void shell(Painter& p, const Ctx& o, double u, double cx, double cy, int count, int salt, double s0, double s1, const Ramp& r,
           double gravity = 0.35, double trail = 0.1, double arc0 = 0, double arc1 = kTau, bool sparkle = true) {
    if (u <= 0 || u >= 1) return;
    auto place = [&](int i, double v, double& x, double& y) {
        const double ang = lerp(arc0, arc1, (i + o.n(i, salt)) / count);
        const double spd = lerp(s0, s1, o.n(i, salt + 1));
        const double d = spd * (1 - std::exp(-4 * v)) / (1 - std::exp(-4.0));
        x = cx + std::cos(ang) * d;
        y = cy + std::sin(ang) * d - gravity * v * v;
    };
    for (int i = 0; i < count; ++i) {
        const double life = 0.7 + 0.3 * o.n(i, salt + 2);
        if (u >= life) continue;
        const double k = u / life;
        double x1, y1, x0, y0;
        place(i, u, x1, y1);
        place(i, std::max(0.0, u - trail * (1 - 0.6 * k)), x0, y0);
        const double a = 1 - smooth(0.55, 1.0, k);
        p.streak(x0, y0, x1, y1, r, lerp(0.4, 0.1, k), lerp(1.0, 0.45, k), a * 0.3, a);
        if (sparkle && k < 0.45 && o.n(i, salt + 3) > 0.7) p.plus(x1, y1, kWhite, at(r, 0.95), a);
        else if (k < 0.6) p.dot(x1, y1, kWhite, a);
    }
}

using Fn = void (*)(Painter&, double, const Ctx&);

// ---- Explosions ------------------------------------------------------------

void fireworkBurst(Painter& p, double t, const Ctx& o) {
    const double tb = 0.2;
    if (t < tb) {   // the rocket climbs
        const double u = t / tb, y = lerp(-0.95, 0.12, easeOut(u));
        p.streak(0.02 * std::sin(u * 9), y - 0.22 * (1 - u * 0.5), 0, y, o.A, 0.2, 0.9, 0.4, 1);
        p.dot(0, y, kWhite);
        p.glow(0, y, 0.2, o.A[2], 0.6);
        return;
    }
    const double u = (t - tb) / (1 - tb), cy = 0.12;
    p.glow(0, cy, 0.95, o.B[1], 1.1 * (1 - u) * (1 - u));
    shell(p, o, u, 0, cy, o.count(46), 10, 0.6, 0.95, o.A, 0.34, 0.3);
    shell(p, o, u, 0, cy, o.count(24), 20, 0.25, 0.62, o.B, 0.3, 0.24);
    if (u < 0.1) {   // white only on the burst itself
        p.disc(0, cy, 0.05 + 0.9 * u, kWhite);
        p.plus(0, cy, kWhite, kWhite, 1, static_cast<int>(std::lround(14 * (1 - u * 6) * o.size / 96.0)));
        p.glow(0, cy, 0.5, o.A[4], 1.5);
    }
}

void explosion(Painter& p, double t, const Ctx& o) {
    const double cy = -0.15;
    p.ring(0, -0.6, 1.05 * easeOut(t * 1.4), 0.3 * easeOut(t * 1.4), 0.05 * (1 - t), o.S[4], 0.8 * (1 - smooth(0.2, 0.7, t)));
    std::vector<Lump> lumps;
    const double grow = smooth(0, 0.14, t), shrink = 1 - 0.5 * smooth(0.45, 1, t);
    for (int i = 0; i < 8; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / 8, far = 0.4 * easeOut(t * 1.6) * (0.35 + 0.65 * o.n(i, 2));
        lumps.push_back({std::cos(ang) * far, cy + std::sin(ang) * far * 0.8 + 0.3 * t, (0.2 + 0.14 * o.n(i, 3)) * grow * shrink});
    }
    lumps.push_back({0, cy + 0.3 * t, 0.3 * grow * shrink});
    const double heat = 1 - smooth(0.05, 0.6, t), a = 1 - smooth(0.6, 0.98, t);
    if (heat > 0.25) cloud(p, lumps, at(o.A, heat * 0.75 - 0.15), at(o.A, heat * 0.9 + 0.05), at(o.A, heat + 0.2), a);
    else cloud(p, lumps, o.S[1], o.S[2], heat > 0.08 ? o.A[2] : o.S[3], a, t < 0.8);
    shell(p, o, t * 1.5, 0, cy, o.count(26), 30, 0.6, 1.1, o.A, 0.5, 0.14, 0, kTau, false);
    p.glow(0, cy, 1.0, o.A[2], 1.4 * (1 - smooth(0, 0.5, t)));
    if (t < 0.09) {
        p.disc(0, cy, 0.2 + 3.5 * t, kWhite);
        p.plus(0, cy, kWhite, kWhite, 1, static_cast<int>(std::lround(22 * o.size / 64.0)));
    }
}

void shockwave(Painter& p, double t, const Ctx& o) {
    for (int k = 0; k < 2; ++k) {
        const double u = clamp01((t - 0.12 * k) / (1 - 0.12 * k));
        if (u <= 0) continue;
        const double r = 0.96 * easeOut(u), a = 1 - smooth(0.35, 1, u);
        p.ring(0, -0.25, r, r * 0.38, 0.13 * (1 - u) + 0.02, at(o.A, 0.45 - 0.2 * k), a * 0.8);
        p.ring(0, -0.25, r, r * 0.38, 0.03, k ? o.A[4] : kWhite, a);
    }
    const int n = o.count(18);
    for (int i = 0; i < n; ++i) {   // grit thrown off the front
        const double ang = kTau * (i + o.n(i, 1)) / n, r = 0.9 * easeOut(t) * (0.8 + 0.3 * o.n(i, 2));
        p.dot(std::cos(ang) * r, -0.25 + std::sin(ang) * r * 0.38 + 0.25 * std::sin(kPi * t) * o.n(i, 3), o.A[3], 1 - smooth(0.4, 0.9, t));
    }
    p.glow(0, -0.25, 0.5, o.A[2], 1 - smooth(0, 0.4, t));
}

void smokePuff(Painter& p, double t, const Ctx& o) {
    std::vector<Lump> lumps;
    for (int i = 0; i < 6; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / 6, far = (0.12 + 0.3 * easeOut(t)) * (0.4 + 0.6 * o.n(i, 2));
        lumps.push_back({std::cos(ang) * far, -0.35 + std::sin(ang) * far * 0.6 + 0.55 * t * (0.6 + 0.4 * o.n(i, 4)),
                         (0.16 + 0.12 * o.n(i, 3)) * (0.5 + 0.7 * easeOut(t * 2)) * (1 - 0.45 * smooth(0.5, 1, t))});
    }
    cloud(p, lumps, o.A[1], o.A[3], o.A[4], 1 - smooth(0.35, 0.97, t), t < 0.7);
}

void dustLanding(Painter& p, double t, const Ctx& o) {
    // Two low banks of dust rolling outwards along the ground.
    for (int side = -1; side <= 1; side += 2) {
        std::vector<Lump> lumps;
        for (int i = 0; i < 7; ++i) {
            const int id = i + (side > 0 ? 10 : 0);
            const double far = 0.08 + (0.1 + 0.11 * i + 0.1 * o.n(id, 1)) * easeOut(t), lift = (0.04 + 0.2 * o.n(id, 2)) * easeOut(t) * (i / 6.0);
            // Big near the feet, small at the leading edge.
            lumps.push_back({side * far, -0.6 + lift, (0.11 - 0.011 * i + 0.03 * o.n(id, 3)) * (0.55 + 0.6 * easeOut(t * 2.5)) * (1 - 0.5 * smooth(0.5, 1, t))});
        }
        const double a = 1 - smooth(0.3, 0.95, t);
        for (const Lump& l : lumps) p.disc(l.x, l.y, l.r, o.A[2], a);
        for (const Lump& l : lumps) p.disc(l.x - l.r * 0.12, l.y + l.r * 0.16, l.r * 0.7, o.A[3], a);
        if (t < 0.55)
            for (const Lump& l : lumps) p.disc(l.x - l.r * 0.22, l.y + l.r * 0.28, l.r * 0.36, o.A[4], a);
    }
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {   // grit
        const double dir = i % 2 ? 1 : -1, far = (0.3 + 0.6 * o.n(i, 5)) * easeOut(t);
        p.dot(dir * far, -0.62 + 0.3 * std::sin(kPi * clamp01(t * 1.3)) * o.n(i, 6), o.A[4], 1 - smooth(0.4, 0.9, t));
    }
}

// ---- Fire --------------------------------------------------------------------

// Hot blobs rising and shrinking; drawn dark to light so the body is one
// shape with a bright core.
void flameBody(Painter& p, double t, const Ctx& o, int count, double baseY, double width, double height, double a = 1,
               double taper = 1.15, double converge = 1.1) {
    struct Blob {
        double x, y, r, u;
    };
    std::vector<Blob> blobs;
    for (int i = 0; i < count; ++i) {
        const double u = fract(t * (1 + static_cast<int>(o.n(i, 1) * 2)) + o.n(i, 2));
        const double x0 = (o.n(i, 3) - 0.5) * width, reach = 0.55 + 0.45 * o.n(i, 4);
        blobs.push_back({x0 * std::pow(1 - u, converge) + 0.08 * width * 2 * std::sin(kTau * (u * 1.3 + o.n(i, 5))) * u,
                         baseY + height * reach * std::pow(u, 0.85), (0.34 * width + 0.02) * std::pow(1 - u, taper) + 0.012, u});
    }
    // The bed the flames stand on: one solid shape, no gaps between tongues.
    p.disc(0, baseY + 0.1 * width, 0.56 * width, 0.3 * width, at(o.A, 0.36), a);
    p.disc(0, baseY + 0.1 * width, 0.42 * width, 0.2 * width, at(o.A, 0.62), a);
    for (const Blob& b : blobs) p.disc(b.x, b.y, b.r, at(o.A, 0.36 - 0.3 * b.u), a);
    for (const Blob& b : blobs)
        if (b.u < 0.8) p.disc(b.x, b.y - b.r * 0.15, b.r * 0.68, at(o.A, 0.62 - 0.3 * b.u), a);
    for (const Blob& b : blobs)
        if (b.u < 0.5) p.disc(b.x, b.y - b.r * 0.25, b.r * 0.4, at(o.A, 0.9 - 0.3 * b.u), a);
    for (const Blob& b : blobs)
        if (b.u < 0.22 && a >= 1) p.disc(b.x, b.y - b.r * 0.3, b.r * 0.2, kWhite);   // the white heart goes first
}

void risingSparks(Painter& p, double t, const Ctx& o, int count, int salt, double baseY, double top, double width, const Ramp& r) {
    for (int i = 0; i < count; ++i) {
        const double u = fract(t * (1 + static_cast<int>(o.n(i, salt) * 2)) + o.n(i, salt + 1));
        const double x = (o.n(i, salt + 2) - 0.5) * width + 0.07 * std::sin(kTau * (u * 2 + o.n(i, salt + 3)));
        const double y = lerp(baseY, top, u), a = smooth(0, 0.08, u) * (1 - smooth(0.6, 1, u));
        if (u < 0.3 && o.n(i, salt + 4) > 0.7) p.plus(x, y, kWhite, at(r, 0.8), a);
        else p.dot(x, y, at(r, 1.0 - 0.75 * u), a);
    }
}

void flame(Painter& p, double t, const Ctx& o) {
    p.glow(0, -0.45, 0.85, o.A[1], 0.75 + 0.15 * std::sin(kTau * t * 2));
    flameBody(p, t, o, o.count(44), -0.78, 0.62, 1.45);
    risingSparks(p, t, o, o.count(7), 40, -0.2, 0.98, 0.8, o.A);
}

void embers(Painter& p, double t, const Ctx& o) { risingSparks(p, t, o, o.count(24), 1, -1.0, 1.02, 1.7, o.A); }

void firePillar(Painter& p, double t, const Ctx& o) {
    const double up = easeOut(t * 3.2), w = 0.16 + 0.3 * std::pow(std::sin(kPi * clamp01(t * 1.08)), 0.6);
    const double a = 1 - smooth(0.72, 0.98, t);
    p.ring(0, -0.8, 0.75 * easeOut(t * 2), 0.2 * easeOut(t * 2), 0.04, o.A[3], 1 - smooth(0.2, 0.7, t));
    p.glow(0, -0.5, 0.8, o.A[1], a * 0.8);
    // A column: the fire keeps its width all the way up and only the top licks in.
    flameBody(p, t * 3, o, o.count(150), -0.82, w * 1.5, 1.95 * up, a, 0.3, 0.12);
    if (a >= 1)
        p.each(-w * 0.6, -0.8, w * 0.6, -0.8 + 1.1 * up, [&](int X, int Y, double u, double v) {   // the white-hot heart
            const double k = (v + 0.8) / std::max(1e-6, 1.1 * up);
            if (k < 0 || k > 1) return;
            const double half = w * 0.55 * std::pow(1 - k, 0.6) * (0.8 + 0.2 * std::sin(v * 14 - t * 40));
            if (std::abs(u) <= half) p.put(X, Y, std::abs(u) < half * 0.55 ? kWhite : o.A[5]);
        });
    shell(p, o, t * 1.3, 0, -0.75, o.count(14), 60, 0.5, 1.0, o.A, 0.6, 0.12, kPi * 0.2, kPi * 0.8, false);
}

// ---- Magic -------------------------------------------------------------------

void magicBurst(Painter& p, double t, const Ctx& o) {
    const double r = 0.88 * easeOut(t), a = 1 - smooth(0.4, 1, t);
    p.glow(0, 0, 0.9, o.A[1], 1.2 * (1 - t));
    p.ring(0, 0, r, r, 0.1 * (1 - t) + 0.02, o.A[2], a * 0.7);
    p.ring(0, 0, r, r, 0.03, o.A[4], a);
    const int n = o.count(22);
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / n, d = (0.25 + 0.6 * o.n(i, 2)) * easeOut(t * 1.2);
        const bool lit = ((o.frame + i) & 1) != 0;
        const double x = std::cos(ang) * d, y = std::sin(ang) * d;
        if (lit && t < 0.75) p.plus(x, y, kWhite, o.A[4], a);
        else p.dot(x, y, o.A[4], a);
    }
    if (t < 0.15) p.plus(0, 0, kWhite, kWhite, 1, static_cast<int>(std::lround(lerp(6, 2, t / 0.15) * o.size / 64.0)));
    if (t < 0.25) p.disc(0, 0, 0.16 * (1 - t / 0.25), kWhite);
}

void healAura(Painter& p, double t, const Ctx& o) {
    const double pulse = 0.5 + 0.5 * std::sin(kTau * t);
    p.glow(0, -0.7, 0.75, o.A[1], 0.6 + 0.3 * pulse);
    p.ring(0, -0.7, 0.72, 0.2, 0.05, at(o.A, 0.4 + 0.3 * pulse), 0.9);
    p.ring(0, -0.7, 0.5, 0.14, 0.03, at(o.A, 0.6 + 0.3 * (1 - pulse)), 0.6);
    const int n = o.count(11);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), x = (o.n(i, 2) - 0.5) * 1.15 + 0.04 * std::sin(kTau * (u + o.n(i, 3)));
        const double y = -0.7 + 1.5 * u, a = smooth(0, 0.1, u) * (1 - smooth(0.6, 1, u));
        p.streak(x, y - 0.14, x, y, o.A, 0.1, 0.5, 0, a * 0.6);
        if (u < 0.65) p.plus(x, y, kWhite, at(o.A, 0.8), a);
        else p.dot(x, y, o.A[4], a);
    }
}

void portal(Painter& p, double t, const Ctx& o) {
    const double rx = 0.52, ry = 0.84, pulse = 0.5 + 0.5 * std::sin(kTau * t);
    p.glow(0, 0, 1.0, o.A[1], 0.9 + 0.2 * pulse);
    p.disc(0, 0, rx, ry, o.A[0]);
    p.disc(0, 0, rx * 0.72, ry * 0.72, o.A[1], 0.5);
    const int n = o.count(46);
    for (int i = 0; i < n; ++i) {   // matter spiralling in
        const double u = fract(t + o.n(i, 1)), turn = o.n(i, 2) * kTau;
        auto at2 = [&](double v, double& x, double& y) {
            const double rad = std::pow(1 - v, 0.8), ang = turn + 5.5 * v;
            x = std::cos(ang) * rad * rx * 0.95;
            y = std::sin(ang) * rad * ry * 0.95;
        };
        double x0, y0, x1, y1;
        at2(std::max(0.0, u - 0.07), x0, y0);
        at2(u, x1, y1);
        p.streak(x0, y0, x1, y1, o.A, 0.25 + 0.3 * u, 0.45 + 0.55 * u, 0.4, smooth(0, 0.1, u));
    }
    p.ring(0, 0, rx, ry, 0.07, o.A[2]);
    p.ring(0, 0, rx, ry, 0.03, at(o.A, 0.7 + 0.25 * pulse));
    for (int i = 0; i < 3; ++i) {   // lights running round the rim
        const double ang = kTau * (t + i / 3.0);
        p.plus(std::cos(ang) * rx * 0.97, std::sin(ang) * ry * 0.97, kWhite, o.A[5]);
    }
    p.disc(0, 0, 0.06 + 0.02 * pulse, 0.1 + 0.03 * pulse, kWhite);
}

void chargeUp(Painter& p, double t, const Ctx& o) {
    const double build = smooth(0, 0.78, t);
    p.glow(0, 0, 0.3 + 0.6 * build, o.A[1], (0.5 + 0.9 * build) * (1 - smooth(0.8, 0.98, t)));
    const int n = o.count(40);
    for (int i = 0; i < n; ++i) {   // motes pulled to the centre
        const double start = o.n(i, 1) * 0.52, u = (t - start) / 0.26;
        if (u <= 0 || u >= 1) continue;
        const double ang = o.n(i, 2) * kTau, r1 = 0.95 * std::pow(1 - u, 1.4), r0 = 0.95 * std::pow(1 - std::max(0.0, u - 0.18), 1.4);
        p.streak(std::cos(ang) * r0, std::sin(ang) * r0, std::cos(ang) * r1, std::sin(ang) * r1, o.A, 0.3, 0.95, 0.3, 1);
    }
    if (t < 0.78) {
        const double r = 0.05 + 0.2 * build + 0.02 * std::sin(t * 40);
        p.disc(0, 0, r, o.A[3]);
        p.disc(0, 0, r * 0.7, o.A[5]);
        p.disc(0, 0, r * 0.4, kWhite);
    } else {   // release
        const double u = (t - 0.78) / 0.22;
        p.ring(0, 0, 0.3 + 0.65 * easeOut(u), 0.3 + 0.65 * easeOut(u), 0.07 * (1 - u), u < 0.4 ? kWhite : o.A[4], 1 - smooth(0.3, 0.95, u));
        if (u < 0.5) p.plus(0, 0, kWhite, kWhite, 1, static_cast<int>(std::lround(12 * (1 - u * 2) * o.size / 64.0)));
        if (u < 0.3) p.disc(0, 0, 0.3 * (1 - u / 0.3), kWhite);
    }
}

void levelUp(Painter& p, double t, const Ctx& o) {
    const double w = 0.42 * std::pow(std::sin(kPi * clamp01(t * 1.05)), 0.5), a = 1 - smooth(0.7, 0.98, t);
    p.glow(0, -0.5, 0.8, o.A[1], a * 0.8);
    p.each(-w, -0.8, w, 1, [&](int X, int Y, double u, double v) {   // the column of light
        if (std::abs(u) > w || v < -0.8) return;
        const double k = 1 - std::abs(u) / w, rise = fract(v * 1.5 - t * 3);
        const double edge = a < 1 ? a : 1.0;
        if (k > 0.72) p.put(X, Y, a < 1 ? o.A[4] : kWhite, edge);
        else if (k > 0.45) p.put(X, Y, at(o.A, 0.6 + 0.4 * rise), edge);
        else p.put(X, Y, at(o.A, 0.3 + 0.5 * k), a * (0.2 + 1.3 * k + 0.2 * rise));
    });
    const double r = 0.9 * easeOut(t * 1.6);
    p.ring(0, -0.8, r, r * 0.26, 0.05, o.A[4], 1 - smooth(0.3, 0.8, t));
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {
        const double u = clamp01(t * 1.3 - o.n(i, 1) * 0.3), x = (o.n(i, 2) - 0.5) * 1.5, y = -0.8 + 1.75 * easeOut(u) * (0.4 + 0.6 * o.n(i, 3));
        if (u <= 0) continue;
        if (((o.frame + i) & 1) != 0) p.plus(x, y, kWhite, o.A[4], a);
        else p.dot(x, y, o.A[5], a);
    }
}

void teleport(Painter& p, double t, const Ctx& o) {
    const double w = 0.34 * std::pow(1 - t, 0.7), a = 1 - smooth(0.85, 1, t);
    p.glow(0, 0, 0.9, o.A[1], 1 - t);
    p.each(-w, -0.9, w, 1, [&](int X, int Y, double u, double) {
        if (std::abs(u) > w) return;
        const double k = 1 - std::abs(u) / std::max(w, 1e-6);
        p.put(X, Y, k > 0.55 ? kWhite : at(o.A, 0.35 + 0.8 * k), a * (0.45 + 0.6 * k));
    });
    if (w < 1.5 * p.unit()) p.line(0, -0.9, 0, 1, kWhite, a);
    for (int i = 0; i < 3; ++i) {   // rings sliding up the beam
        const double v = fract(t * 2 + i / 3.0), y = -0.85 + 1.8 * v;
        p.ring(0, y, w + 0.2, 0.07, 0.035, o.A[4], a * (1 - v) * 0.95);
    }
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * 2 + o.n(i, 1));
        p.dot((o.n(i, 2) - 0.5) * (w * 2 + 0.5), -0.9 + 1.9 * u, o.A[5], a * (1 - u));
    }
}

void shield(Painter& p, double t, const Ctx& o) {
    const double r = 0.82, band = lerp(-1.1, 1.1, t);
    p.glow(0, 0, 1.0, o.A[1], 0.55);
    p.each(-r, -r, r, r, [&](int X, int Y, double u, double v) {
        const double d = std::hypot(u, v) / r;
        if (d > 1) return;
        const double sweep = 1 - clamp01(std::abs(v - band - u * 0.35) / 0.16);   // a sheen crossing the bubble
        p.put(X, Y, o.A[2], 0.1 + 0.25 * d * d);
        if (sweep > 0) p.put(X, Y, at(o.A, 0.55 + 0.4 * sweep), sweep * (0.25 + 0.6 * d));
    });
    p.ring(0, 0, r, r, 0.045, o.A[3]);
    p.ring(0, 0, r, r, 0.02, o.A[4]);
    for (int i = -3; i <= 3; ++i) {   // highlight on the upper left
        const double ang = kPi * 0.75 + i * 0.07;
        p.dot(std::cos(ang) * r * 0.86, std::sin(ang) * r * 0.86, kWhite);
    }
    for (int i = 0; i < 2; ++i) {
        const double ang = kTau * (t + i * 0.5);
        p.plus(std::cos(ang) * r * 0.985, std::sin(ang) * r * 0.985, kWhite, o.A[5]);
    }
}

// ---- Ice ---------------------------------------------------------------------

void iceShatter(Painter& p, double t, const Ctx& o) {
    p.glow(0, 0, 0.8, o.A[2], 1.2 * (1 - smooth(0, 0.5, t)));
    const int n = o.count(15);
    for (int i = 0; i < n; ++i) {   // shards tumbling out and down
        const double ang = kTau * (i + o.n(i, 1)) / n, spd = 0.45 + 0.5 * o.n(i, 2), d = spd * easeOut(t);
        const double x = std::cos(ang) * d, y = std::sin(ang) * d - 0.75 * t * t;
        const double spin = o.n(i, 3) * kTau + t * (6 + 8 * o.n(i, 4)), len = (0.06 + 0.1 * o.n(i, 5)) * (1 - 0.3 * t);
        const double a = 1 - smooth(0.6, 0.98, t), hx = std::cos(spin) * len, hy = std::sin(spin) * len;
        p.streak(x - hx, y - hy, x + hx, y + hy, o.A, 0.4, 1.0, a, a);
        p.streak(x - hx, y - hy - p.unit(), x + hx * 0.4, y + hy * 0.4 - p.unit(), o.A, 0.3, 0.6, a, a);
        p.dot(x + hx, y + hy, kWhite, a);
    }
    shell(p, o, t * 1.3, 0, 0, o.count(18), 50, 0.3, 0.9, o.A, 0.6, 0.05, 0, kTau, true);
    if (t < 0.12) {
        p.disc(0, 0, 0.1 + 1.6 * t, kWhite);
        p.plus(0, 0, kWhite, kWhite, 1, static_cast<int>(std::lround(8 * o.size / 64.0)));
    }
}

void frostNova(Painter& p, double t, const Ctx& o) {
    const double r = 0.95 * easeOut(t), sq = 0.4, cy = -0.2, a = 1 - smooth(0.55, 0.98, t);
    p.glow(0, cy, 0.9, o.A[1], 1 - t);
    p.ring(0, cy, r, r * sq, 0.16 * (1 - t) + 0.02, o.A[2], a * 0.6);
    p.ring(0, cy, r, r * sq, 0.035, o.A[5], a);
    const int n = o.count(18);
    for (int i = 0; i < n; ++i) {   // crystals standing on the front
        const double ang = kTau * (i + 0.5 * o.n(i, 1)) / n, x = std::cos(ang) * r, y = cy + std::sin(ang) * r * sq;
        const double h = (0.1 + 0.22 * o.n(i, 2)) * std::sin(kPi * clamp01(t * 1.1));
        p.streak(x, y, x + std::cos(ang) * 0.04, y + h, o.A, 0.45, 1.0, a, a);
        p.dot(x + std::cos(ang) * 0.04, y + h, kWhite, a);
    }
    const int m = o.count(26);
    for (int i = 0; i < m; ++i) {   // frost left on the ground
        const double rr = o.n(i, 3) * r * 0.9, ang = o.n(i, 4) * kTau;
        p.dot(std::cos(ang) * rr, cy + std::sin(ang) * rr * sq, o.A[4], a * 0.8);
    }
}

// ---- Lightning ---------------------------------------------------------------

// A jagged path between two points; `variant` re-rolls the shape.
void bolt(Painter& p, const Ctx& o, double x0, double y0, double x1, double y1, int variant, double jag, Rgba8 halo, Rgba8 core,
          double a = 1, double until = 1) {
    const int segs = std::max(4, static_cast<int>(std::hypot(x1 - x0, y1 - y0) * o.size / 9));
    const double nx = -(y1 - y0), ny = x1 - x0, len = std::max(1e-6, std::hypot(nx, ny));
    double px = x0, py = y0;
    for (int k = 1; k <= segs; ++k) {
        const double f = static_cast<double>(k) / segs;
        if (f > until) break;
        const double off = k == segs ? 0 : (o.n(k, 100 + variant) - 0.5) * 2 * jag * std::sin(kPi * f * 0.9 + 0.15);
        const double qx = lerp(x0, x1, f) + nx / len * off, qy = lerp(y0, y1, f) + ny / len * off;
        const double u = p.unit();
        p.line(px - u, py, qx - u, qy, halo, a * 0.8);
        p.line(px + u, py, qx + u, qy, halo, a * 0.8);
        p.line(px, py, qx, qy, core, a);
        px = qx;
        py = qy;
    }
}

void lightningStrike(Painter& p, double t, const Ctx& o) {
    const double gx = 0.05, gy = -0.82, sx = (o.n(0, 7) - 0.5) * 0.7;
    if (t < 0.12) {   // the leader comes down
        bolt(p, o, sx, 1.0, gx, gy, 0, 0.16, o.A[2], o.A[3], 1, t / 0.12);
        return;
    }
    const double a = t < 0.4 ? 1.0 : 1 - smooth(0.4, 0.95, t);
    const bool flick = t < 0.45 || (o.frame & 1) == 0;
    p.glow(gx, gy, 0.95, o.A[2], 1.6 * (1 - smooth(0.12, 0.7, t)));
    p.glow(sx * 0.5, 0.1, 1.0, o.A[1], 0.9 * (1 - smooth(0.12, 0.6, t)));
    if (flick) {
        const int v = t < 0.3 ? 0 : 1 + (o.frame / 2) % 3;
        bolt(p, o, sx, 1.0, gx, gy, v, 0.16, t < 0.4 ? o.A[3] : o.A[2], t < 0.4 ? kWhite : o.A[4], a);
        if (t < 0.5) {   // forks
            bolt(p, o, lerp(sx, gx, 0.4), lerp(1.0, gy, 0.4), gx + 0.55, 0.0, 10 + v, 0.1, o.A[2], o.A[4], a * 0.9);
            bolt(p, o, lerp(sx, gx, 0.6), lerp(1.0, gy, 0.6), gx - 0.45, -0.45, 20 + v, 0.08, o.A[2], o.A[4], a * 0.9);
        }
    }
    const double u = (t - 0.12) / 0.88;
    p.ring(gx, gy, 0.7 * easeOut(u * 1.5), 0.16 * easeOut(u * 1.5), 0.04, o.A[4], 1 - smooth(0.1, 0.6, u));
    shell(p, o, u * 1.4, gx, gy, o.count(12), 70, 0.3, 0.8, o.A, 0.9, 0.1, kPi * 0.1, kPi * 0.9, false);
    if (t < 0.22) p.disc(gx, gy, 0.16, 0.1, kWhite);
}

void electricOrb(Painter& p, double t, const Ctx& o) {
    const double pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.glow(0, 0, 0.95, o.A[1], 0.9 + 0.3 * pulse);
    const int roll = o.frame / 2;   // arcs hold for two frames, then jump
    for (int i = 0; i < 6; ++i) {
        const double ang = (i + o.n(i * 31 + roll, 1)) / 6.0 * kTau, far = 0.5 + 0.4 * o.n(i * 31 + roll, 2);
        if (o.n(i * 31 + roll, 3) < 0.25) continue;
        bolt(p, o, 0, 0, std::cos(ang) * far, std::sin(ang) * far, i * 7 + roll * 13, 0.12, o.A[2], o.A[4]);
        p.dot(std::cos(ang) * far, std::sin(ang) * far, kWhite);
    }
    const double r = 0.2 + 0.03 * pulse;
    p.disc(0, 0, r, o.A[3]);
    p.disc(0, 0, r * 0.72, o.A[5]);
    p.disc(0, 0, r * 0.42, kWhite);
}

// ---- Water -------------------------------------------------------------------

void splash(Painter& p, double t, const Ctx& o) {
    const double gy = -0.62;
    const double jet = 0.95 * std::sin(kPi * clamp01(t * 1.7));   // the column that jumps up
    if (jet > 0.02) {
        p.each(-0.12, gy, 0.12, gy + jet, [&](int X, int Y, double u, double v) {
            const double k = (v - gy) / jet;
            if (k < 0 || k > 1 || std::abs(u) > 0.11 * (1 - 0.75 * k)) return;
            p.put(X, Y, std::abs(u) < 0.04 * (1 - 0.5 * k) ? o.A[5] : o.A[3]);
        });
        p.dot(0, gy + jet, kWhite);
    }
    const int n = o.count(18);
    for (int i = 0; i < n; ++i) {   // drops on arcs
        const double ang = lerp(kPi * 0.2, kPi * 0.8, (i + o.n(i, 1)) / n), spd = 2.0 + 1.3 * o.n(i, 2);
        auto pos = [&](double v, double& x, double& y) {
            x = std::cos(ang) * spd * v * 0.7;
            y = gy + std::sin(ang) * spd * v - 2.9 * v * v;
        };
        double x0, y0, x1, y1;
        pos(std::max(0.0, t - 0.05), x0, y0);
        pos(t, x1, y1);
        if (y1 < gy) continue;
        p.streak(x0, y0, x1, y1, o.A, 0.35, 0.8, 0.5, 1);
        p.disc(x1, y1, o.n(i, 3) > 0.5 ? 0.035 : 0.02, o.A[4]);
        p.dot(x1, y1, kWhite);
    }
    for (int k = 0; k < 2; ++k) {   // ripples
        const double u = clamp01(t * 1.2 - 0.25 * k);
        if (u > 0) p.ring(0, gy, 0.85 * easeOut(u), 0.2 * easeOut(u), 0.03, at(o.A, 0.75 - 0.2 * k), 1 - smooth(0.3, 0.95, u));
    }
}

void rain(Painter& p, double t, const Ctx& o) {
    const double gy = -0.88;
    const int n = o.count(22);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * (1 + static_cast<int>(o.n(i, 1) * 2)) + o.n(i, 2)), x0 = o.n(i, 3) * 2.6 - 1.0;
        const double fall = 0.82, lean = -0.35;
        if (u < fall) {
            const double k = u / fall, y = lerp(1.15, gy, k), x = x0 + lean * k;
            p.streak(x - lean * 0.09, y + 0.18, x, y, o.A, 0.3, 0.75, 0.3, 1);
        } else {   // the drop breaks on the ground
            const double k = (u - fall) / (1 - fall), x = x0 + lean;
            p.dot(x - 0.03 - 0.07 * k, gy + 0.09 * std::sin(kPi * k), o.A[5], 1 - k * 0.5);
            p.dot(x + 0.03 + 0.07 * k, gy + 0.07 * std::sin(kPi * k), o.A[4], 1 - k * 0.5);
            if (k < 0.5) p.dot(x, gy, kWhite);
        }
    }
}

void bubbles(Painter& p, double t, const Ctx& o) {
    const int n = o.count(9);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), x = (o.n(i, 2) - 0.5) * 1.5 + 0.07 * std::sin(kTau * (u * 2 + o.n(i, 3)));
        const double y = -0.95 + 1.75 * u, r = (0.05 + 0.09 * o.n(i, 4)) * (0.6 + 0.4 * u);
        if (u < 0.9) {
            p.disc(x, y, r, o.A[1], 0.3);
            p.ring(x, y, r, r, 0.02, o.A[4], smooth(0, 0.08, u));
            p.dot(x - r * 0.45, y + r * 0.45, kWhite);
        } else {   // pop
            const double k = (u - 0.9) / 0.1;
            for (int j = 0; j < 6; ++j) {
                const double ang = kTau * j / 6;
                p.dot(x + std::cos(ang) * r * (1 + k), y + std::sin(ang) * r * (1 + k), o.A[5], 1 - k);
            }
        }
    }
}

// ---- Weather and nature --------------------------------------------------------

void snow(Painter& p, double t, const Ctx& o) {
    const int n = o.count(30);
    for (int i = 0; i < n; ++i) {
        const double near = o.n(i, 1), u = fract(t * (near > 0.6 ? 2 : 1) + o.n(i, 2));
        const double x = o.n(i, 3) * 2.2 - 1.1 + 0.09 * std::sin(kTau * (u * 2 + o.n(i, 4))), y = 1.08 - 2.16 * u;
        if (near > 0.8) p.plus(x, y, kWhite, o.A[3]);
        else p.dot(x, y, near > 0.4 ? o.A[5] : o.A[2]);
    }
}

void leaves(Painter& p, double t, const Ctx& o) {
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), sway = std::sin(kTau * (u * 2 + o.n(i, 2)));
        const double x = o.n(i, 3) * 2.0 - 1.0 + 0.2 * sway + 0.3 * u, y = 1.1 - 2.2 * u - 0.05 * std::abs(sway);
        const double tilt = sway * 1.1, len = 0.055 + 0.03 * o.n(i, 4);
        const double hx = std::cos(tilt) * len, hy = std::sin(tilt) * len, shade = 0.3 + 0.5 * o.n(i, 5);
        p.streak(x - hx, y - hy, x + hx, y + hy, o.A, shade, shade + 0.2);
        p.streak(x - hx * 0.6, y - hy * 0.6 - p.unit(), x + hx * 0.6, y + hy * 0.6 - p.unit(), o.A, shade - 0.15, shade);
    }
}

void fireflies(Painter& p, double t, const Ctx& o) {
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double x = (o.n(i, 1) - 0.5) * 1.6 + 0.16 * std::sin(kTau * (t * (1 + static_cast<int>(o.n(i, 2) * 2)) + o.n(i, 3)));
        const double y = (o.n(i, 4) - 0.5) * 1.6 + 0.12 * std::sin(kTau * (t * (1 + static_cast<int>(o.n(i, 5) * 2)) + o.n(i, 6)));
        const double lit = 0.5 + 0.5 * std::sin(kTau * (t * (1 + static_cast<int>(o.n(i, 7) * 2)) + o.n(i, 8)));
        if (lit > 0.55) {
            p.glow(x, y, 0.2 + 0.12 * lit, o.A[2], 1.3 * lit);
            p.dot(x, y, lit > 0.85 ? kWhite : o.A[5]);
        } else {
            p.dot(x, y, o.A[1], 0.35 + lit);
        }
    }
}

// ---- Combat ------------------------------------------------------------------

void hitSpark(Painter& p, double t, const Ctx& o) {
    p.glow(0, 0, 0.6, o.A[2], 1.3 * (1 - smooth(0, 0.5, t)));
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + 0.6 * o.n(i, 1)) / n, far = 0.5 + 0.45 * o.n(i, 2);
        const double d1 = 0.12 + far * easeOut(t * 1.2), d0 = 0.12 + far * easeOut(std::max(0.0, t * 1.2 - 0.3));
        const double a = 1 - smooth(0.55, 1, t);
        p.streak(std::cos(ang) * d0, std::sin(ang) * d0, std::cos(ang) * d1, std::sin(ang) * d1, o.A, 0.4, 1.0, a * 0.6, a);
        p.dot(std::cos(ang) * d1, std::sin(ang) * d1, kWhite, a);
    }
    if (t < 0.4) {   // the star at the point of contact
        const double k = 1 - t / 0.4;
        const int arm = std::max(1, static_cast<int>(std::lround(10 * k * o.size / 64.0)));
        p.plus(0, 0, kWhite, o.A[5], 1, arm);
        p.disc(0, 0, 0.16 * k, kWhite);
    }
}

void slash(Painter& p, double t, const Ctx& o) {
    const double a0 = kPi * 0.78, a1 = -kPi * 0.28;
    const double head = lerp(a0, a1, easeOut(t * 2.6)), tail = lerp(a0, a1, smooth(0.3, 0.95, t));
    const double fade = 1 - smooth(0.6, 0.95, t);
    p.each(-1, -1, 1, 1, [&](int X, int Y, double u, double v) {
        const double ang = std::atan2(v + 0.15, u + 0.1), d = std::hypot(u + 0.1, v + 0.15);
        if (ang > tail || ang < head) return;
        const double f = (tail - ang) / std::max(1e-6, tail - head);   // 0 at the tail, 1 at the head
        const double th = 0.34 * std::sin(kPi * std::pow(f, 0.75)), outer = 0.9, inner = outer - th;
        if (d > outer || d < inner) return;
        const double k = (d - inner) / std::max(1e-6, th);   // 1 on the cutting edge
        p.put(X, Y, k > 0.62 ? kWhite : at(o.A, 0.3 + 0.9 * k), fade * (k > 0.35 ? 1.0 : 0.3 + 1.6 * k) * (0.45 + 0.75 * f));
    });
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {
        const double ang = lerp(a0, a1, o.n(i, 1)), d = 0.9 + 0.25 * t * (0.3 + o.n(i, 2));
        if (ang < head - 0.1) continue;
        p.dot(std::cos(ang) * d - 0.1, std::sin(ang) * d - 0.15, o.A[5], fade * (((o.frame + i) & 1) ? 1.0 : 0.5));
    }
}

void poisonCloud(Painter& p, double t, const Ctx& o) {
    p.glow(0, -0.1, 0.95, o.A[0], 0.6);
    std::vector<Lump> lumps;
    for (int i = 0; i < 8; ++i) {
        const double ph = o.n(i, 1), ang = kTau * (i + o.n(i, 2)) / 8;
        lumps.push_back({std::cos(ang) * 0.36 + 0.06 * std::sin(kTau * (t + ph)), -0.15 + std::sin(ang) * 0.22 + 0.05 * std::cos(kTau * (t + ph)),
                         0.24 + 0.05 * std::sin(kTau * (t + ph * 3))});
    }
    lumps.push_back({0, -0.12, 0.34 + 0.03 * std::sin(kTau * t)});
    cloud(p, lumps, o.A[1], o.A[2], o.A[3], 0.92, true);
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {   // bubbles rising out of it
        const double u = fract(t + o.n(i, 3)), x = (o.n(i, 4) - 0.5) * 1.0, y = -0.1 + 0.95 * u, r = 0.03 + 0.04 * o.n(i, 5);
        if (u < 0.85) {
            p.ring(x, y, r, r, 0.02, o.A[4], smooth(0, 0.1, u));
            p.dot(x - r * 0.4, y + r * 0.4, o.A[5]);
        } else {
            p.plus(x, y, o.A[5], o.A[4], 1 - (u - 0.85) / 0.15);
        }
    }
}

// ---- Pickups -------------------------------------------------------------------

void sparkle(Painter& p, double t, const Ctx& o) {
    const int n = std::max(4, o.count(5));
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + (i + 0.6 * o.n(i, 1)) / n), s = std::sin(kPi * u);
        // One star per sector, so two never sit on top of each other.
        const double ang = kTau * (i + 0.7 * o.n(i, 2)) / n, far = 0.25 + 0.5 * o.n(i, 3), x = std::cos(ang) * far, y = std::sin(ang) * far;
        if (s > 0.85) {
            p.plus(x, y, kWhite, o.A[4], 1, std::max(2, static_cast<int>(std::lround(3 * o.size / 32.0))));
            p.plus(x, y, kWhite, kWhite, 1, 1);
            p.glow(x, y, 0.3, o.A[2], 0.9);
        } else if (s > 0.5) {
            p.plus(x, y, kWhite, o.A[4]);
        } else if (s > 0.2) {
            p.dot(x, y, o.A[4]);
        }
    }
}

void coinBurst(Painter& p, double t, const Ctx& o) {
    const double gy = -0.7, fade = 1 - smooth(0.8, 0.98, t);
    const int n = o.count(9);
    for (int i = 0; i < n; ++i) {
        const double ang = lerp(kPi * 0.25, kPi * 0.75, (i + o.n(i, 1)) / n), spd = 2.1 + 1.0 * o.n(i, 2);
        const double x = std::cos(ang) * spd * t * 0.55, y = gy + std::sin(ang) * spd * t - 2.7 * t * t;
        if (y < gy - 0.05) continue;
        const double w = std::abs(std::cos(kTau * (t * 3 + o.n(i, 3)))), r = 0.085;   // the coin turns
        p.disc(x, y, std::max(0.02, r * w), r, o.A[2], fade);
        p.disc(x, y, std::max(0.012, r * w * 0.65), r * 0.72, o.A[4], fade);
        if (w > 0.6) p.dot(x - r * 0.3, y + r * 0.3, kWhite, fade);
    }
    const int m = o.count(10);
    for (int i = 0; i < m; ++i) {
        const double u = clamp01(t * 1.4 - o.n(i, 4) * 0.4);
        if (u <= 0 || u >= 1) continue;
        const double x = (o.n(i, 5) - 0.5) * 1.4, y = gy + 0.2 + 1.2 * o.n(i, 6) * easeOut(u);
        if (((o.frame + i) & 1) != 0) p.plus(x, y, kWhite, o.A[5], 1 - u);
        else p.dot(x, y, o.A[5], 1 - u);
    }
    p.glow(0, gy + 0.2, 0.7, o.A[1], 1 - smooth(0, 0.5, t));
}


// ---- More explosions ---------------------------------------------------------

void debrisBurst(Painter& p, double t, const Ctx& o) {
    const double gy = -0.62;
    std::vector<Lump> lumps;
    for (int i = 0; i < 5; ++i)
        lumps.push_back({(o.n(i, 1) - 0.5) * 0.7 * easeOut(t * 2), gy + 0.1 + 0.2 * t * o.n(i, 2), (0.12 + 0.08 * o.n(i, 3)) * easeOut(t * 3) * (1 - 0.5 * t)});
    cloud(p, lumps, o.A[1], o.A[2], o.A[3], 1 - smooth(0.25, 0.8, t), false);
    const int n = o.count(13);
    for (int i = 0; i < n; ++i) {   // rocks on arcs
        const double ang = lerp(kPi * 0.2, kPi * 0.8, (i + o.n(i, 4)) / n), spd = 2.2 + 1.6 * o.n(i, 5);
        const double x = std::cos(ang) * spd * t * 0.6, y = gy + std::sin(ang) * spd * t - 3.4 * t * t, r = 0.03 + 0.05 * o.n(i, 6);
        if (y < gy - 0.25) continue;
        p.disc(x, y, r, o.A[1]);
        p.disc(x - r * 0.2, y + r * 0.2, r * 0.6, o.A[3]);
        if (r > 0.05) p.dot(x - r * 0.4, y + r * 0.4, o.A[5]);
    }
}

void smokeColumn(Painter& p, double t, const Ctx& o) {
    struct Puff {
        double x, y, r, u;
    };
    std::vector<Puff> puffs;
    const int n = o.count(20);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + (i + o.n(i, 1)) / n);
        puffs.push_back({(o.n(i, 2) - 0.5) * 0.16 + 0.28 * u * std::sin(kTau * (u * 0.7 + o.n(i, 3))), -0.85 + 1.75 * u, 0.07 + 0.2 * u, u});
    }
    std::sort(puffs.begin(), puffs.end(), [](const Puff& a, const Puff& b) { return a.u > b.u; });   // old smoke behind
    auto alpha = [](double u) { return smooth(0, 0.06, u) * (1 - smooth(0.5, 0.98, u)); };
    for (const Puff& q : puffs) p.disc(q.x, q.y, q.r, o.A[1], alpha(q.u));
    for (const Puff& q : puffs) p.disc(q.x - q.r * 0.12, q.y + q.r * 0.14, q.r * 0.7, o.A[2], alpha(q.u));
    for (const Puff& q : puffs)
        if (q.u < 0.6) p.disc(q.x - q.r * 0.22, q.y + q.r * 0.26, q.r * 0.38, o.A[3], alpha(q.u));
}

void sparkFountain(Painter& p, double t, const Ctx& o) {
    const double gy = -0.82;
    p.glow(0, gy + 0.1, 0.55, o.A[1], 0.9);
    const int n = o.count(42);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * (1 + static_cast<int>(o.n(i, 1) * 2)) + o.n(i, 2));
        const double ang = lerp(kPi * 0.36, kPi * 0.64, o.n(i, 3)), spd = 2.5 + 1.1 * o.n(i, 4);
        auto pos = [&](double v, double& x, double& y) {
            x = std::cos(ang) * spd * v * 0.8;
            y = gy + std::sin(ang) * spd * v - 3.4 * v * v;
        };
        double x0, y0, x1, y1;
        pos(std::max(0.0, u - 0.05), x0, y0);
        pos(u, x1, y1);
        if (y1 < gy) continue;
        p.streak(x0, y0, x1, y1, o.A, 0.6 - 0.4 * u, 1.0 - 0.5 * u, 0.4, 1);
        if (u < 0.35) p.dot(x1, y1, kWhite);
    }
    p.disc(0, gy, 0.09, 0.05, kWhite);
}

// ---- More fire -----------------------------------------------------------------

void fireRing(Painter& p, double t, const Ctx& o) {
    const double cy = -0.3, r = 0.92 * easeOut(t), sq = 0.38, a = 1 - smooth(0.6, 0.98, t);
    const double h = 0.3 * std::pow(std::sin(kPi * clamp01(t * 1.05)), 0.7);
    p.glow(0, cy, 0.95, o.A[1], a);
    const int n = o.count(26);
    auto tongue = [&](int i) {
        const double ang = kTau * (i + 0.5 * o.n(i, 1)) / n, x = std::cos(ang) * r, y = cy + std::sin(ang) * r * sq;
        const double hh = h * (0.6 + 0.4 * o.n(i + o.frame * 7, 2)), w = 0.07;
        p.disc(x, y + hh * 0.25, w, hh * 0.5 + 0.02, o.A[2], a);
        p.disc(x, y + hh * 0.2, w * 0.7, hh * 0.36 + 0.015, o.A[4], a);
        if (a >= 1) p.disc(x, y + hh * 0.12, w * 0.4, hh * 0.2 + 0.01, o.A[5]);
        p.dot(x + 0.02 * std::sin(i + o.frame), y + hh * 0.8, o.A[3], a);
    };
    for (int i = 0; i < n; ++i)
        if (std::sin(kTau * (i + 0.5 * o.n(i, 1)) / n) > 0) tongue(i);   // the far side first
    p.ring(0, cy, r, r * sq, 0.04, o.A[3], a * 0.8);
    for (int i = 0; i < n; ++i)
        if (std::sin(kTau * (i + 0.5 * o.n(i, 1)) / n) <= 0) tongue(i);
}

// A burning head with a tail streaming to the left.
void comet(Painter& p, double t, const Ctx& o, double hx, double hy, double len, double size, int count) {
    struct Blob {
        double x, y, r, u;
    };
    std::vector<Blob> blobs;
    for (int i = 0; i < count; ++i) {
        const double u = fract(t * 2 + o.n(i, 1));
        blobs.push_back({hx - len * u, hy + (o.n(i, 2) - 0.5) * size * 1.6 * u + 0.03 * std::sin(kTau * (u * 2 + o.n(i, 3))), size * (1 - u) + 0.015, u});
    }
    for (const Blob& b : blobs) p.disc(b.x, b.y, b.r, at(o.A, 0.4 - 0.35 * b.u), 1 - smooth(0.6, 1, b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.7) p.disc(b.x, b.y, b.r * 0.65, at(o.A, 0.68 - 0.3 * b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.4) p.disc(b.x, b.y, b.r * 0.38, at(o.A, 0.95 - 0.3 * b.u));
    p.disc(hx, hy, size * 1.1, o.A[3]);
    p.disc(hx + size * 0.1, hy, size * 0.8, o.A[5]);
    p.disc(hx + size * 0.2, hy, size * 0.45, kWhite);
}

void fireball(Painter& p, double t, const Ctx& o) {
    p.glow(0.4, 0, 0.6, o.A[1], 1.0);
    comet(p, t, o, 0.45, 0, 1.3, 0.2, o.count(30));
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * 2 + o.n(i, 10));
        p.dot(0.4 - 1.3 * u, (o.n(i, 11) - 0.5) * 0.7 * u, at(o.A, 0.9 - 0.6 * u), 1 - u);
    }
}

void explosion(Painter& p, double t, const Ctx& o);

void meteorImpact(Painter& p, double t, const Ctx& o) {
    const double hit = 0.3;
    if (t < hit) {
        const double u = t / hit, x = lerp(0.95, 0.0, u * u), y = lerp(1.05, -0.15, u * u);
        for (int i = 0; i < 6; ++i) {
            const double k = i / 6.0;
            p.streak(x + 0.5 * (1 - k * 0.5) + (o.n(i, 1) - 0.5) * 0.1, y + 0.58 * (1 - k * 0.5) + (o.n(i, 2) - 0.5) * 0.1, x, y, o.A, 0.15, 0.8, 0.2, 1);
        }
        p.glow(x, y, 0.4, o.A[2], 1.2);
        p.disc(x, y, 0.13, o.A[3]);
        p.disc(x - 0.02, y - 0.02, 0.09, o.A[5]);
        p.disc(x - 0.03, y - 0.03, 0.05, kWhite);
        return;
    }
    explosion(p, (t - hit) / (1 - hit), o);
}

// ---- More magic ----------------------------------------------------------------

void summonCircle(Painter& p, double t, const Ctx& o) {
    const double cy = -0.35, sq = 0.4, pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.glow(0, cy, 0.95, o.A[1], 0.6 + 0.3 * pulse);
    p.ring(0, cy, 0.9, 0.9 * sq, 0.035, at(o.A, 0.55 + 0.3 * pulse));
    p.ring(0, cy, 0.66, 0.66 * sq, 0.03, o.A[3]);
    for (int i = 0; i < 12; ++i) {   // rune marks turning between the rings
        const double ang = kTau * (i + t) / 12;
        p.line(std::cos(ang) * 0.7, cy + std::sin(ang) * 0.7 * sq, std::cos(ang) * 0.86, cy + std::sin(ang) * 0.86 * sq, i % 3 ? o.A[3] : o.A[5]);
    }
    for (int tri = 0; tri < 2; ++tri)   // two triangles turning the other way
        for (int i = 0; i < 3; ++i) {
            const double a0 = kTau * (i / 3.0 + tri / 6.0 - t / 3), a1 = a0 + kTau / 3;
            p.line(std::cos(a0) * 0.62, cy + std::sin(a0) * 0.62 * sq, std::cos(a1) * 0.62, cy + std::sin(a1) * 0.62 * sq, o.A[4]);
        }
    const int n = o.count(12);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), ang = o.n(i, 2) * kTau, rr = 0.25 + 0.6 * o.n(i, 3);
        const double x = std::cos(ang) * rr, y = cy + std::sin(ang) * rr * sq + 1.1 * u, a = smooth(0, 0.1, u) * (1 - smooth(0.5, 1, u));
        if (u < 0.5 && o.n(i, 4) > 0.5) p.plus(x, y, kWhite, o.A[4], a);
        else p.dot(x, y, o.A[5], a);
    }
}

void magicMissile(Painter& p, double t, const Ctx& o) {
    p.glow(0.45, 0, 0.55, o.A[1], 1.0);
    const int n = o.count(26);
    for (int i = 0; i < n; ++i) {   // two strands winding behind the head
        const double u = fract(t * 2 + static_cast<double>(i) / n), strand = i % 2 ? 1.0 : -1.0;
        const double x = 0.45 - 1.35 * u, y = strand * 0.2 * std::sin(kTau * u * 1.5) * (0.3 + u), a = 1 - smooth(0.55, 1, u);
        if (i % 4 == 0 && u < 0.6) p.plus(x, y, kWhite, at(o.A, 0.8), a);
        else p.disc(x, y, 0.035 * (1 - u), at(o.A, 0.95 - 0.7 * u), a);
    }
    p.disc(0.45, 0, 0.15, o.A[3]);
    p.disc(0.47, 0, 0.1, o.A[5]);
    p.plus(0.48, 0, kWhite, kWhite, 1, std::max(2, static_cast<int>(std::lround((4 + (o.frame & 1)) * o.size / 64.0))));
}

void darkVoid(Painter& p, double t, const Ctx& o) {
    const double pulse = 0.5 + 0.5 * std::sin(kTau * t);
    p.glow(0, 0, 1.0, o.A[1], 1.0);
    const int n = o.count(60);
    for (int i = 0; i < n; ++i) {   // light dragged round and in
        const double u = fract(t + o.n(i, 1)), turn = o.n(i, 2) * kTau;
        auto pos = [&](double v, double& x, double& y) {
            const double rad = 0.95 * std::pow(1 - v, 0.7) + 0.3 * v, ang = turn + 7.0 * v;
            x = std::cos(ang) * rad;
            y = std::sin(ang) * rad * 0.9;
        };
        double x0, y0, x1, y1;
        pos(std::max(0.0, u - 0.06), x0, y0);
        pos(u, x1, y1);
        p.streak(x0, y0, x1, y1, o.A, 0.2 + 0.4 * u, 0.4 + 0.6 * u, 0.3, smooth(0, 0.1, u));
    }
    p.ring(0, 0, 0.36 + 0.015 * pulse, 0.33 + 0.015 * pulse, 0.05, o.A[5]);
    p.ring(0, 0, 0.4 + 0.02 * pulse, 0.37 + 0.02 * pulse, 0.03, o.A[3], 0.7);
    p.disc(0, 0, 0.31, 0.28, o.S[0]);
}

void holyLight(Painter& p, double t, const Ctx& o) {
    const double gy = -0.8;
    p.glow(0, gy, 0.7, o.A[1], 0.8);
    p.each(-1, gy, 1, 1, [&](int X, int Y, double u, double v) {
        if (v < gy) return;
        const double k = (1 - v) / (1 - gy);   // 0 at the top, 1 on the ground
        double best = 0;
        for (int i = 0; i < 3; ++i) {
            const double top = (i - 1) * 0.2 + 0.15, foot = (i - 1) * 0.5, cx = lerp(top, foot, k), w = 0.08 + 0.1 * k;
            const double lit = 0.45 + 0.55 * (0.5 + 0.5 * std::sin(kTau * (t + i * 0.37)));
            const double d = std::abs(u - cx) / w;
            if (d < 1) best = std::max(best, (1 - d * d) * lit);
        }
        if (best <= 0) return;
        if (best > 0.82) p.put(X, Y, o.A[5], 1.3 - 0.7 * k);   // the heart of a shaft is solid near the top
        else p.put(X, Y, at(o.A, 0.4 + 0.4 * best), best * (0.75 - 0.4 * k));
    });
    p.ring(0, gy, 0.75, 0.16, 0.04, o.A[4], 0.8);
    const int n = o.count(12);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), x = (o.n(i, 2) - 0.5) * 1.2 * (0.4 + 0.6 * u), y = 0.95 - 1.7 * u;
        if (o.n(i, 3) > 0.6 && u > 0.2 && u < 0.8) p.plus(x, y, kWhite, o.A[5]);
        else p.dot(x, y, kWhite, smooth(0, 0.1, u) * (1 - smooth(0.8, 1, u)));
    }
}

void arrows(Painter& p, double t, const Ctx& o, double dir) {
    p.glow(0, -0.75 * dir, 0.6, o.A[1], 0.7);
    p.ring(0, -0.78, 0.6, 0.15, 0.04, o.A[3], 0.8);
    const int n = 6;
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + static_cast<double>(i) / n), x = (o.n(i, 1) - 0.5) * 1.2, y = dir * (-0.75 + 1.5 * u);
        const double a = smooth(0, 0.12, u) * (1 - smooth(0.6, 1, u)), w = 0.13, tip = dir * 0.13;
        for (int k = 0; k < 2; ++k) {   // a chevron, two pixels thick
            const double off = -dir * 0.045 * k;
            p.line(x - w, y - tip + off, x, y + off, k ? o.A[3] : o.A[5], a);
            p.line(x + w, y - tip + off, x, y + off, k ? o.A[3] : o.A[5], a);
        }
        p.streak(x, y - dir * 0.36, x, y - dir * 0.08, o.A, 0.1, 0.6, 0, a * 0.7);
    }
}
void buffUp(Painter& p, double t, const Ctx& o) { arrows(p, t, o, 1); }
void debuffDown(Painter& p, double t, const Ctx& o) { arrows(p, t, o, -1); }

// ---- More ice ------------------------------------------------------------------

void iceSpikes(Painter& p, double t, const Ctx& o) {
    const double gy = -0.75, a = 1 - smooth(0.7, 0.98, t);
    p.glow(0, gy + 0.2, 0.9, o.A[1], a * 0.8);
    const int n = 7;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < n; ++i) {
            if ((i % 2) != pass) continue;   // the back row first
            const double x = lerp(-0.72, 0.72, (i + 0.5 * o.n(i, 1)) / (n - 1.0) * 0.95), delay = std::abs(x) * 0.28;
            const double u = clamp01((t - delay) / 0.16), over = u < 1 ? 1 + 0.25 * std::sin(kPi * u) : 1.0;
            const double h = (0.55 + 0.75 * o.n(i, 2)) * (1 - 0.45 * std::abs(x)) * easeOut(u) * over, w = 0.09 + 0.07 * o.n(i, 3);
            if (h <= 0.02) continue;
            const double lean = x * 0.25, tx = x + lean * h, ty = gy + h;
            p.tri(x - w, gy, x + w, gy, tx, ty, o.A[2], a);
            p.tri(x - w, gy, x - w * 0.1, gy, tx, ty, o.A[4], a);
            p.line(x - w, gy, tx, ty, o.A[5], a);
            p.dot(tx, ty, kWhite, a);
        }
    const int m = o.count(14);
    for (int i = 0; i < m; ++i)
        p.dot((o.n(i, 5) - 0.5) * 1.7, gy + 0.9 * o.n(i, 6) * easeOut(t * 2) - 0.6 * t * t, o.A[5], a * (((o.frame + i) & 1) ? 1.0 : 0.5));
}

void snowflakeBurst(Painter& p, double t, const Ctx& o) {
    p.glow(0, 0, 0.7, o.A[1], 1 - smooth(0, 0.6, t));
    const int n = o.count(11);
    const double a = 1 - smooth(0.55, 0.98, t);
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + 0.5 * o.n(i, 1)) / n, d = (0.35 + 0.55 * o.n(i, 2)) * easeOut(t);
        const double x = std::cos(ang) * d, y = std::sin(ang) * d - 0.25 * t * t;
        const int X = p.px(x), Y = p.py(y), arm = o.n(i, 3) > 0.5 ? 3 : 2;
        const bool turned = ((o.frame / 2 + i) & 1) != 0;   // each flake turns as it flies
        for (int k = 1; k <= arm; ++k) {
            const Rgba8 c = k == arm ? o.A[3] : o.A[5];
            if (turned) {
                p.put(X + k, Y + k, c, a); p.put(X - k, Y - k, c, a); p.put(X + k, Y - k, c, a); p.put(X - k, Y + k, c, a);
            } else {
                p.put(X + k, Y, c, a); p.put(X - k, Y, c, a); p.put(X, Y + k, c, a); p.put(X, Y - k, c, a);
            }
        }
        p.put(X, Y, kWhite, a);
    }
    if (t < 0.15) p.plus(0, 0, kWhite, kWhite, 1, static_cast<int>(std::lround(8 * (1 - t / 0.15) * o.size / 64.0)));
}

// ---- More lightning ------------------------------------------------------------

void chainLightning(Painter& p, double t, const Ctx& o) {
    const int roll = o.frame / 2;
    const double pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.glow(-0.8, 0, 0.45, o.A[1], 1.0);
    p.glow(0.8, 0, 0.45, o.A[1], 1.0);
    bolt(p, o, -0.8, 0, 0.8, 0, 40 + roll * 3, 0.22, o.A[2], o.A[3], 0.75);
    bolt(p, o, -0.8, 0, 0.8, 0, 41 + roll * 5, 0.13, o.A[3], kWhite);
    for (double x : {-0.8, 0.8}) {
        p.disc(x, 0, 0.11 + 0.02 * pulse, o.A[3]);
        p.disc(x, 0, 0.07, kWhite);
    }
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double side = i % 2 ? 0.8 : -0.8, ang = o.n(i + roll * 17, 1) * kTau, d = 0.14 + 0.16 * o.n(i + roll * 17, 2);
        p.dot(side + std::cos(ang) * d, std::sin(ang) * d, o.A[4]);
    }
}

// ---- More water ----------------------------------------------------------------

void geyser(Painter& p, double t, const Ctx& o) {
    const double gy = -0.85, h = 1.55 * std::pow(std::sin(kPi * clamp01(t * 1.06)), 0.55), a = 1 - smooth(0.82, 0.98, t);
    const int n = o.count(46);
    auto spray = [&](bool behind) {   // drops leave the top and fall in an umbrella
        for (int i = 0; i < n; ++i) {
            if ((o.n(i, 8) > 0.5) != behind) continue;
            const double u = fract(t * 2 + o.n(i, 4)), dir = (o.n(i, 5) - 0.5) * 2;
            auto pos = [&](double v, double& x, double& y) {
                x = dir * 0.75 * v;
                y = gy + h + 0.3 * v - (1.3 + 0.9 * o.n(i, 6)) * v * v;
            };
            double x0, y0, x1, y1;
            pos(std::max(0.0, u - 0.07), x0, y0);
            pos(u, x1, y1);
            if (y1 <= gy || h < 0.2) continue;
            p.streak(x0, y0, x1, y1, o.A, 0.4, 0.8, 0.3 * a, a);
            p.dot(x1, y1, u < 0.5 ? kWhite : o.A[5], a);
        }
    };
    spray(true);
    if (h > 0.03) {
        p.each(-0.3, gy, 0.3, gy + h, [&](int X, int Y, double u, double v) {
            const double k = (v - gy) / h;
            if (k < 0 || k > 1) return;
            const double wob = 0.025 * std::sin(v * 20 - t * 50), half = lerp(0.2, 0.07, std::pow(k, 0.6)) + wob * 0.5;
            const double d = std::abs(u - wob) / half;
            if (d > 1) return;
            p.put(X, Y, d < 0.3 ? kWhite : d < 0.65 ? o.A[4] : o.A[2], a);
        });
        p.disc(0, gy + h, 0.11, 0.07, o.A[5], a);
        p.disc(0, gy + h + 0.02, 0.06, 0.04, kWhite, a);
    }
    spray(false);
    std::vector<Lump> mist;   // foam where it leaves the ground
    for (int i = 0; i < 7; ++i)
        mist.push_back({(i - 3) * 0.12, gy + 0.02 + 0.03 * o.n(i + o.frame / 2, 7), (0.07 + 0.05 * o.n(i + o.frame / 2, 9)) * clamp01(h * 2)});
    for (const Lump& l : mist) p.disc(l.x, l.y, l.r * 1.3, l.r, o.A[4], a);
    for (const Lump& l : mist) p.disc(l.x, l.y + l.r * 0.3, l.r * 0.8, l.r * 0.55, kWhite, a);
}

void ripples(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 3; ++i) {
        const double u = fract(t + i / 3.0), r = 0.05 + 0.9 * u;
        p.ring(0, -0.1, r, r * 0.42, 0.05 * (1 - u) + 0.02, at(o.A, 0.85 - 0.5 * u), 1 - smooth(0.4, 1, u));
        if (u < 0.12) p.dot(0, -0.1 + 0.25 * (1 - u / 0.12), kWhite);
    }
}

void drip(Painter& p, double t, const Ctx& o) {
    const double top = 0.85, gy = -0.75;
    if (t < 0.3) {   // the drop swells
        const double k = t / 0.3;
        p.disc(0, top - 0.05 * k, 0.03 + 0.04 * k, 0.03 + 0.07 * k, o.A[3]);
        p.dot(-0.02, top - 0.03 * k, kWhite);
    } else if (t < 0.6) {   // and falls
        const double k = (t - 0.3) / 0.3, y = lerp(top - 0.1, gy, k * k);
        p.streak(0, y + 0.16 * k, 0, y, o.A, 0.3, 0.7, 0.2, 1);
        p.disc(0, y, 0.05, 0.07, o.A[4]);
        p.dot(-0.02, y + 0.02, kWhite);
    } else {   // and breaks
        const double k = (t - 0.6) / 0.4;
        p.ring(0, gy, 0.5 * easeOut(k), 0.13 * easeOut(k), 0.03, o.A[4], 1 - smooth(0.3, 1, k));
        for (int i = 0; i < 5; ++i) {
            const double ang = lerp(kPi * 0.25, kPi * 0.75, i / 4.0), v = k * 0.6;
            const double y = gy + std::sin(ang) * 1.6 * v - 3.2 * v * v;
            if (y >= gy) p.dot(std::cos(ang) * 1.0 * v, y, i % 2 ? kWhite : o.A[5]);
        }
    }
    p.disc(0, top + 0.08, 0.12, 0.04, o.A[2]);   // what it hangs from
}

// ---- More weather --------------------------------------------------------------

void windGust(Painter& p, double t, const Ctx& o) {
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), y0 = (o.n(i, 2) - 0.5) * 1.6, len = 0.5 + 0.4 * o.n(i, 3);
        auto pos = [&](double s, double& x, double& y) {
            x = -1.3 + 2.6 * s;
            // Most lines run flat; some curl once on the way.
            const double c = clamp01((s - 0.3) / 0.5), curl = o.n(i, 4) > 0.6 ? 0.1 * std::sin(kTau * c) * std::sin(kPi * c) : 0.0;
            y = y0 + 0.06 * std::sin(kTau * (s * 1.1 + o.n(i, 5))) + curl;
        };
        const double head = u * (1 + len), steps = 14;
        for (int k = 0; k < steps; ++k) {
            const double s0 = head - len * (k + 1) / steps, s1 = head - len * k / steps;
            if (s1 < 0 || s0 > 1) continue;
            double x0, yy0, x1, yy1;
            pos(s0, x0, yy0);
            pos(s1, x1, yy1);
            p.line(x0, yy0, x1, yy1, k < 3 ? o.A[5] : o.A[3], 1 - k / steps);
        }
    }
}

void starsTwinkle(Painter& p, double t, const Ctx& o) {
    const int n = o.count(24);
    for (int i = 0; i < n; ++i) {
        const double x = o.n(i, 1) * 1.9 - 0.95, y = o.n(i, 2) * 1.9 - 0.95;
        const double s = 0.5 + 0.5 * std::sin(kTau * (t * (1 + static_cast<int>(o.n(i, 3) * 2)) + o.n(i, 4)));
        if (o.n(i, 5) < 0.45) p.dot(x, y, s > 0.5 ? o.A[3] : o.A[1]);   // faint ones
        else if (s > 0.9) {
            p.plus(x, y, kWhite, o.A[4], 1, 2);
            p.plus(x, y, kWhite, kWhite);
        } else if (s > 0.6) p.plus(x, y, kWhite, o.A[3]);
        else p.dot(x, y, s > 0.25 ? o.A[5] : o.A[3]);
    }
}

// ---- More combat ---------------------------------------------------------------

void bloodSplat(Painter& p, double t, const Ctx& o) {
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / n, spd = 1.0 + 1.5 * o.n(i, 2);
        auto pos = [&](double v, double& x, double& y) {
            x = std::cos(ang) * spd * v * 0.7;
            y = std::sin(ang) * spd * v * 0.7 + 0.5 * v - 2.6 * v * v;
        };
        double x0, y0, x1, y1;
        pos(std::max(0.0, t - 0.08), x0, y0);
        pos(t, x1, y1);
        const double a = 1 - smooth(0.6, 0.95, t), r = (0.025 + 0.04 * o.n(i, 3)) * (1 - 0.4 * t);
        p.streak(x0, y0, x1, y1, o.A, 0.25, 0.5, 0.4 * a, a);
        p.disc(x1, y1, r, o.A[3], a);
        if (r > 0.04) p.dot(x1 - r * 0.4, y1 + r * 0.4, o.A[5], a);
    }
    if (t < 0.3) {
        const double k = 1 - t / 0.3;
        p.disc(0, 0, 0.2 * k, o.A[2]);
        p.disc(0, 0, 0.12 * k, o.A[4]);
    }
}

void stunStars(Painter& p, double t, const Ctx& o) {
    const double cy = 0.1, rx = 0.68, ry = 0.2;
    auto star = [&](int i) {
        const double ang = kTau * (t + i / 3.0), x = std::cos(ang) * rx, y = cy + std::sin(ang) * ry;
        const bool back = std::sin(ang) > 0;
        const int X = p.px(x), Y = p.py(y), arm = std::max(2, static_cast<int>(std::lround((back ? 2 : 3) * o.size / 48.0)));
        const bool turned = ((o.frame / 2 + i) & 1) != 0;
        for (int k = arm; k >= 1; --k) {
            const Rgba8 c = k == arm ? o.A[2] : back ? o.A[3] : o.A[4];
            p.put(X + k, Y, c); p.put(X - k, Y, c); p.put(X, Y + k, c); p.put(X, Y - k, c);
            if (k < arm && turned) { p.put(X + k, Y + k, c); p.put(X - k, Y - k, c); p.put(X + k, Y - k, c); p.put(X - k, Y + k, c); }
        }
        p.put(X, Y, back ? o.A[5] : kWhite);
        for (int k = 1; k <= 4; ++k) {   // a short tail along the orbit
            const double b = ang - k * 0.16;
            p.dot(std::cos(b) * rx, cy + std::sin(b) * ry, o.A[3], 1 - k / 5.0);
        }
    };
    for (int i = 0; i < 3; ++i)
        if (std::sin(kTau * (t + i / 3.0)) > 0) star(i);
    for (int i = 0; i < 3; ++i)
        if (std::sin(kTau * (t + i / 3.0)) <= 0) star(i);
}

void shieldBreak(Painter& p, double t, const Ctx& o) {
    const double r = 0.8;
    if (t < 0.18) {   // the bubble flashes and cracks
        p.glow(0, 0, 1.0, o.A[2], 1.2);
        p.ring(0, 0, r, r, 0.05, kWhite);
        for (int i = 0; i < 5; ++i) {
            const double ang = kTau * (i + o.n(i, 1)) / 5;
            bolt(p, o, 0, 0, std::cos(ang) * r, std::sin(ang) * r, i, 0.1, o.A[3], kWhite, 1, t / 0.18 + 0.3);
        }
        return;
    }
    const double u = (t - 0.18) / 0.82, a = 1 - smooth(0.55, 0.97, u);
    p.glow(0, 0, 0.9, o.A[1], 1 - smooth(0, 0.5, u));
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {   // pieces of the rim fly off, turning
        const double ang = kTau * (i + 0.4 * o.n(i, 2)) / n, d = r + (0.15 + 0.5 * o.n(i, 3)) * easeOut(u);
        const double x = std::cos(ang) * d, y = std::sin(ang) * d - 0.7 * u * u;
        const double spin = ang + kPi / 2 + u * (4 + 6 * o.n(i, 4)) * (i % 2 ? 1 : -1), len = 0.12 + 0.08 * o.n(i, 5);
        const double hx = std::cos(spin) * len, hy = std::sin(spin) * len;
        p.streak(x - hx, y - hy, x + hx, y + hy, o.A, 0.5, 0.95, a, a);
        p.streak(x - hx * 0.7, y - hy * 0.7 - p.unit(), x + hx * 0.7, y + hy * 0.7 - p.unit(), o.A, 0.35, 0.6, a, a);
    }
    shell(p, o, u * 1.2, 0, 0, o.count(16), 80, 0.5, 1.1, o.A, 0.5, 0.06, 0, kTau, true);
}

void muzzleFlash(Painter& p, double t, const Ctx& o) {
    const double k = 1 - smooth(0, 0.55, t), x0 = -0.65;
    p.glow(x0 + 0.3, 0, 0.8, o.A[2], 1.4 * k);
    if (k > 0.05) {
        const double len = 1.35 * (0.5 + 0.5 * k), w = 0.3 * k;
        p.tri(x0, -w, x0, w, x0 + len, 0, o.A[3]);
        p.tri(x0, -w * 0.5, x0 + 0.1, 0, x0 + len * 0.55, len * 0.42, o.A[3]);
        p.tri(x0, w * 0.5, x0 + 0.1, 0, x0 + len * 0.55, -len * 0.42, o.A[3]);
        p.tri(x0, -w * 0.6, x0, w * 0.6, x0 + len * 0.75, 0, o.A[5]);
        p.tri(x0, -w * 0.3, x0, w * 0.3, x0 + len * 0.5, 0, kWhite);
        p.disc(x0 + 0.08, 0, w * 0.75, kWhite);
    }
    if (t > 0.25) {   // smoke left behind
        const double u = (t - 0.25) / 0.75;
        std::vector<Lump> lumps;
        for (int i = 0; i < 4; ++i)
            lumps.push_back({x0 + 0.15 + 0.5 * u * o.n(i, 1), (o.n(i, 2) - 0.5) * 0.3 + 0.25 * u, (0.08 + 0.08 * o.n(i, 3)) * (0.6 + 0.6 * u)});
        cloud(p, lumps, o.S[1], o.S[2], o.S[3], 0.9 * (1 - smooth(0.2, 0.95, u)), false);
    }
    shell(p, o, t * 1.3, x0 + 0.2, 0, o.count(9), 90, 0.5, 1.2, o.A, 0.2, 0.1, -0.5, 0.5, false);
}

void impactRing(Painter& p, double t, const Ctx& o) {
    const double r = 0.9 * easeOut(t), a = 1 - smooth(0.45, 0.98, t);
    p.glow(0, 0, 0.7, o.A[1], 1 - smooth(0, 0.5, t));
    p.ring(0, 0, r, r, 0.22 * (1 - t) * (1 - t) + 0.02, o.A[3], a * 0.85);
    p.ring(0, 0, r, r, 0.035, kWhite, a);
    const int n = 10;
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + 0.5) / n, d0 = r + 0.04, d1 = r + 0.04 + 0.2 * (1 - t);
        p.streak(std::cos(ang) * d0, std::sin(ang) * d0, std::cos(ang) * d1, std::sin(ang) * d1, o.A, 0.9, 0.5, a, a * 0.5);
    }
    if (t < 0.2) p.disc(0, 0, 0.3 * (1 - t / 0.2), kWhite);
}

// ---- More pickups --------------------------------------------------------------

void heartPop(Painter& p, double t, const Ctx& o) {
    const double grow = clamp01(t / 0.25), over = 1 + 0.3 * std::sin(kPi * grow) * (1 - grow) * 2;
    const double s = 0.5 * easeOut(grow) * over, rise = 0.5 * smooth(0.45, 1, t), a = 1 - smooth(0.6, 0.97, t);
    p.glow(0, rise, 0.75, o.A[1], a * 0.9);
    p.each(-1, -1, 1, 1, [&](int X, int Y, double u, double v) {
        auto inside = [](double x, double y) {
            const double q = x * x + y * y - 1;
            return q * q * q - x * x * y * y * y <= 0;
        };
        const double x = u / s / 0.85, y = (v - rise) / s / 0.85 + 0.15;
        if (!inside(x, y)) return;
        const bool rim = !inside(x * 1.22, (y - 0.02) * 1.22 + 0.02);
        const bool shine = (x + 0.45) * (x + 0.45) + (y - 0.55) * (y - 0.55) < 0.05;
        p.put(X, Y, shine ? kWhite : rim ? o.A[1] : y > 0.35 && x < 0 ? o.A[4] : o.A[3], a);
    });
    const int n = o.count(9);
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / n, d = 0.5 + 0.4 * easeOut(t) * (0.5 + 0.5 * o.n(i, 2));
        if (((o.frame + i) & 1) != 0) p.plus(std::cos(ang) * d, rise + std::sin(ang) * d, kWhite, o.A[5], a);
        else p.dot(std::cos(ang) * d, rise + std::sin(ang) * d, o.A[5], a);
    }
}

void pickupRing(Painter& p, double t, const Ctx& o) {
    const double y = -0.5 + 1.1 * easeOut(t), r = 0.75 * (1 - easeOut(t)) + 0.04, a = 1 - smooth(0.7, 0.98, t);
    p.glow(0, y, 0.5, o.A[1], a);
    p.ring(0, y, r, r * 0.35, 0.05, o.A[3], a);
    p.ring(0, y, r, r * 0.35, 0.025, o.A[5], a);
    p.streak(0, -0.5, 0, y, o.A, 0.1, 0.7, 0, a * 0.6);
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / n, d = r + 0.1 * o.n(i, 2);
        if (((o.frame + i) & 1) != 0) p.plus(std::cos(ang) * d, y + std::sin(ang) * d * 0.35 + 0.2 * t * o.n(i, 3), kWhite, o.A[5], a);
    }
    if (t > 0.55 && t < 0.85) p.plus(0, y, kWhite, kWhite, 1, static_cast<int>(std::lround(7 * std::sin(kPi * (t - 0.55) / 0.3) * o.size / 64.0)));
}

void confetti(Painter& p, double t, const Ctx& o) {
    const Rgba8 colours[] = {o.A[3], o.A[5], o.B[3], o.B[5], kWhite, o.A[2], o.B[2]};
    const int n = o.count(46);
    for (int i = 0; i < n; ++i) {
        const double ang = lerp(kPi * 0.25, kPi * 0.75, o.n(i, 1)), spd = 3.4 + 1.6 * o.n(i, 2);
        const double x = std::cos(ang) * spd * t * 0.55 + 0.06 * std::sin(kTau * (t * 3 + o.n(i, 3))), y = -0.95 + std::sin(ang) * spd * t - 4.6 * t * t;
        if (y < -1.05) continue;
        const Rgba8 c = colours[i % 7];
        const int X = p.px(x), Y = p.py(y);
        // A paper flake turning: flat, on edge, flat.
        const double a = 1 - smooth(0.72, 0.97, t);
        switch ((o.frame + i) % 3) {
        case 0: p.put(X, Y, c, a); p.put(X + 1, Y, c, a); break;
        case 1: p.put(X, Y, c, a); p.put(X, Y + 1, c, a); break;
        default: p.put(X, Y, c, a); break;
        }
    }
    if (t < 0.12) {
        p.disc(0, -0.92, 0.25 * (1 - t / 0.12), 0.1, kWhite);
        p.glow(0, -0.9, 0.5, o.A[2], 1.0);
    }
}

// ---- Sci-fi ---------------------------------------------------------------------

void laserBeam(Painter& p, double t, const Ctx& o) {
    const double x0 = -1.0, x1 = 0.78;
    double w;
    if (t < 0.15) w = 0.012;
    else if (t < 0.65) w = 0.11 + ((o.frame & 1) ? 0.025 : 0.0);
    else w = 0.11 * (1 - smooth(0.65, 0.97, t));
    if (t >= 0.15) p.glow(x1, 0, 0.5, o.A[2], 1.3 * (1 - smooth(0.6, 0.95, t)));
    if (w * o.size / 2 < 0.6) {
        if (t < 0.95) p.line(x0, 0, x1, 0, t < 0.15 ? o.A[3] : o.A[5], t < 0.15 ? 0.6 + t * 2.6 : 1 - smooth(0.85, 0.97, t));
    } else {
        p.each(x0, -w, x1, w, [&](int X, int Y, double u, double v) {
            if (u > x1) return;
            const double d = std::abs(v) / w;
            if (d > 1) return;
            p.put(X, Y, d < 0.4 ? kWhite : d < 0.72 ? o.A[4] : o.A[2]);
        });
        p.disc(x1, 0, w * 2.1, o.A[4]);
        p.disc(x1, 0, w * 1.4, kWhite);
    }
    if (t >= 0.15) shell(p, o, fract((t - 0.15) * 3) * (t < 0.7 ? 1 : 0), x1, 0, o.count(10), 60 + o.frame / 4, 0.25, 0.6, o.A, 0.3, 0.08, kPi * 0.5, kPi * 1.5, false);
}

void warpIn(Painter& p, double t, const Ctx& o) {
    const double rx = 0.3, ry = 0.72, settle = easeOut(t * 1.7), a = 1 - smooth(0.72, 0.97, t);
    p.glow(0, 0, 0.9, o.A[1], a * (0.5 + 0.5 * settle));
    for (int Y = 0; Y < p.size(); ++Y) {   // rows of the figure slide in from the sides
        const double v = p.uy(Y);
        if (std::abs(v) > ry) continue;
        const double half = rx * std::sqrt(1 - v * v / (ry * ry)), off = (o.n(Y, 1) - 0.5) * 1.6 * (1 - settle);
        const double jitter = t > 0.5 && o.n(Y + o.frame * 13, 2) > 0.88 ? (o.n(Y + o.frame, 3) - 0.5) * 0.2 : 0.0;
        const int X0 = p.px(-half + off + jitter), X1 = p.px(half + off + jitter);
        for (int X = X0; X <= X1; ++X) {
            const double edge = std::min(X - X0, X1 - X) / std::max(1.0, (X1 - X0) / 2.0);
            p.put(X, Y, t > 0.55 && t < 0.72 ? kWhite : edge < 0.25 ? o.A[5] : (Y & 1) ? o.A[3] : o.A[2], a * (0.35 + 0.65 * settle));
        }
    }
    for (int i = 0; i < 2; ++i) {   // scan rings
        const double y = lerp(-ry, ry, fract(t * 2 + i * 0.5));
        p.ring(0, y, rx + 0.16, 0.06, 0.03, o.A[4], a);
    }
}

void plasmaBall(Painter& p, double t, const Ctx& o) {
    const double r = 0.6;
    p.glow(0, 0, 1.0, o.A[1], 1.0);
    p.disc(0, 0, r, o.A[1]);
    for (int i = 0; i < 6; ++i) {   // currents circling inside
        const double dirn = i % 2 ? 1.0 : -1.0, ang = kTau * (dirn * t * (1 + i % 2) + o.n(i, 1)), rad = r * (0.25 + 0.4 * o.n(i, 2));
        const double x = std::cos(ang) * rad, y = std::sin(ang) * rad * 0.8;
        p.disc(x, y, 0.17, o.A[2]);
        p.disc(x, y, 0.11, o.A[3]);
        p.disc(x, y, 0.05, o.A[5]);
    }
    const int roll = o.frame / 2;
    for (int i = 0; i < 4; ++i) {   // filaments from the heart to the shell
        const double ang = (i + o.n(i * 17 + roll, 3)) / 4.0 * kTau;
        bolt(p, o, 0, 0, std::cos(ang) * r * 0.95, std::sin(ang) * r * 0.95, i * 5 + roll * 11, 0.1, o.A[3], kWhite);
    }
    p.disc(0, 0, 0.12, o.A[5]);
    p.disc(0, 0, 0.07, kWhite);
    p.ring(0, 0, r, r, 0.04, o.A[4]);
    for (int k = -2; k <= 2; ++k) p.dot(std::cos(kPi * 0.75 + k * 0.08) * r * 0.82, std::sin(kPi * 0.75 + k * 0.08) * r * 0.82, kWhite);
}

#include "PixelFxSet2.inc"
#include "PixelFxSet3.inc"
#include "PixelFxSet4.inc"
#include "PixelFxSet5.inc"

struct Entry {
    Info info;
    Fn fn;
    const char* accent;   // second ramp
};

const std::vector<Entry>& entries() {
    static const std::vector<Entry> list = {
        {{"firework-burst", "Firework burst", "Explosions", "A rocket climbs and bursts into two shells of falling sparks.", 96, 40, 24, false, "gold"}, fireworkBurst, "pink"},
        {{"explosion", "Explosion", "Explosions", "A white flash, a fireball that cools into smoke, sparks and a ground ring.", 64, 26, 20, false, "fire"}, explosion, "fire"},
        {{"shockwave", "Shockwave", "Explosions", "Two rings race out along the ground, throwing grit.", 64, 18, 20, false, "dust"}, shockwave, "dust"},
        {{"smoke-puff", "Smoke puff", "Explosions", "A puff of smoke swells, rises and thins out.", 48, 20, 16, false, "smoke"}, smokePuff, "smoke"},
        {{"dust-landing", "Landing dust", "Explosions", "Dust kicked out to both sides by a landing or a dash.", 64, 14, 20, false, "dust"}, dustLanding, "dust"},
        {{"debris-burst", "Debris burst", "Explosions", "Rocks thrown up from the ground with a puff of dust.", 64, 20, 20, false, "dust"}, debrisBurst, "dust"},
        {{"smoke-column", "Smoke column", "Explosions", "Smoke rising in a widening, drifting column.", 64, 24, 12, true, "smoke"}, smokeColumn, "smoke"},
        {{"spark-fountain", "Spark fountain", "Explosions", "A steady fountain of sparks that arc and fall.", 64, 20, 20, true, "gold"}, sparkFountain, "gold"},
        {{"mushroom-cloud", "Mushroom cloud", "Explosions", "A huge blast: a rising stem and a spreading cap that cool to smoke.", 96, 36, 16, false, "fire"}, mushroomCloud, "fire"},
        {{"cluster-pops", "Cluster of pops", "Explosions", "Small bursts going off one after another across the frame.", 64, 26, 20, false, "fire"}, clusterPops, "fire"},
        {{"ground-crack", "Ground crack", "Explosions", "Glowing cracks race out across the ground and cool.", 64, 26, 20, false, "smoke"}, groundCrack, "fire"},
        {{"implosion", "Implosion", "Explosions", "Everything is dragged to a point, then it bursts.", 64, 24, 20, false, "magic"}, implosion, "magic"},
        {{"sonic-boom", "Sonic boom", "Explosions", "Shock arcs racing forwards (to the right).", 64, 16, 24, false, "snow"}, sonicBoom, "snow"},
        {{"fuse-spark", "Burning fuse", "Explosions", "A fuse spitting sparks at its lit end.", 48, 12, 16, true, "gold"}, fuseSpark, "gold"},
        {{"smoke-ring", "Smoke ring", "Explosions", "A ring of smoke rises and widens.", 64, 22, 16, false, "smoke"}, smokeRing, "smoke"},
        {{"fireworks-show", "Fireworks show", "Explosions", "Shell after shell bursting, on a loop.", 96, 40, 16, true, "gold"}, fireworksShow, "pink"},
        {{"spark-shower", "Spark shower", "Explosions", "Sparks pouring down and bouncing, as from welding.", 64, 20, 20, true, "gold"}, sparkShower, "gold"},
        {{"bubble-pop", "Bubble pop", "Explosions", "A bubble swells, wobbles and pops.", 48, 16, 20, false, "water"}, bubblePop, "water"},
        {{"dust-burst", "Dust burst", "Explosions", "A ring of dust thrown outwards.", 64, 18, 20, false, "dust"}, dustBurst, "dust"},
        {{"firecrackers", "Firecrackers", "Explosions", "A string of small bangs going off in a row.", 64, 26, 20, false, "fire"}, firecrackers, "fire"},
        {{"paint-splat", "Paint splat", "Explosions", "A blot of paint lands, with fingers, drops and runs.", 64, 22, 16, false, "pink"}, paintSplat, "pink"},
        {{"flame", "Flame", "Fire", "A standing flame with a bright core and rising sparks.", 48, 16, 14, true, "fire"}, flame, "fire"},
        {{"embers", "Embers", "Fire", "Embers drifting up across the whole frame.", 64, 24, 14, true, "fire"}, embers, "fire"},
        {{"fire-pillar", "Fire pillar", "Fire", "A column of fire erupts from the ground and dies down.", 64, 28, 20, false, "fire"}, firePillar, "fire"},
        {{"fire-ring", "Ring of fire", "Fire", "A ring of flames spreads along the ground.", 64, 24, 20, false, "fire"}, fireRing, "fire"},
        {{"fireball", "Fireball", "Fire", "A fireball in flight, its tail streaming behind (flies right).", 64, 12, 20, true, "fire"}, fireball, "fire"},
        {{"meteor-impact", "Meteor impact", "Fire", "A meteor streaks in and explodes.", 64, 34, 20, false, "fire"}, meteorImpact, "fire"},
        {{"candle", "Candle", "Fire", "A candle flame leaning in a slight draught.", 32, 12, 10, true, "fire"}, candle, "fire"},
        {{"lava-bubbles", "Lava", "Fire", "A pool of lava with bubbles that swell and burst.", 64, 24, 12, true, "fire"}, lavaBubbles, "fire"},
        {{"flame-wave", "Wave of flame", "Fire", "A wall of fire sweeps across the ground (moves right).", 64, 22, 20, false, "fire"}, flameWave, "fire"},
        {{"torch", "Torch", "Fire", "A burning torch on its handle.", 48, 14, 14, true, "fire"}, torch, "fire"},
        {{"fire-trail", "Burning ground", "Fire", "A line of flames along the ground.", 64, 12, 12, true, "fire"}, fireTrail, "fire"},
        {{"fire-tornado", "Fire tornado", "Fire", "A turning column of fire, wider at the top.", 64, 16, 16, true, "fire"}, fireTornado, "fire"},
        {{"ember-burst", "Ember burst", "Fire", "A puff of embers that float up.", 64, 20, 20, false, "fire"}, emberBurst, "fire"},
        {{"flamethrower", "Flamethrower", "Fire", "A billowing cone of fire (blows right).", 64, 12, 20, true, "fire"}, flamethrower, "fire"},
        {{"fire-orbit", "Orbiting flames", "Fire", "Five small flames circling.", 64, 20, 16, true, "fire"}, fireOrbit, "fire"},
        {{"smolder", "Smouldering", "Fire", "Pulsing coals with threads of smoke.", 48, 24, 10, true, "fire"}, smolder, "fire"},
        {{"fire-wall", "Wall of fire", "Fire", "Fire rising all along the ground.", 64, 12, 14, true, "fire"}, fireWall, "fire"},
        {{"lantern", "Lantern", "Fire", "A hanging lantern flickering, with moths.", 48, 16, 12, true, "gold"}, lantern, "gold"},
        {{"match-strike", "Match strike", "Fire", "A match is struck, flares and settles.", 48, 24, 16, false, "fire"}, matchStrike, "blood"},
        {{"magic-burst", "Magic burst", "Magic", "A ring of force with twinkling motes.", 64, 20, 20, false, "magic"}, magicBurst, "pink"},
        {{"heal-aura", "Healing aura", "Magic", "A pulsing circle on the ground with rising plus signs.", 64, 24, 14, true, "heal"}, healAura, "heal"},
        {{"portal", "Portal", "Magic", "An upright gateway with matter spiralling into it.", 64, 24, 16, true, "magic"}, portal, "magic"},
        {{"charge-up", "Charge up", "Magic", "Motes are pulled into a growing core, then it releases.", 64, 30, 20, false, "gold"}, chargeUp, "gold"},
        {{"level-up", "Level up", "Magic", "A column of light with a ground ring and rising stars.", 64, 30, 20, false, "gold"}, levelUp, "gold"},
        {{"teleport", "Teleport", "Magic", "A beam narrows to a line while rings slide up it.", 64, 24, 20, false, "ice"}, teleport, "ice"},
        {{"shield", "Shield bubble", "Magic", "A protective bubble with a sheen crossing it.", 64, 20, 14, true, "ice"}, shield, "ice"},
        {{"summon-circle", "Summoning circle", "Magic", "A turning circle of runes on the ground with rising motes.", 64, 24, 14, true, "magic"}, summonCircle, "magic"},
        {{"magic-missile", "Magic missile", "Magic", "A bright bolt in flight with two winding strands (flies right).", 64, 12, 20, true, "magic"}, magicMissile, "magic"},
        {{"dark-void", "Dark void", "Magic", "A black hole dragging light round and in.", 64, 24, 14, true, "magic"}, darkVoid, "magic"},
        {{"holy-light", "Holy light", "Magic", "Shafts of light falling on a spot, with drifting motes.", 64, 24, 12, true, "gold"}, holyLight, "gold"},
        {{"buff-up", "Buff", "Magic", "Arrows rising: a stat goes up.", 48, 18, 14, true, "heal"}, buffUp, "heal"},
        {{"debuff-down", "Debuff", "Magic", "Arrows sinking: a stat goes down.", 48, 18, 14, true, "blood"}, debuffDown, "blood"},
        {{"orbiting-orbs", "Orbiting orbs", "Magic", "Three orbs circling, each with a tail.", 64, 18, 16, true, "magic"}, orbitingOrbs, "magic"},
        {{"spell-rings", "Spell rings", "Magic", "Rings rising around a caster.", 64, 18, 14, true, "ice"}, spellRings, "ice"},
        {{"star-fall", "Falling stars", "Magic", "Stars streaking down at a slant.", 64, 20, 16, true, "gold"}, starFall, "gold"},
        {{"shadow-tendrils", "Shadow tendrils", "Magic", "Dark tendrils swaying up out of a pool of shadow.", 64, 24, 12, true, "magic"}, shadowTendrils, "magic"},
        {{"power-aura", "Power aura", "Magic", "Flames climbing the outline of a figure; the middle stays clear.", 64, 12, 16, true, "gold"}, powerAura, "gold"},
        {{"mana-orb", "Mana orb", "Magic", "An orb with two currents chasing inside it.", 48, 16, 14, true, "water"}, manaOrb, "water"},
        {{"enchant-spiral", "Enchantment", "Magic", "Two strands of sparkles winding up round an item.", 48, 16, 14, true, "gold"}, enchantSpiral, "gold"},
        {{"spirit-wisps", "Spirit wisps", "Magic", "Three wisps wandering, each with a tail.", 64, 28, 14, true, "heal"}, spiritWisps, "heal"},
        {{"hex-shield", "Hex shield", "Magic", "A honeycomb barrier with light rolling outwards.", 64, 16, 14, true, "ice"}, hexShield, "ice"},
        {{"dispel", "Dispel", "Magic", "A ring breaks and winds inwards to nothing.", 64, 20, 20, false, "magic"}, dispel, "magic"},
        {{"time-warp", "Time warp", "Magic", "A clock face with its hands running backwards.", 64, 24, 12, true, "gold"}, timeWarp, "gold"},
        {{"rune-portal", "Rune circle", "Magic", "An upright circle of runes with turning squares.", 64, 24, 14, true, "magic"}, runePortal, "magic"},
        {{"arcane-missiles", "Arcane missiles", "Magic", "Three bolts winding round one line of flight (fly right).", 64, 12, 20, true, "magic"}, arcaneMissiles, "magic"},
        {{"holy-nova", "Holy nova", "Magic", "A ring of light bursts from a shining cross.", 64, 20, 20, false, "gold"}, holyNova, "gold"},
        {{"dark-pulse", "Dark pulse", "Magic", "Rings of shadow spreading from a black heart.", 64, 20, 20, false, "magic"}, darkPulse, "magic"},
        {{"soul-drain", "Soul drain", "Magic", "Motes of life pulled from one side to the other (left to right).", 64, 16, 16, true, "heal"}, soulDrain, "heal"},
        {{"barrier-wall", "Barrier wall", "Magic", "An upright wall of force with a sheen sliding up it.", 48, 16, 14, true, "ice"}, barrierWall, "ice"},
        {{"polymorph-puff", "Polymorph puff", "Magic", "A pop of smoke throwing off stars.", 64, 18, 20, false, "pink"}, polymorphPuff, "gold"},
        {{"magic-seal", "Magic seal", "Magic", "A turning pentagram on the ground with pillars of light.", 64, 20, 12, true, "blood"}, magicSeal, "blood"},
        {{"crystal-orbit", "Orbiting crystals", "Magic", "Four crystals circling and glinting.", 64, 16, 14, true, "ice"}, crystalOrbit, "ice"},
        {{"fairy-dust", "Fairy", "Magic", "A fairy looping about, shedding glittering dust.", 64, 24, 14, true, "gold"}, fairyDust, "pink"},
        {{"curse-skull", "Curse", "Magic", "A skull rises out of curling wisps and fades.", 48, 20, 16, false, "magic"}, curseSkull, "magic"},
        {{"ghost", "Ghost", "Magic", "A ghost bobbing, its hem rippling.", 48, 16, 12, true, "snow"}, ghost, "snow"},
        {{"levitate", "Levitation", "Magic", "Rings pressing down and dust lifted round a floating figure.", 64, 18, 14, true, "magic"}, levitate, "magic"},
        {{"bless", "Blessing", "Magic", "Rays open downwards like a fan, with falling motes.", 64, 22, 16, false, "gold"}, bless, "gold"},
        {{"ice-shatter", "Ice shatter", "Ice", "Shards tumble outwards and fall.", 64, 22, 20, false, "ice"}, iceShatter, "ice"},
        {{"frost-nova", "Frost nova", "Ice", "A freezing ring spreads along the ground, raising crystals.", 64, 22, 20, false, "ice"}, frostNova, "ice"},
        {{"ice-spikes", "Ice spikes", "Ice", "Spikes of ice burst out of the ground, from the middle outwards.", 64, 24, 20, false, "ice"}, iceSpikes, "ice"},
        {{"snowflake-burst", "Snowflake burst", "Ice", "Turning snowflakes fly out and drift down.", 64, 22, 20, false, "snow"}, snowflakeBurst, "snow"},
        {{"blizzard", "Blizzard", "Ice", "Snow driven hard across the frame.", 64, 12, 20, true, "snow"}, blizzard, "snow"},
        {{"ice-crystal", "Ice crystal", "Ice", "A crystal with a sheen crossing it and glints on its points.", 48, 20, 12, true, "ice"}, iceCrystal, "ice"},
        {{"frost-breath", "Frost breath", "Ice", "A cone of freezing mist (blows right).", 64, 20, 20, false, "ice"}, frostBreath, "ice"},
        {{"icicle-fall", "Falling icicles", "Ice", "Icicles drop one after another and break.", 64, 26, 20, false, "ice"}, icicleFall, "ice"},
        {{"frozen-ground", "Frozen ground", "Ice", "A sheet of ice spreads over the ground.", 64, 26, 16, false, "ice"}, frozenGround, "ice"},
        {{"cold-mist", "Cold mist", "Ice", "Mist lying low, with frost glinting in it.", 64, 32, 10, true, "snow"}, coldMist, "snow"},
        {{"snow-swirl", "Snow swirl", "Ice", "Snow carried round and up in a column.", 64, 20, 14, true, "snow"}, snowSwirl, "snow"},
        {{"ice-wall", "Ice wall", "Ice", "Blocks of ice rise shoulder to shoulder.", 64, 24, 20, false, "ice"}, iceWall, "ice"},
        {{"snowball-hit", "Snowball", "Ice", "A snowball flies in and bursts.", 64, 16, 20, false, "snow"}, snowballHit, "snow"},
        {{"hail", "Hail", "Ice", "Hailstones falling and bouncing.", 64, 14, 20, true, "ice"}, hail, "ice"},
        {{"lightning-strike", "Lightning strike", "Lightning", "A leader comes down, the bolt flashes, flickers and fades.", 64, 18, 20, false, "storm"}, lightningStrike, "storm"},
        {{"electric-orb", "Electric orb", "Lightning", "A bright core throwing short arcs.", 48, 16, 16, true, "storm"}, electricOrb, "storm"},
        {{"chain-lightning", "Chain lightning", "Lightning", "A crackling arc held between two points.", 64, 12, 16, true, "storm"}, chainLightning, "storm"},
        {{"static-sparks", "Static sparks", "Lightning", "Small sparks crackling here and there.", 48, 12, 16, true, "storm"}, staticSparks, "storm"},
        {{"storm-cloud", "Storm cloud", "Lightning", "A dark cloud with rain and a bolt now and then.", 64, 16, 12, true, "smoke"}, stormCloud, "storm"},
        {{"tesla-coil", "Tesla coil", "Lightning", "A coil throwing arcs off its top.", 64, 12, 16, true, "storm"}, teslaCoil, "storm"},
        {{"thunder-ball", "Thunder ball", "Lightning", "A ball of lightning in flight, arcs streaming behind (flies right).", 64, 12, 16, true, "storm"}, thunderBall, "storm"},
        {{"spark-ring", "Ring of arcs", "Lightning", "Arcs jumping from node to node round a turning ring.", 64, 12, 16, true, "storm"}, sparkRing, "storm"},
        {{"zap", "Zap", "Lightning", "A quick bolt across the frame (strikes right).", 64, 12, 24, false, "storm"}, zap, "storm"},
        {{"shock-status", "Shocked", "Lightning", "Arcs crawling over a shocked character.", 48, 12, 16, true, "storm"}, shockStatus, "storm"},
        {{"storm-flash", "Storm flash", "Lightning", "A cloud bank lit twice by a bolt.", 64, 16, 16, false, "smoke"}, stormFlash, "storm"},
        {{"splash", "Splash", "Water", "A jet jumps up, drops arc away and ripples spread.", 64, 20, 20, false, "water"}, splash, "water"},
        {{"rain", "Rain", "Water", "Slanting rain that breaks on the ground.", 64, 12, 20, true, "water"}, rain, "water"},
        {{"bubbles", "Bubbles", "Water", "Bubbles wobble upwards and pop.", 64, 28, 14, true, "water"}, bubbles, "water"},
        {{"geyser", "Geyser", "Water", "A jet of water shoots up, sprays and drops back.", 64, 28, 20, false, "water"}, geyser, "water"},
        {{"ripples", "Ripples", "Water", "Rings spreading on still water.", 64, 18, 12, true, "water"}, ripples, "water"},
        {{"drip", "Drip", "Water", "A drop swells, falls and breaks.", 48, 20, 14, true, "water"}, drip, "water"},
        {{"waterfall", "Waterfall", "Water", "A sheet of falling water with foam and mist.", 64, 12, 14, true, "water"}, waterfall, "water"},
        {{"fountain", "Fountain", "Water", "Jets of water arcing up and falling back.", 64, 20, 20, true, "water"}, sparkFountain, "water"},
        {{"puddle-drops", "Drops on water", "Water", "Raindrops landing and spreading rings.", 64, 25, 14, true, "water"}, puddleDrops, "water"},
        {{"wave-crash", "Wave", "Water", "A wave rises, runs across and falls (moves right).", 64, 26, 16, false, "water"}, waveCrash, "water"},
        {{"water-jet", "Water jet", "Water", "A hard stream striking a surface (sprays right).", 64, 10, 16, true, "water"}, waterJet, "water"},
        {{"whirlpool", "Whirlpool", "Water", "Water winding into a dark centre.", 64, 16, 12, true, "water"}, whirlpool, "water"},
        {{"water-orb", "Water orb", "Water", "A wobbling ball of water shedding drops.", 48, 16, 14, true, "water"}, waterOrb, "water"},
        {{"steam", "Steam", "Water", "Steam rising and thinning fast.", 48, 20, 12, true, "snow"}, steam, "snow"},
        {{"acid-splash", "Acid splash", "Water", "A splash of something green and nasty.", 64, 20, 20, false, "toxic"}, splash, "toxic"},
        {{"fish-jump", "Jumping fish", "Water", "A fish leaps in an arc, with a splash going in and coming out.", 64, 24, 16, true, "water"}, fishJump, "water"},
        {{"waves", "Waves", "Water", "Three rows of swell rolling.", 64, 16, 12, true, "water"}, waves, "water"},
        {{"snow", "Snow", "Weather and nature", "Near and far snowflakes drifting down.", 64, 28, 12, true, "snow"}, snow, "snow"},
        {{"leaves", "Falling leaves", "Weather and nature", "Leaves swaying down on the wind.", 64, 28, 12, true, "autumn"}, leaves, "autumn"},
        {{"fireflies", "Fireflies", "Weather and nature", "Wandering lights that glow and dim.", 64, 32, 12, true, "toxic"}, fireflies, "toxic"},
        {{"petals", "Falling petals", "Weather and nature", "Blossom petals swaying down.", 64, 28, 12, true, "pink"}, leaves, "pink"},
        {{"wind-gust", "Wind gust", "Weather and nature", "Streaks of wind crossing the frame, some curling.", 64, 20, 16, true, "snow"}, windGust, "snow"},
        {{"stars-twinkle", "Twinkling stars", "Weather and nature", "A night sky of faint and bright stars.", 64, 24, 10, true, "snow"}, starsTwinkle, "snow"},
        {{"fog-drift", "Drifting fog", "Weather and nature", "Banks of fog sliding past.", 64, 32, 10, true, "snow"}, fogDrift, "snow"},
        {{"aurora", "Aurora", "Weather and nature", "Curtains of light rippling in the sky.", 96, 32, 10, true, "heal"}, aurora, "magic"},
        {{"shooting-star", "Shooting star", "Weather and nature", "A star crosses the sky and leaves dust behind.", 64, 18, 20, false, "snow"}, shootingStar, "snow"},
        {{"dust-motes", "Dust motes", "Weather and nature", "Specks floating in still air.", 64, 32, 10, true, "dust"}, dustMotes, "dust"},
        {{"sandstorm", "Sandstorm", "Weather and nature", "Sand driven hard across the frame.", 64, 12, 20, true, "dust"}, blizzard, "dust"},
        {{"falling-ash", "Falling ash", "Weather and nature", "Flakes of ash drifting down, a few still glowing.", 64, 28, 12, true, "smoke"}, fallingAsh, "smoke"},
        {{"feathers", "Falling feathers", "Weather and nature", "Feathers swaying down.", 64, 28, 12, true, "snow"}, leaves, "snow"},
        {{"clouds-drift", "Drifting clouds", "Weather and nature", "Puffy clouds sliding past.", 96, 32, 8, true, "snow"}, cloudsDrift, "snow"},
        {{"tornado", "Tornado", "Weather and nature", "A swaying funnel with debris round its foot.", 64, 12, 14, true, "smoke"}, tornado, "smoke"},
        {{"butterflies", "Butterflies", "Weather and nature", "Butterflies fluttering about.", 64, 16, 10, true, "pink"}, butterflies, "gold"},
        {{"rainbow", "Rainbow", "Weather and nature", "A shimmering rainbow between two clouds.", 96, 16, 10, true, "snow"}, rainbow, "snow"},
        {{"sun-rays", "Sun", "Weather and nature", "A sun with long and short rays turning slowly.", 64, 24, 10, true, "gold"}, sunRays, "gold"},
        {{"wind-leaves", "Leaves on the wind", "Weather and nature", "Leaves tumbling along on a gust (blowing right).", 64, 20, 16, true, "autumn"}, windLeaves, "autumn"},
        {{"meteor-shower", "Meteor shower", "Weather and nature", "Meteors streaking down a starry sky.", 64, 24, 16, true, "snow"}, meteorShower, "snow"},
        {{"birds", "Birds", "Weather and nature", "A loose V of birds crossing the sky.", 96, 24, 10, true, "smoke"}, birds, "smoke"},
        {{"dandelion", "Dandelion seeds", "Weather and nature", "Seeds drifting up under their tufts.", 64, 28, 10, true, "dust"}, dandelion, "dust"},
        {{"big-snowflakes", "Snowflakes", "Weather and nature", "Large six-armed flakes turning as they fall.", 64, 28, 10, true, "ice"}, bigSnowflakes, "ice"},
        {{"hit-spark", "Hit spark", "Combat", "A star and streaks at the point of impact.", 48, 9, 24, false, "gold"}, hitSpark, "gold"},
        {{"slash", "Slash", "Combat", "A crescent sweep with a bright cutting edge.", 64, 10, 24, false, "steel"}, slash, "steel"},
        {{"poison-cloud", "Poison cloud", "Combat", "A churning cloud with rising bubbles.", 64, 24, 12, true, "toxic"}, poisonCloud, "toxic"},
        {{"blood-splat", "Blood splat", "Combat", "Drops flung out from a hit.", 48, 14, 20, false, "blood"}, bloodSplat, "blood"},
        {{"stun-stars", "Stun stars", "Combat", "Three stars circling a dazed head.", 48, 18, 14, true, "gold"}, stunStars, "gold"},
        {{"shield-break", "Shield break", "Combat", "A bubble cracks and its pieces fly apart.", 64, 22, 20, false, "ice"}, shieldBreak, "ice"},
        {{"muzzle-flash", "Muzzle flash", "Combat", "A gun's flash and a wisp of smoke (fires right).", 48, 10, 24, false, "fire"}, muzzleFlash, "fire"},
        {{"impact-ring", "Impact ring", "Combat", "A ring bursts outwards from a heavy hit.", 64, 14, 24, false, "gold"}, impactRing, "gold"},
        {{"cross-slash", "Cross slash", "Combat", "Two cuts crossing, then sparks.", 64, 14, 24, false, "steel"}, crossSlash, "steel"},
        {{"stab", "Stab", "Combat", "A straight thrust (to the right).", 64, 9, 24, false, "steel"}, stab, "steel"},
        {{"block-spark", "Block", "Combat", "A guard flashes and sparks spray off it.", 48, 11, 24, false, "gold"}, blockSpark, "gold"},
        {{"bullet-impact", "Bullet impact", "Combat", "A shot hits the ground: dust, chips and sparks.", 48, 12, 24, false, "dust"}, bulletImpact, "gold"},
        {{"rising-slash", "Rising slash", "Combat", "An upward crescent cut.", 64, 10, 24, false, "steel"}, risingSlash, "steel"},
        {{"spin-slash", "Spin slash", "Combat", "A full-circle sweep.", 64, 12, 24, false, "steel"}, spinSlash, "steel"},
        {{"claw-marks", "Claw marks", "Combat", "Three raking cuts.", 64, 12, 24, false, "blood"}, clawMarks, "blood"},
        {{"punch-impact", "Punch", "Combat", "A jagged burst where a blow lands.", 64, 10, 24, false, "gold"}, punchImpact, "gold"},
        {{"dash-lines", "Dash", "Combat", "Speed lines and a puff of dust (dashing right).", 64, 12, 24, false, "snow"}, dashLines, "snow"},
        {{"ground-pound", "Ground pound", "Combat", "A slam throws up rock, dust and a shock ring.", 64, 22, 20, false, "dust"}, groundPound, "dust"},
        {{"sword-clash", "Sword clash", "Combat", "Two blades meet in a burst of sparks.", 64, 14, 24, false, "steel"}, swordClash, "gold"},
        {{"bite", "Bite", "Combat", "Two rows of fangs snap shut.", 64, 12, 24, false, "smoke"}, bite, "blood"},
        {{"shuriken", "Shuriken", "Combat", "A throwing star spinning.", 32, 8, 20, true, "steel"}, shuriken, "steel"},
        {{"burn-status", "Burning", "Combat", "Small flames over a burning character.", 48, 12, 14, true, "fire"}, burnStatus, "fire"},
        {{"freeze-status", "Frozen", "Combat", "Crystals that grow, glint and melt in turn.", 48, 16, 12, true, "ice"}, freezeStatus, "ice"},
        {{"poison-status", "Poisoned", "Combat", "Bubbles rising and bursting, with drips.", 48, 16, 12, true, "toxic"}, poisonStatus, "toxic"},
        {{"shield-up", "Shield up", "Combat", "A shield pops up and fades.", 48, 18, 20, false, "ice"}, shieldUp, "ice"},
        {{"speed-lines", "Speed lines", "Combat", "Lines streaming past something moving right.", 64, 12, 20, true, "snow"}, speedLines, "snow"},
        {{"arrow-volley", "Arrow volley", "Combat", "Arrows come down at a slant and stick, quivering.", 64, 20, 20, false, "steel"}, arrowVolley, "blood"},
        {{"heal-burst", "Heal", "Combat", "A burst of plus signs floating up.", 64, 18, 20, false, "heal"}, healBurst, "heal"},
        {{"selection-arrow", "Selection arrow", "Combat", "A bobbing arrow over a target, with its mark on the ground.", 48, 12, 12, true, "gold"}, selectionArrow, "gold"},
        {{"bleed", "Bleeding", "Combat", "Drops forming, falling and spotting the ground.", 48, 16, 12, true, "blood"}, bleed, "blood"},
        {{"sparkle", "Sparkle", "Pickups", "Stars twinkling over an item.", 32, 16, 12, true, "gold"}, sparkle, "gold"},
        {{"coin-burst", "Coin burst", "Pickups", "Spinning coins jump up and fall.", 64, 22, 20, false, "gold"}, coinBurst, "gold"},
        {{"heart-pop", "Heart", "Pickups", "A heart pops up, floats and fades.", 48, 22, 20, false, "pink"}, heartPop, "pink"},
        {{"pickup-ring", "Pickup ring", "Pickups", "A ring closes and lifts as an item is taken.", 48, 16, 20, false, "gold"}, pickupRing, "gold"},
        {{"confetti", "Confetti", "Pickups", "Paper flakes shot up, turning as they fall.", 64, 26, 20, false, "ice"}, confetti, "pink"},
        {{"coin-spin", "Spinning coin", "Pickups", "A coin turning on the spot.", 32, 12, 12, true, "gold"}, coinSpin, "gold"},
        {{"gem-glint", "Gem", "Pickups", "A cut gem with a sheen and a glint.", 32, 20, 12, true, "ice"}, gemGlint, "ice"},
        {{"star-collect", "Star collected", "Pickups", "A star pops up and bursts into sparks.", 48, 20, 20, false, "gold"}, starCollect, "gold"},
        {{"exp-orbs", "Experience orbs", "Pickups", "Orbs curve in to one point and are absorbed.", 64, 24, 20, false, "heal"}, expOrbs, "heal"},
        {{"chest-glow", "Treasure glow", "Pickups", "Rays fanning up from an opened chest.", 64, 16, 12, true, "gold"}, chestGlow, "gold"},
        {{"check-mark", "Check mark", "Pickups", "A tick drawn in one stroke on a badge.", 48, 18, 20, false, "heal"}, checkMark, "heal"},
        {{"plus-one", "Plus one", "Pickups", "A +1 pops up and floats away.", 48, 18, 20, false, "gold"}, plusOne, "gold"},
        {{"loot-beam", "Loot beam", "Pickups", "A column of light marking a dropped item.", 48, 14, 14, true, "magic"}, lootBeam, "magic"},
        {{"shine-sweep", "Shine", "Pickups", "A band of light crossing a card or button, then a glint.", 48, 20, 16, true, "snow"}, shineSweep, "snow"},
        {{"click-ripple", "Click", "Pickups", "A ripple and ticks where something was pressed.", 48, 12, 24, false, "snow"}, clickRipple, "snow"},
        {{"ping", "Ping", "Pickups", "A steady dot sending out rings.", 32, 16, 14, true, "blood"}, pingDot, "blood"},
        {{"coin-collect", "Coin collected", "Pickups", "A spinning coin jumps up and bursts into sparkles.", 48, 18, 20, false, "gold"}, coinCollect, "gold"},
        {{"star-rain", "Star rain", "Pickups", "Little stars tumbling down.", 64, 24, 12, true, "gold"}, starRain, "gold"},
        {{"level-stars", "Three stars", "Pickups", "One, two, three stars land in their slots.", 96, 26, 16, false, "gold"}, levelStars, "gold"},
        {{"chest-burst", "Treasure burst", "Pickups", "Coins and gems fountain out of a chest.", 64, 22, 20, false, "gold"}, chestBurst, "ice"},
        {{"key-shine", "Key", "Pickups", "A key bobbing, with a sheen and a glint.", 48, 20, 12, true, "gold"}, keyShine, "gold"},
        {{"alert", "Alert", "Emotes", "An exclamation mark pops up and shakes.", 48, 16, 20, false, "fire"}, alertMark, "fire"},
        {{"sleep", "Sleeping", "Emotes", "Z's drifting up, growing as they go.", 48, 24, 10, true, "snow"}, sleepZ, "snow"},
        {{"music-notes", "Music notes", "Emotes", "Notes floating up and swaying.", 48, 24, 12, true, "ice"}, musicNotes, "pink"},
        {{"sweat-drops", "Sweat drops", "Emotes", "Drops flying off a worried head.", 48, 12, 20, false, "water"}, sweatDrops, "water"},
        {{"question", "Question", "Emotes", "A question mark pops up.", 48, 16, 20, false, "ice"}, questionMark, "ice"},
        {{"idea", "Idea", "Emotes", "A light bulb pops up and lights.", 48, 18, 20, false, "gold"}, ideaBulb, "gold"},
        {{"anger", "Anger", "Emotes", "A throbbing comic-book vein.", 32, 8, 12, true, "blood"}, angerMark, "blood"},
        {{"dizzy", "Dizzy", "Emotes", "A turning spiral with two stars.", 48, 12, 12, true, "gold"}, dizzySpiral, "gold"},
        {{"typing-dots", "Typing", "Emotes", "A speech bubble with three hopping dots.", 48, 14, 12, true, "smoke"}, typingDots, "smoke"},
        {{"heart-beat", "Heartbeat", "Emotes", "A heart beating: two quick beats and a rest.", 48, 16, 14, true, "pink"}, heartBeat, "pink"},
        {{"broken-heart", "Broken heart", "Emotes", "A heart shakes, cracks and falls apart.", 48, 22, 20, false, "pink"}, brokenHeart, "pink"},
        {{"tears", "Tears", "Emotes", "Two streams of tears arcing out.", 48, 10, 14, true, "water"}, tears, "water"},
        {{"shock-lines", "Shock", "Emotes", "Jagged strokes flying off a startled head.", 48, 12, 20, false, "gold"}, shockLines, "gold"},
        {{"thought-bubble", "Thinking", "Emotes", "A thought bubble filling with dots.", 48, 16, 6, true, "smoke"}, thoughtBubble, "smoke"},
        {{"love-hearts", "Hearts", "Emotes", "Hearts floating up.", 48, 18, 12, true, "pink"}, loveHearts, "blood"},
        {{"angry-steam", "Fuming", "Emotes", "Puffs of steam snorted out to each side.", 48, 12, 14, true, "snow"}, angrySteam, "snow"},
        {{"laugh", "Laughing", "Emotes", "HA HA HA hopping up.", 64, 18, 12, true, "gold"}, laugh, "gold"},
        {{"laser-beam", "Laser beam", "Sci-fi", "A beam charges, fires across the frame and thins out (fires right).", 64, 18, 20, false, "pink"}, laserBeam, "pink"},
        {{"warp-in", "Warp in", "Sci-fi", "Rows of light slide together into a figure, flash and fade.", 64, 24, 20, false, "ice"}, warpIn, "ice"},
        {{"plasma-ball", "Plasma ball", "Sci-fi", "A sphere with currents and filaments inside.", 64, 16, 14, true, "magic"}, plasmaBall, "magic"},
        {{"rocket-thrust", "Rocket thrust", "Sci-fi", "An engine's exhaust with shock diamonds (points down).", 48, 8, 20, true, "fire"}, rocketThrust, "fire"},
        {{"hologram-scan", "Hologram scan", "Sci-fi", "A panel of scan lines drawn by a bright bar, with glitches.", 64, 16, 14, true, "ice"}, hologramScan, "ice"},
        {{"emp-pulse", "EMP pulse", "Sci-fi", "Rings of crackling arcs spread from a flash.", 64, 18, 20, false, "storm"}, empPulse, "storm"},
        {{"glitch-blocks", "Glitch", "Sci-fi", "Blocks and tearing lines flickering.", 64, 12, 14, true, "pink"}, glitchBlocks, "ice"},
        {{"tractor-beam", "Tractor beam", "Sci-fi", "A cone of light with rings climbing it.", 64, 18, 14, true, "heal"}, tractorBeam, "heal"},
        {{"radar-ping", "Radar", "Sci-fi", "A sweeping arm lights contacts as it passes.", 64, 24, 12, true, "heal"}, radarPing, "heal"},
        {{"data-stream", "Data stream", "Sci-fi", "Columns of changing characters raining down.", 64, 16, 12, true, "heal"}, dataStream, "heal"},
        {{"plasma-shot", "Plasma shot", "Sci-fi", "A bolt of plasma shedding rings (flies right).", 64, 12, 20, true, "heal"}, plasmaShot, "heal"},
        {{"pixel-dissolve", "Dissolve", "Sci-fi", "A figure breaks into pixels from the top down.", 64, 24, 20, false, "ice"}, pixelDissolve, "ice"},
        {{"reticle", "Target lock", "Sci-fi", "A reticle with brackets turning round it.", 48, 16, 14, true, "blood"}, reticle, "blood"},
        {{"spinner", "Loading spinner", "Sci-fi", "A ring of dots, the bright one going round.", 32, 8, 12, true, "snow"}, spinner, "snow"},
        {{"power-core", "Power core", "Sci-fi", "A hexagonal core sending out pulses.", 64, 16, 14, true, "ice"}, powerCore, "ice"},
        {{"hyperspace", "Hyperspace", "Sci-fi", "Stars stretching into lines as they rush outwards.", 64, 12, 20, true, "ice"}, hyperspace, "ice"},
        {{"countdown-ring", "Countdown", "Sci-fi", "A ring empties clockwise, then flashes.", 48, 30, 15, false, "heal"}, countdownRing, "heal"},
        {{"scan-down", "Scan", "Sci-fi", "A scanning ring passes down a figure, leaving a grid.", 64, 22, 20, false, "heal"}, scanDown, "heal"},
        {{"electric-fence", "Electric fence", "Sci-fi", "Wires between two posts, crackling on and off.", 64, 12, 12, true, "storm"}, electricFence, "storm"},
        {{"tracers", "Tracer fire", "Sci-fi", "Rounds streaking past (flying right).", 64, 10, 20, true, "gold"}, tracers, "gold"},
        {{"swarm", "Swarm", "Sci-fi", "A cloud of motes orbiting a wandering centre.", 64, 24, 14, true, "toxic"}, swarm, "toxic"},
        {{"circuit", "Circuit", "Sci-fi", "Pulses of light running along the traces of a board.", 64, 20, 12, true, "heal"}, circuit, "heal"},
        {{"loading-bar", "Loading bar", "Sci-fi", "A bar fills with sliding stripes, then flashes.", 64, 30, 15, true, "ice"}, loadingBar, "ice"},
    };
    return list;
}

} // namespace

const std::vector<Info>& catalog() {
    static const std::vector<Info> list = [] {
        std::vector<Info> v;
        for (const Entry& e : entries()) v.push_back(e.info);
        return v;
    }();
    return list;
}

const Info* find(std::string_view id) {
    for (const Info& i : catalog())
        if (i.id == id) return &i;
    return nullptr;
}

const std::vector<std::string>& paletteNames() {
    static const std::vector<std::string> names = [] {
        std::vector<std::string> v;
        for (const Pal& p : kPals) v.emplace_back(p.name);
        return v;
    }();
    return names;
}

std::vector<Rgba8> paletteRamp(std::string_view name) {
    const Ramp* r = rampByName(name);
    return r ? std::vector<Rgba8>(r->begin(), r->end()) : std::vector<Rgba8>{};
}

const char* toString(Glow g) noexcept {
    switch (g) {
    case Glow::None: return "none";
    case Glow::Dither: return "dither";
    case Glow::Soft: return "soft";
    }
    return "dither";
}

bool glowFromString(std::string_view s, Glow& out) noexcept {
    for (Glow g : {Glow::None, Glow::Dither, Glow::Soft})
        if (s == toString(g)) {
            out = g;
            return true;
        }
    return false;
}

Result<Clip> render(const Options& opt) {
    // "explosion+shockwave": layers, the first at the back.
    std::vector<const Entry*> layers;
    for (std::size_t from = 0; from <= opt.id.size();) {
        const std::size_t plus = std::min(opt.id.find('+', from), opt.id.size());
        const std::string one = opt.id.substr(from, plus - from);
        const Entry* entry = nullptr;
        for (const Entry& e : entries())
            if (e.info.id == one) entry = &e;
        if (!entry) return Error{ErrorCode::NotFound, "Unknown effect \"" + one + "\""};
        layers.push_back(entry);
        from = plus + 1;
    }
    if (static_cast<int>(layers.size()) > kMaxLayers)
        return Error{ErrorCode::InvalidArgument, "At most " + std::to_string(kMaxLayers) + " effects can be layered"};
    Clip clip;
    clip.info = layers.front()->info;   // the first effect gives the size, length and speed
    for (std::size_t k = 1; k < layers.size(); ++k) {
        const Info& more = layers[k]->info;
        clip.info.id += "+" + more.id;
        clip.info.name += " + " + more.name;
        clip.info.description += " With: " + more.description;
        clip.info.loops = clip.info.loops && more.loops;   // one layer that ends makes it a one-shot
    }
    if (opt.size) {
        if (opt.size < 16 || opt.size > 256) return Error{ErrorCode::InvalidArgument, "Effect size must be 16 to 256 pixels"};
        clip.info.size = opt.size;
    }
    if (opt.frames) {
        if (opt.frames < 4 || opt.frames > 120) return Error{ErrorCode::InvalidArgument, "Effect length must be 4 to 120 frames"};
        clip.info.frames = opt.frames;
    }
    if (opt.fps) {
        if (opt.fps < 4 || opt.fps > 60) return Error{ErrorCode::InvalidArgument, "Effect speed must be 4 to 60 frames per second"};
        clip.info.fps = opt.fps;
    }
    if (opt.angle != 0 && opt.angle != 90 && opt.angle != 180 && opt.angle != 270)
        return Error{ErrorCode::InvalidArgument, "Effect angle must be 0, 90, 180 or 270 degrees"};
    const Ramp* over = nullptr;
    if (!opt.palette.empty()) {
        over = rampByName(opt.palette);
        if (!over) return Error{ErrorCode::InvalidArgument, "Unknown palette \"" + opt.palette + "\""};
        clip.info.palette = opt.palette;
    }
    const int n = clip.info.size;
    for (int f = 0; f < clip.info.frames; ++f) {
        Image frame;
        for (std::size_t k = 0; k < layers.size(); ++k) {
            const Entry& entry = *layers[k];
            Ctx o;
            o.seed = opt.seed + static_cast<unsigned>(k) * 7919u;   // layers do not share a particle pattern
            o.size = n;
            o.frames = clip.info.frames;
            o.frame = f;
            o.S = *rampByName("smoke");
            o.A = over ? *over : *rampByName(entry.info.palette);
            o.B = over ? *over : *rampByName(entry.accent);
            Painter p(n);
            entry.fn(p, static_cast<double>(f) / o.frames, o);
            Image layer = p.finish(opt.glow, opt.outline);
            if (k == 0) {
                frame = std::move(layer);
                continue;
            }
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    const Rgba8 top = layer.pixel(x, y), under = frame.pixel(x, y);
                    if (top.a == 0) continue;
                    // Dithered glow is light, not substance: it never covers the layer below.
                    if (top.a == 255 && under.a == 255 && p.isGlow(x, y)) continue;
                    if (top.a == 255 || under.a == 0) {
                        frame.setPixel(x, y, top);
                        continue;
                    }
                    // Soft glow over what is below: ordinary alpha blending.
                    const int a = top.a, ia = 255 - a, outA = a + under.a * ia / 255;
                    auto mix = [&](int t, int u) { return static_cast<std::uint8_t>((t * a + u * under.a * ia / 255) / std::max(1, outA)); };
                    frame.setPixel(x, y, Rgba8{mix(top.r, under.r), mix(top.g, under.g), mix(top.b, under.b), static_cast<std::uint8_t>(outA)});
                }
        }
        if (opt.mirror) {   // face the other way
            Image flipped(frame.width(), frame.height());
            for (int y = 0; y < frame.height(); ++y)
                for (int x = 0; x < frame.width(); ++x) flipped.setPixel(frame.width() - 1 - x, y, frame.pixel(x, y));
            frame = std::move(flipped);
        }
        if (opt.angle) {   // quarter turns clockwise: every pixel moves, none changes
            Image turned(n, n);
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    int tx = x, ty = y;
                    if (opt.angle == 90) tx = n - 1 - y, ty = x;
                    else if (opt.angle == 180) tx = n - 1 - x, ty = n - 1 - y;
                    else tx = y, ty = n - 1 - x;
                    turned.setPixel(tx, ty, frame.pixel(x, y));
                }
            frame = std::move(turned);
        }
        clip.frames.push_back(std::move(frame));
        clip.durations.push_back(static_cast<int>(std::lround(1000.0 / clip.info.fps)));
    }
    if (opt.reverse) std::reverse(clip.frames.begin(), clip.frames.end());
    return clip;
}

int sheetColumns(int frameSize, int frameCount) noexcept {
    return std::clamp(kSheetMaxWidth / std::max(1, frameSize), 1, std::max(1, frameCount));
}

Result<Files> writeFiles(const Clip& c, const Options& used, const std::filesystem::path& dir, bool overwrite) {
    namespace fs = std::filesystem;
    using nlohmann::json;
    if (c.frames.empty()) return Error{ErrorCode::InvalidArgument, "The effect has no frames"};
    std::error_code ec;
    fs::create_directories(dir, ec);
    Files out{dir / (c.info.id + ".png"), dir / (c.info.id + ".gif"), dir / (c.info.id + ".json")};
    if (!overwrite)
        for (const fs::path* p : {&out.png, &out.gif, &out.json})
            if (fs::exists(*p, ec)) return Error{ErrorCode::IoError, p->string() + " already exists"};
    const int n = c.info.size;
    const int count = static_cast<int>(c.frames.size());
    const int columns = sheetColumns(n, count), rows = (count + columns - 1) / columns;
    Image strip(n * columns, n * rows);
    std::vector<AnimFrame> anim;
    json frames = json::array();
    for (int i = 0; i < count; ++i) {
        const int x = (i % columns) * n, y = (i / columns) * n;
        const std::size_t k = static_cast<std::size_t>(i);
        strip.blit(c.frames[k], x, y);
        anim.push_back({c.frames[k], c.durations[k]});
        frames.push_back({{"x", x}, {"y", y}, {"w", n}, {"h", n}, {"duration", c.durations[k]}});
    }
    if (auto st = writePng(strip, out.png); !st) return st.error();
    auto bytes = encodeGif(anim, c.info.loops ? 0 : 1);
    if (!bytes) return bytes.error();
    if (auto st = writeFileAtomic(out.gif, bytes.value()); !st) return st.error();
    const json doc = {{"effect", c.info.id}, {"image", out.png.filename().string()}, {"frameWidth", n}, {"frameHeight", n}, {"fps", c.info.fps},
                      {"loops", c.info.loops},   {"palette", c.info.palette},          {"glow", toString(used.glow)}, {"seed", used.seed},
                      {"mirror", used.mirror},   {"angle", used.angle}, {"outline", used.outline}, {"reverse", used.reverse},                {"columns", columns},          {"rows", rows},
                      {"frames", frames}};
    const std::string text = doc.dump(2);
    if (auto st = writeFileAtomic(out.json, std::vector<std::uint8_t>(text.begin(), text.end())); !st) return st.error();
    return out;
}

} // namespace acestudio::pixelfx
