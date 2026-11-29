// Second set of effects. Included by PixelFx.cpp inside its unnamed
// namespace, after the helpers (Painter, Ctx, cloud, shell, bolt, flameBody).

// A small bitmap ('#' = a pixel), centred on (x, y), in whole pixels times `scale`.
template <std::size_t N> void glyph(Painter& p, double x, double y, const std::array<const char*, N>& rows, Rgba8 c, double a = 1, int scale = 1) {
    const int h = static_cast<int>(N), w = static_cast<int>(std::char_traits<char>::length(rows[0]));
    const int X0 = p.px(x) - w * scale / 2, Y0 = p.py(y) - h * scale / 2;
    for (int r = 0; r < h; ++r)
        for (int k = 0; k < w; ++k)
            if (rows[static_cast<std::size_t>(r)][k] == '#')
                for (int yy = 0; yy < scale; ++yy)
                    for (int xx = 0; xx < scale; ++xx) p.put(X0 + k * scale + xx, Y0 + r * scale + yy, c, a);
}
int glyphScale(const Ctx& o) { return std::max(1, static_cast<int>(std::lround(o.size / 48.0))); }

// A blade of light along a segment, thickest in the middle; only the part
// between s0 and s1 (0..1 along it) is drawn.
void blade(Painter& p, double x0, double y0, double x1, double y1, double w, double s0, double s1, Rgba8 core, Rgba8 edge, double a = 1) {
    const double dx = x1 - x0, dy = y1 - y0, len2 = std::max(1e-9, dx * dx + dy * dy);
    p.each(std::min(x0, x1) - w, std::min(y0, y1) - w, std::max(x0, x1) + w, std::max(y0, y1) + w, [&](int X, int Y, double u, double v) {
        const double s = ((u - x0) * dx + (v - y0) * dy) / len2;
        if (s < s0 || s > s1 || s < 0 || s > 1) return;
        const double d = std::abs((u - x0) * dy - (v - y0) * dx) / std::sqrt(len2), half = w * std::sin(kPi * s);
        if (d > half) return;
        p.put(X, Y, d < half * 0.45 ? core : edge, a);
    });
}

// ---- Explosions ----------------------------------------------------------------

void mushroomCloud(Painter& p, double t, const Ctx& o) {
    const double gy = -0.8, rise = easeOut(t * 1.6), top = gy + 1.25 * rise, a = 1 - smooth(0.7, 0.98, t);
    const double heat = 1 - smooth(0.05, 0.55, t);
    auto tone = [&](double k) { return heat > 0.2 ? at(o.A, heat * 0.8 + k) : o.S[static_cast<std::size_t>(std::clamp(static_cast<int>(1 + k * 6), 1, 4))]; };
    p.glow(0, gy + 0.4, 1.0, o.A[1], 1.3 * (1 - smooth(0, 0.6, t)));
    p.ring(0, gy, 1.05 * easeOut(t * 1.3), 0.22 * easeOut(t * 1.3), 0.05, o.S[4], 1 - smooth(0.2, 0.7, t));
    std::vector<Lump> stem, cap, skirt;
    for (int i = 0; i < 7; ++i) stem.push_back({0.04 * std::sin(i * 1.7 + t * 6), lerp(gy, top, i / 7.0), 0.13 + 0.03 * o.n(i, 1)});
    const double spread = 0.2 + 0.35 * easeOut(t * 1.2);
    for (int i = 0; i < 9; ++i) {
        const double ang = kTau * i / 9;
        cap.push_back({std::cos(ang) * spread, top + std::sin(ang) * spread * 0.4, (0.17 + 0.07 * o.n(i, 2)) * (0.5 + 0.5 * rise)});
    }
    cap.push_back({0, top + 0.06, 0.24 * (0.5 + 0.5 * rise)});
    for (int i = 0; i < 6; ++i) skirt.push_back({(i - 2.5) * 0.16, gy + 0.06, 0.1 + 0.05 * o.n(i, 3)});
    cloud(p, skirt, o.S[1], o.S[2], o.S[3], a, false);
    cloud(p, stem, tone(-0.2), tone(0.0), tone(0.15), a, false);
    cloud(p, cap, tone(-0.15), tone(0.05), tone(0.25), a, t < 0.75);
    if (t < 0.08) {
        p.disc(0, gy + 0.2, 0.3 + 4 * t, kWhite);
        p.plus(0, gy + 0.2, kWhite, kWhite, 1, static_cast<int>(std::lround(24 * o.size / 64.0)));
    }
}

void clusterPops(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 6; ++i) {
        const double start = i * 0.11, u = (t - start) / 0.4;
        if (u <= 0 || u >= 1) continue;
        const double x = (o.n(i, 1) - 0.5) * 1.3, y = (o.n(i, 2) - 0.5) * 1.3, r = 0.16 + 0.1 * o.n(i, 3);
        p.glow(x, y, r * 2.2, o.A[2], 1 - u);
        if (u < 0.25) {
            p.disc(x, y, r * (0.5 + 2 * u), kWhite);
        } else {
            const double k = (u - 0.25) / 0.75;
            p.ring(x, y, r * (1 + 0.6 * k), r * (1 + 0.6 * k), r * 0.6 * (1 - k) + 0.02, at(o.A, 0.8 - 0.5 * k), 1 - smooth(0.4, 1, k));
        }
        shell(p, o, u, x, y, 7, 30 + i * 9, r * 1.5, r * 2.8, o.A, 0.2, 0.15, 0, kTau, false);
    }
}

void groundCrack(Painter& p, double t, const Ctx& o) {
    const double cy = -0.2, grow = clamp01(t / 0.3), a = 1 - smooth(0.7, 0.98, t), hot = 1 - smooth(0.3, 0.8, t);
    p.glow(0, cy, 0.9, o.B[1], hot);
    for (int i = 0; i < 6; ++i) {
        const double ang = kTau * (i + 0.6 * o.n(i, 1)) / 6, len = 0.6 + 0.35 * o.n(i, 2);
        const double ex = std::cos(ang) * len, ey = cy + std::sin(ang) * len * 0.42;
        bolt(p, o, 0, cy, ex, ey, i * 3, 0.07, o.A[0], hot > 0.3 ? at(o.B, 0.5 + 0.5 * hot) : o.A[1], a, grow);
        if (grow >= 1 && i % 2 == 0)   // a side crack
            bolt(p, o, ex * 0.5, cy + (ey - cy) * 0.5, ex * 0.5 + std::cos(ang + 0.9) * 0.3, cy + (ey - cy) * 0.5 + std::sin(ang + 0.9) * 0.13, 50 + i, 0.04, o.A[0],
                 o.A[1], a);
    }
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {   // chips jump out
        const double ang = o.n(i, 3) * kTau, d = (0.2 + 0.6 * o.n(i, 4)) * easeOut(t * 1.5);
        p.dot(std::cos(ang) * d, cy + std::sin(ang) * d * 0.42 + 0.5 * std::sin(kPi * clamp01(t * 1.6)) * o.n(i, 5), o.A[3], 1 - smooth(0.4, 0.8, t));
    }
    if (t < 0.12) p.disc(0, cy, 0.3 * (1 - t / 0.12) + 0.05, 0.14 * (1 - t / 0.12) + 0.03, kWhite);
}

// ---- Fire ----------------------------------------------------------------------

void candle(Painter& p, double t, const Ctx& o) {
    const double by = -0.35, h = 0.95 + 0.06 * std::sin(kTau * t * 2), sway = 0.06 * std::sin(kTau * t);
    p.glow(0, by + 0.35, 0.9, o.A[1], 0.75 + 0.1 * std::sin(kTau * t * 2));
    p.each(-0.4, by, 0.4, by + h, [&](int X, int Y, double u, double v) {
        const double k = (v - by) / h;
        if (k < 0 || k > 1) return;
        // A teardrop: round at the bottom, a point at the top, leaning with the draught.
        const double half = 0.3 * std::sin(kPi * std::pow(k, 0.55)) * (1 - 0.35 * k), d = std::abs(u - sway * k * k) / std::max(1e-6, half);
        if (d > 1) return;
        p.put(X, Y, d < 0.3 && k < 0.5 ? kWhite : d < 0.55 && k < 0.7 ? o.A[5] : d < 0.8 ? o.A[4] : o.A[3]);
    });
    p.line(0, by - 0.02, 0, by + 0.14, o.S[0]);   // the wick
    p.each(-0.17, by - 0.62, 0.17, by - 0.04, [&](int X, int Y, double u, double v) {   // the candle
        if (std::abs(u) <= 0.17 && v <= by - 0.04 && v >= by - 0.62) p.put(X, Y, u < -0.05 ? kWhite : u < 0.08 ? o.S[5] : o.S[4]);
    });
    p.disc(0, by - 0.04, 0.16, 0.05, o.A[4]);     // melted wax
}

void lavaBubbles(Painter& p, double t, const Ctx& o) {
    const double gy = -0.55;
    p.glow(0, gy, 1.0, o.A[1], 0.9 + 0.1 * std::sin(kTau * t));
    p.disc(0, gy, 0.95, 0.3, o.A[1]);
    p.disc(0, gy + 0.02, 0.88, 0.25, o.A[2]);
    for (int i = 0; i < 6; ++i) {   // brighter currents drifting on the surface
        const double x = (o.n(i, 1) - 0.5) * 1.3 + 0.08 * std::sin(kTau * (t + o.n(i, 2))), y = gy + (o.n(i, 3) - 0.5) * 0.3;
        p.disc(x, y, 0.16 + 0.04 * std::sin(kTau * (t + o.n(i, 4))), 0.05, o.A[3]);
        p.disc(x, y + 0.01, 0.08, 0.025, o.A[4]);
    }
    for (int i = 0; i < 5; ++i) {
        const double u = fract(t + (i + 0.5 * o.n(i, 5)) / 5), x = (o.n(i, 6) - 0.5) * 1.3, y = gy + (o.n(i, 7) - 0.5) * 0.25, r = 0.07 + 0.07 * o.n(i, 8);
        if (u < 0.75) {   // a dome swells
            const double k = u / 0.75;
            p.disc(x, y + r * k * 0.4, r * (0.4 + 0.6 * k), r * k, o.A[3]);
            p.disc(x - r * 0.2, y + r * k * 0.6, r * 0.4 * k, r * 0.35 * k, o.A[5]);
        } else {   // and bursts
            const double k = (u - 0.75) / 0.25;
            p.ring(x, y, r * (1 + k), r * 0.4 * (1 + k), 0.02, o.A[4], 1 - k);
            for (int j = 0; j < 4; ++j) p.dot(x + (j - 1.5) * r * 0.8 * k, y + 0.4 * std::sin(kPi * k) * (0.5 + 0.5 * o.n(i * 4 + j, 9)), j % 2 ? kWhite : o.A[5]);
        }
    }
}

void flameWave(Painter& p, double t, const Ctx& o) {
    const double gy = -0.7, front = -1.2 + 3.1 * t, width = 0.75;
    p.glow(front - 0.2, gy + 0.3, 0.8, o.A[1], 1.0);
    const int n = o.count(16);
    for (int pass = 0; pass < 3; ++pass)
        for (int i = n - 1; i >= 0; --i) {
            const double back = static_cast<double>(i) / n, x = front - width * back;
            const double h = 1.15 * std::pow(1 - back, 0.6) * (0.75 + 0.25 * o.n(i + o.frame * 3, 1)), lean = -0.18 * back;
            // Tongues lean back from the front, tallest where it burns newest.
            const double w = 0.1 - 0.03 * back, shrink = pass == 0 ? 1.0 : pass == 1 ? 0.66 : 0.36;
            p.tri(x - w * shrink, gy, x + w * shrink, gy, x + lean, gy + h * shrink, pass == 0 ? o.A[2] : pass == 1 ? o.A[4] : o.A[5]);
            p.disc(x, gy + 0.03, w * shrink, 0.06 * shrink, pass == 0 ? o.A[2] : pass == 1 ? o.A[4] : kWhite);
        }
    const int m = o.count(12);
    for (int i = 0; i < m; ++i) {
        const double u = fract(t * 3 + o.n(i, 2));
        p.dot(front - width * o.n(i, 3) - 0.2 * u, gy + 0.3 + 0.9 * u, at(o.A, 0.95 - 0.6 * u), 1 - u);
    }
}

// ---- Magic ---------------------------------------------------------------------

void orbitingOrbs(Painter& p, double t, const Ctx& o) {
    const double rx = 0.72, ry = 0.26;
    auto orb = [&](int i) {
        const double ang = kTau * (t + i / 3.0), bob = 0.08 * std::sin(kTau * (t * 2 + i / 3.0));
        for (int k = 10; k >= 1; --k) {   // the tail along the orbit
            const double b = ang - k * 0.09;
            p.disc(std::cos(b) * rx, std::sin(b) * ry + bob, 0.05 * (1 - k / 11.0), at(o.A, 0.7 - 0.05 * k), 1 - k / 11.0);
        }
        const double x = std::cos(ang) * rx, y = std::sin(ang) * ry + bob, r = std::sin(ang) > 0 ? 0.09 : 0.12;
        p.glow(x, y, 0.3, o.A[1], 0.9);
        p.disc(x, y, r, o.A[3]);
        p.disc(x, y, r * 0.7, o.A[5]);
        p.disc(x - r * 0.2, y + r * 0.2, r * 0.35, kWhite);
    };
    for (int i = 0; i < 3; ++i)
        if (std::sin(kTau * (t + i / 3.0)) > 0) orb(i);
    for (int i = 0; i < 3; ++i)
        if (std::sin(kTau * (t + i / 3.0)) <= 0) orb(i);
}

void spellRings(Painter& p, double t, const Ctx& o) {
    p.glow(0, -0.7, 0.6, o.A[1], 0.7);
    for (int i = 0; i < 3; ++i) {
        const double u = fract(t + i / 3.0), y = -0.8 + 1.65 * u, rx = 0.2 + 0.4 * std::sqrt(std::sin(kPi * u));
        const double a = smooth(0, 0.1, u) * (1 - smooth(0.7, 1, u));
        p.ring(0, y, rx, rx * 0.3, 0.05, o.A[3], a);
        p.ring(0, y, rx, rx * 0.3, 0.025, o.A[5], a);
        for (int k = 0; k < 2; ++k) {
            const double ang = kTau * (t * 2 + k * 0.5 + i * 0.2);
            p.plus(std::cos(ang) * rx, y + std::sin(ang) * rx * 0.3, kWhite, o.A[5], a);
        }
    }
}

void starFall(Painter& p, double t, const Ctx& o) {
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + (i + 0.5 * o.n(i, 1)) / n), x0 = o.n(i, 2) * 2.4 - 0.6;
        const double x = x0 - 1.1 * u, y = 1.15 - 2.3 * u, a = 1 - smooth(0.75, 1, u);
        p.streak(x + 0.22, y + 0.46, x, y, o.A, 0.1, 0.9, 0, a);
        const bool big = o.n(i, 3) > 0.5;
        p.plus(x, y, kWhite, o.A[5], a, big ? 2 : 1);
        if (big && ((o.frame + i) & 1)) {
            const int X = p.px(x), Y = p.py(y);
            p.put(X + 1, Y + 1, o.A[4], a); p.put(X - 1, Y - 1, o.A[4], a); p.put(X + 1, Y - 1, o.A[4], a); p.put(X - 1, Y + 1, o.A[4], a);
        }
    }
}

void shadowTendrils(Painter& p, double t, const Ctx& o) {
    const double gy = -0.85;
    p.glow(0, gy, 0.8, o.A[0], 0.9);
    p.disc(0, gy, 0.85, 0.13, o.A[0]);
    p.disc(0, gy, 0.7, 0.08, o.A[1]);
    for (int i = 0; i < 6; ++i) {
        const double x0 = (i - 2.5) * 0.25 + (o.n(i, 1) - 0.5) * 0.1, h = (0.8 + 0.7 * o.n(i, 2)) * (0.85 + 0.15 * std::sin(kTau * (t + o.n(i, 3))));
        const int steps = 22;
        for (int k = 0; k <= steps; ++k) {   // thick at the root, a thread at the tip
            const double s = static_cast<double>(k) / steps, sway = 0.16 * s * std::sin(kTau * (s * 1.2 - t + o.n(i, 4)));
            const double x = x0 + sway, y = gy + h * s, r = 0.085 * (1 - s) + 0.012;
            p.disc(x, y, r + p.unit(), o.A[0]);
            p.disc(x, y, r, o.A[1]);
            if (r > 0.03) p.disc(x - r * 0.3, y, r * 0.45, o.A[2]);
            if (k == steps) p.plus(x, y, o.A[5], o.A[3]);
        }
    }
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 5));
        p.dot((o.n(i, 6) - 0.5) * 1.5, gy + 1.6 * u, o.A[3], smooth(0, 0.1, u) * (1 - smooth(0.5, 1, u)));
    }
}

void powerAura(Painter& p, double t, const Ctx& o) {
    const double gy = -0.82, rx = 0.42, ry = 0.78, cy = gy + ry;
    p.ring(0, gy, 0.62, 0.13, 0.04, o.A[4]);
    p.ring(0, gy, 0.8 * fract(t * 2) + 0.1, 0.17 * fract(t * 2) + 0.02, 0.03, o.A[3], 1 - fract(t * 2));
    // Tongues of flame standing on the outline of a figure and streaming up;
    // the middle stays clear for the character.
    const int n = 13;
    for (int pass = 0; pass < 2; ++pass)
        for (int side = -1; side <= 1; side += 2)
            for (int i = 0; i < n; ++i) {
                const double k = (i + 0.5) / n, ang = lerp(-kPi * 0.42, kPi * 0.5, k);   // from the feet round to the crown
                const double bx = side * std::cos(ang) * rx, by = cy + std::sin(ang) * ry;
                const double flick = 0.6 + 0.4 * o.n(i * 7 + (side > 0 ? 100 : 0) + ((o.frame + i) / 2) * 31, 1);
                const double h = (0.2 + 0.26 * k) * flick, w = 0.085, lean = side * 0.1 * (1 - k);
                if (pass == 0) p.tri(bx - w, by, bx + w, by, bx + lean, by + h, o.A[3]);
                else p.tri(bx - w * 0.5, by, bx + w * 0.5, by, bx + lean * 0.6, by + h * 0.6, o.A[5]);
            }
    const int m = o.count(14);
    for (int i = 0; i < m; ++i) {   // sparks torn off upwards
        const double u = fract(t * 2 + o.n(i, 5)), side = i % 2 ? 1.0 : -1.0;
        p.dot(side * (rx + 0.1 + 0.15 * o.n(i, 6)) * (1 - 0.4 * u), gy + 0.3 + 1.5 * u, u < 0.4 ? kWhite : o.A[4], 1 - u);
    }
}

// ---- Ice -----------------------------------------------------------------------

void blizzard(Painter& p, double t, const Ctx& o) {
    const int n = o.count(46);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * (1 + static_cast<int>(o.n(i, 1) * 2)) + o.n(i, 2)), y0 = o.n(i, 3) * 2.8 - 0.9;
        const double x = 1.25 - 2.5 * u, y = y0 - 1.0 * u + 0.05 * std::sin(kTau * (u * 2 + o.n(i, 4)));
        if (o.n(i, 5) > 0.55) p.streak(x + 0.2, y + 0.08, x, y, o.A, 0.4, 0.95, 0.2, 1);
        else if (o.n(i, 5) > 0.2) p.dot(x, y, o.A[5]);
        else p.plus(x, y, kWhite, o.A[3]);
    }
}

void iceCrystal(Painter& p, double t, const Ctx& o) {
    const double top = 0.8, mid = 0.15, bot = -0.8, w = 0.36, band = lerp(-1.3, 1.3, t);
    p.glow(0, 0, 0.95, o.A[1], 0.7 + 0.15 * std::sin(kTau * t));
    p.tri(-w, mid, 0, top, 0, bot, o.A[4]);    // the lit left faces
    p.tri(w, mid, 0, top, 0, bot, o.A[2]);     // the shaded right faces
    p.tri(-w, mid, 0, top, -w * 0.35, mid + 0.1, o.A[5]);
    p.tri(w, mid, 0, bot, w * 0.4, mid - 0.15, o.A[1]);
    p.line(0, top, 0, bot, o.A[3]);
    p.line(-w, mid, 0, top, kWhite);
    p.each(-w, bot, w, top, [&](int X, int Y, double u, double v) {   // a sheen crossing it
        const bool inside = v > mid ? std::abs(u) <= w * (top - v) / (top - mid) : std::abs(u) <= w * (v - bot) / (mid - bot);
        if (inside && std::abs(v - band - u * 0.6) < 0.09) p.put(X, Y, kWhite, 0.75);
    });
    const double pts[3][2] = {{0, top}, {-w, mid}, {w * 0.6, -0.2}};
    for (int i = 0; i < 3; ++i) {
        const double s = std::sin(kPi * fract(t + i / 3.0));
        if (s > 0.8) p.plus(pts[i][0], pts[i][1], kWhite, o.A[5], 1, 2);
        else if (s > 0.5) p.plus(pts[i][0], pts[i][1], kWhite, o.A[5]);
    }
}

void frostBreath(Painter& p, double t, const Ctx& o) {
    struct Puff {
        double x, y, r, a;
    };
    std::vector<Puff> puffs;
    for (int i = 0; i < 16; ++i) {   // each puff is blown out, swells and thins on its own
        const double u = (t - i * 0.03) / 0.55;
        if (u <= 0 || u >= 1) continue;
        puffs.push_back({-0.85 + 1.75 * (1 - (1 - u) * (1 - u)), (o.n(i, 1) - 0.5) * 1.0 * u, 0.05 + 0.2 * u, 1 - smooth(0.45, 1, u)});
    }
    for (const Puff& q : puffs) p.disc(q.x, q.y, q.r, o.A[3], q.a);
    for (const Puff& q : puffs) p.disc(q.x - q.r * 0.12, q.y + q.r * 0.14, q.r * 0.7, o.A[4], q.a);
    for (const Puff& q : puffs) p.disc(q.x - q.r * 0.22, q.y + q.r * 0.26, q.r * 0.4, o.A[5], q.a);
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {
        const double u = (t - o.n(i, 2) * 0.35) / 0.55;
        if (u <= 0 || u >= 1) continue;
        const double x = -0.85 + 1.8 * (1 - (1 - u) * (1 - u)), y = (o.n(i, 3) - 0.5) * 1.3 * u;
        if (((o.frame + i) & 1) != 0) p.plus(x, y, kWhite, o.A[5], 1 - smooth(0.6, 1, u));
        else p.dot(x, y, kWhite, 1 - smooth(0.6, 1, u));
    }
}

// ---- Lightning -------------------------------------------------------------------

void staticSparks(Painter& p, double, const Ctx& o) {
    const int roll = o.frame / 2;
    for (int i = 0; i < 7; ++i) {
        const int id = i * 13 + roll * 7;
        if (o.n(id, 1) < 0.35) continue;
        const double x = (o.n(id, 2) - 0.5) * 1.6, y = (o.n(id, 3) - 0.5) * 1.6, ang = o.n(id, 4) * kTau, len = 0.15 + 0.2 * o.n(id, 5);
        p.glow(x, y, 0.25, o.A[1], 0.9);
        bolt(p, o, x, y, x + std::cos(ang) * len, y + std::sin(ang) * len, id, 0.06, o.A[2], (o.frame & 1) ? kWhite : o.A[4]);
        bolt(p, o, x, y, x - std::cos(ang + 0.8) * len * 0.7, y - std::sin(ang + 0.8) * len * 0.7, id + 1, 0.05, o.A[2], o.A[4]);
        p.dot(x, y, kWhite);
    }
}

void stormCloud(Painter& p, double t, const Ctx& o) {
    const double cy = 0.55, bob = 0.02 * std::sin(kTau * t);
    const bool flash = o.frame % 8 < 2;
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {   // rain under it
        const double u = fract(t * 2 + o.n(i, 1)), x = (o.n(i, 2) - 0.5) * 1.3, y = cy - 0.15 - 1.3 * u;
        p.streak(x + 0.02, y + 0.12, x, y, o.B, 0.2, 0.5, 0.3, 1 - smooth(0.8, 1, u));
    }
    if (flash) {
        p.glow(0.05, cy - 0.5, 0.8, o.B[2], 1.2);
        bolt(p, o, 0.05, cy - 0.1, -0.1 + 0.3 * o.n(o.frame / 8, 3), -0.85, o.frame / 8, 0.14, o.B[3], kWhite);
    }
    std::vector<Lump> lumps;
    for (int i = 0; i < 7; ++i) lumps.push_back({(i - 3) * 0.2, cy + bob + 0.07 * std::sin(i * 2.1) + 0.02 * std::sin(kTau * (t + i * 0.3)), 0.2 + 0.05 * o.n(i, 4)});
    lumps.push_back({0.05, cy + bob + 0.15, 0.27});
    cloud(p, lumps, flash ? o.A[2] : o.A[0], flash ? o.A[4] : o.A[1], flash ? o.A[5] : o.A[2]);
}

// ---- Water -----------------------------------------------------------------------

void waterfall(Painter& p, double t, const Ctx& o) {
    const double w = 0.5, gy = -0.6;
    p.each(-w, gy, w, 1, [&](int X, int Y, double u, double v) {
        if (std::abs(u) > w || v < gy) return;
        // Each column of water has its own streaks, all sliding down.
        const double phase = fract(v * 1.3 + t * 2 + o.n(X, 1) * 3), edge = std::abs(u) / w;
        p.put(X, Y, edge > 0.88 ? o.A[2] : phase < 0.12 ? kWhite : phase < 0.4 ? o.A[5] : phase < 0.7 ? o.A[4] : o.A[3]);
    });
    std::vector<Lump> foam;
    for (int i = 0; i < 9; ++i)
        foam.push_back({(i - 4) * 0.15, gy + 0.03 + 0.05 * std::sin(kTau * (t * 2 + o.n(i, 2))), 0.11 + 0.05 * std::sin(kTau * (t * 2 + o.n(i, 3)))});
    for (const Lump& l : foam) p.disc(l.x, l.y, l.r * 1.2, l.r, o.A[4]);
    for (const Lump& l : foam) p.disc(l.x, l.y + l.r * 0.3, l.r * 0.85, l.r * 0.6, kWhite);
    p.disc(0, gy - 0.16, 0.85, 0.1, o.A[2]);   // the pool
    p.ring(0, gy - 0.16, 0.6 + 0.2 * fract(t * 2), 0.07, 0.03, o.A[4], 1 - fract(t * 2));
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {   // mist
        const double u = fract(t * 2 + o.n(i, 4));
        p.dot((o.n(i, 5) - 0.5) * 1.5, gy + 0.1 + 0.5 * u, u < 0.5 ? kWhite : o.A[5], 1 - u);
    }
}

void puddleDrops(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 5; ++i) {
        const double u = fract(t + (i + 0.4 * o.n(i, 1)) / 5), x = (o.n(i, 2) - 0.5) * 1.5, y = -0.3 + (o.n(i, 3) - 0.5) * 0.9;
        if (u < 0.2) {   // the drop comes down
            const double k = u / 0.2;
            p.streak(x, y + 1.0 * (1 - k) + 0.2, x, y + 1.0 * (1 - k), o.A, 0.3, 0.9, 0.2, 1);
        } else {
            const double k = (u - 0.2) / 0.8, r = 0.04 + 0.32 * easeOut(k);
            p.ring(x, y, r, r * 0.42, 0.03, at(o.A, 0.85 - 0.4 * k), 1 - smooth(0.3, 1, k));
            if (k > 0.25) p.ring(x, y, r * 0.5, r * 0.21, 0.03, o.A[3], 1 - smooth(0.4, 0.9, k));
            if (k < 0.2) p.dot(x, y + 0.12 * std::sin(kPi * k / 0.2), kWhite);
        }
    }
}

// ---- Weather and nature ----------------------------------------------------------

void fogDrift(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 7; ++i) {
        const double x = fract(o.n(i, 1) + t * (i % 2 ? 1 : 2)) * 3.4 - 1.7, y = (i - 3) * 0.27 + 0.05 * std::sin(kTau * (t + o.n(i, 2)));
        const double rx = 0.55 + 0.25 * o.n(i, 3), ry = 0.13 + 0.07 * o.n(i, 4);
        // Thick in the middle of a bank, thinning to nothing at its edge.
        p.each(x - rx, y - ry, x + rx, y + ry, [&](int X, int Y, double u, double v) {
            const double dx = (u - x) / rx, dy = (v - y) / ry, d = dx * dx + dy * dy;
            if (d < 1) p.put(X, Y, d < 0.25 ? o.A[4] : o.A[2], 0.62 * (1 - d));
        });
    }
}

void aurora(Painter& p, double t, const Ctx& o) {
    for (int X = 0; X < p.size(); ++X) {
        const double u = p.ux(X);
        for (int band = 0; band < 2; ++band) {
            const double top = 0.75 - band * 0.6 + 0.16 * std::sin(kTau * (u * 0.7 + t + band * 0.3)) + 0.07 * std::sin(kTau * (u * 1.9 - t));
            const double len = 0.75 + 0.25 * std::sin(kTau * (u * 1.1 - t + band * 0.5)), ray = 0.55 + 0.45 * std::sin(kTau * (u * 5 + t * 2 + band));
            for (int Y = p.py(top); Y <= p.py(top - len); ++Y) {
                const double k = (top - p.uy(Y)) / len;   // 0 at the bright upper edge
                const Rgba8 c = k < 0.12 ? o.A[5] : k < 0.4 ? o.A[4] : k < 0.7 ? o.A[3] : o.B[2];
                p.put(X, Y, c, (1 - k) * (0.35 + 0.5 * ray));
            }
        }
    }
    for (int i = 0; i < o.count(10); ++i) p.dot(o.n(i, 1) * 2 - 1, o.n(i, 2) * 0.9 + 0.1, kWhite, 0.4 + 0.6 * std::sin(kPi * fract(t + o.n(i, 3))));
}

void shootingStar(Painter& p, double t, const Ctx& o) {
    const double u = easeOut(t * 1.25), x = lerp(-0.95, 0.7, u), y = lerp(0.85, -0.3, u), a = 1 - smooth(0.7, 0.97, t);
    const double tail = 0.9 * std::sin(kPi * clamp01(t * 1.2));
    p.glow(x, y, 0.3, o.A[2], a);
    for (int k = -1; k <= 1; ++k) p.streak(x - tail, y + tail * 0.7 + k * p.unit(), x, y, o.A, 0.05, k ? 0.6 : 0.95, 0, a * (k ? 0.6 : 1));
    p.plus(x, y, kWhite, o.A[5], a, 2);
    const int n = o.count(12);
    for (int i = 0; i < n; ++i) {   // dust left along the path
        const double s = o.n(i, 1), born = s / 1.25;
        if (t < born) continue;
        const double age = (t - born) / 0.45;
        if (age >= 1) continue;
        p.dot(lerp(-0.95, 0.7, s) + (o.n(i, 2) - 0.5) * 0.08, lerp(0.85, -0.3, s) - 0.15 * age, ((o.frame + i) & 1) ? kWhite : o.A[4], 1 - age);
    }
}

void dustMotes(Painter& p, double t, const Ctx& o) {
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {
        const double x = (o.n(i, 1) - 0.5) * 1.8 + 0.1 * std::sin(kTau * (t + o.n(i, 2))), y = (o.n(i, 3) - 0.5) * 1.8 + 0.14 * std::sin(kTau * (t + o.n(i, 4)));
        const double lit = 0.5 + 0.5 * std::sin(kTau * (t * (1 + i % 2) + o.n(i, 5)));
        p.dot(x, y, lit > 0.7 ? o.A[5] : lit > 0.3 ? o.A[4] : o.A[2], 0.4 + 0.6 * lit);
    }
}

// ---- Combat ----------------------------------------------------------------------

void crossSlash(Painter& p, double t, const Ctx& o) {
    const double fade = 1 - smooth(0.6, 0.95, t);
    for (int k = 0; k < 2; ++k) {
        const double u = clamp01((t - 0.18 * k) / 0.3), tail = smooth(0.35, 0.9, (t - 0.18 * k));
        if (u <= 0) continue;
        const double sx = k ? 1.0 : -1.0;
        blade(p, -0.8 * sx, 0.8, 0.8 * sx, -0.8, 0.13, tail, easeOut(u), kWhite, o.A[4], fade);
    }
    if (t > 0.3) {
        const double u = (t - 0.3) / 0.7;
        shell(p, o, u, 0, 0, o.count(12), 40, 0.4, 0.95, o.A, 0.2, 0.1, 0, kTau, true);
        if (u < 0.25) p.plus(0, 0, kWhite, kWhite, 1, static_cast<int>(std::lround(9 * (1 - u * 4) * o.size / 64.0)));
    }
}

void stab(Painter& p, double t, const Ctx& o) {
    const double fade = 1 - smooth(0.55, 0.95, t), reach = easeOut(t * 3), tail = smooth(0.3, 0.9, t);
    blade(p, -0.95, 0, 0.9, 0, 0.12, tail, reach, kWhite, o.A[4], fade);
    blade(p, -0.6, 0.2, 0.35, 0.2, 0.03, tail, reach, o.A[4], o.A[2], fade * 0.8);
    blade(p, -0.6, -0.2, 0.35, -0.2, 0.03, tail, reach, o.A[4], o.A[2], fade * 0.8);
    if (t > 0.2) {   // the air bursts at the point
        const double u = (t - 0.2) / 0.8, a = 1 - smooth(0.2, 0.9, u);
        for (int i = -2; i <= 2; ++i) {
            if (i == 0) continue;
            const double ang = i * 0.5, d0 = 0.08 + 0.25 * easeOut(u), d1 = d0 + 0.2 * (1 - u);
            p.streak(0.85 + std::cos(ang) * d0, std::sin(ang) * d0, 0.85 + std::cos(ang) * d1, std::sin(ang) * d1, o.A, 0.9, 0.5, a, a * 0.4);
        }
        if (u < 0.3) p.plus(0.88, 0, kWhite, o.A[5], 1, 2);
    }
}

void blockSpark(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.5, 0.95, t);
    p.glow(0.1, 0, 0.7, o.A[2], 1.2 * (1 - smooth(0, 0.5, t)));
    p.each(-0.2, -0.9, 0.7, 0.9, [&](int X, int Y, double u, double v) {   // the guard: an arc that flashes
        const double d = std::hypot(u - 0.9, v), ang = std::atan2(v, u - 0.9);
        if (std::abs(std::abs(ang) - kPi) > 0.75 || std::abs(d - 0.85) > 0.05 * (1 - t) + 0.02) return;
        p.put(X, Y, t < 0.3 ? kWhite : o.A[4], a);
    });
    shell(p, o, t * 1.2, 0.08, 0, o.count(14), 50, 0.5, 1.2, o.A, 0.6, 0.12, kPi * 0.6, kPi * 1.4, true);
    if (t < 0.35) {
        const int arm = std::max(1, static_cast<int>(std::lround(9 * (1 - t / 0.35) * o.size / 64.0)));
        p.plus(0.06, 0, kWhite, o.A[5], 1, arm);
        p.disc(0.06, 0, 0.12 * (1 - t / 0.35), kWhite);
    }
}

void bulletImpact(Painter& p, double t, const Ctx& o) {
    const double gy = -0.5;
    std::vector<Lump> lumps;
    for (int i = 0; i < 6; ++i) {
        const double ang = kPi * (i + 0.5) / 6, d = 0.3 * easeOut(t * 1.5) * (0.5 + 0.5 * o.n(i, 1));
        lumps.push_back({std::cos(ang) * d * 1.3, gy + std::sin(ang) * d + 0.15 * t, (0.1 + 0.07 * o.n(i, 2)) * easeOut(t * 3) * (1 - 0.4 * t)});
    }
    cloud(p, lumps, o.A[1], o.A[3], o.A[4], 1 - smooth(0.3, 0.9, t), t < 0.5);
    shell(p, o, t * 1.4, 0, gy, o.count(12), 60, 0.4, 1.1, o.B, 0.9, 0.12, kPi * 0.12, kPi * 0.88, false);
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {
        const double ang = lerp(kPi * 0.2, kPi * 0.8, o.n(i, 3)), spd = 1.6 + 1.2 * o.n(i, 4), y = gy + std::sin(ang) * spd * t - 3.2 * t * t;
        if (y >= gy - 0.1) p.disc(std::cos(ang) * spd * t * 0.6, y, 0.03, o.A[1]);
    }
    if (t < 0.15) {
        p.plus(0, gy, kWhite, o.B[5], 1, static_cast<int>(std::lround(7 * (1 - t / 0.15) * o.size / 48.0)));
        p.glow(0, gy, 0.5, o.B[2], 1.2);
    }
}

// ---- Pickups ---------------------------------------------------------------------

void coinSpin(Painter& p, double t, const Ctx& o) {
    const double turn = std::cos(kTau * t), w = std::abs(turn), r = 0.62, bob = 0.05 * std::sin(kTau * t);
    if (w < 0.12) {   // edge on
        p.disc(0, bob, 0.05, r, o.A[2]);
        p.line(0, bob - r * 0.9, 0, bob + r * 0.9, o.A[5]);
    } else {
        p.disc(0, bob, r * w, r, o.A[1]);
        p.disc(0, bob, r * w * 0.88, r * 0.9, turn > 0 ? o.A[3] : o.A[2]);
        p.disc(0, bob, r * w * 0.62, r * 0.66, turn > 0 ? o.A[4] : o.A[3]);
        p.disc(-r * w * 0.25, bob + r * 0.3, r * w * 0.18, r * 0.22, turn > 0 ? kWhite : o.A[5]);
        p.disc(0, bob, r * w * 0.2, r * 0.36, o.A[2]);   // the stamp in the middle
    }
    const double s = std::sin(kPi * fract(t * 2));
    if (turn > 0.8 && s > 0.3) p.plus(r * 0.55, bob + r * 0.6, kWhite, o.A[5], 1, s > 0.8 ? 2 : 1);
}

void gemGlint(Painter& p, double t, const Ctx& o) {
    const double top = 0.5, girdle = 0.2, bot = -0.75, w = 0.7, tw = 0.4, band = lerp(-1.5, 1.5, t);
    p.glow(0, 0, 0.95, o.A[1], 0.7);
    // The crown (a trapezium), then the pavilion (a point), each in facets.
    p.tri(-w, girdle, -tw, top, tw, top, o.A[4]);
    p.tri(-w, girdle, tw, top, w, girdle, o.A[4]);
    p.tri(-w, girdle, -tw, top, -tw * 0.5, girdle, o.A[5]);
    p.tri(w, girdle, tw, top, tw * 0.5, girdle, o.A[3]);
    p.tri(-w, girdle, w, girdle, 0, bot, o.A[2]);
    p.tri(-w, girdle, -tw * 0.5, girdle, 0, bot, o.A[3]);
    p.tri(w, girdle, tw * 0.5, girdle, 0, bot, o.A[1]);
    p.line(-w, girdle, w, girdle, o.A[5]);
    p.line(-tw, top, tw, top, kWhite);
    p.each(-w, bot, w, top, [&](int X, int Y, double u, double v) {
        const bool inside = v > girdle ? std::abs(u) <= lerp(w, tw, (v - girdle) / (top - girdle)) : std::abs(u) <= w * (v - bot) / (girdle - bot);
        if (inside && std::abs(u - band + v * 0.5) < 0.1) p.put(X, Y, kWhite, 0.8);
    });
    const double s = std::sin(kPi * clamp01((t - 0.45) / 0.3));
    if (t > 0.45 && t < 0.75) {
        p.plus(-tw, top, kWhite, o.A[5], 1, std::max(1, static_cast<int>(std::lround(4 * s * o.size / 32.0))));
        p.plus(-tw, top, kWhite, kWhite);
    }
}

void starShape(Painter& p, double x, double y, double r, double turn, Rgba8 fill, Rgba8 light, Rgba8 rim, double a = 1) {
    double px[10], py[10];
    for (int i = 0; i < 10; ++i) {
        const double ang = turn + kPi / 2 + kTau * i / 10, rr = i % 2 ? r * 0.45 : r;
        px[i] = x + std::cos(ang) * rr;
        py[i] = y + std::sin(ang) * rr;
    }
    for (int i = 0; i < 10; i += 2) p.tri(px[i], py[i], px[(i + 9) % 10], py[(i + 9) % 10], px[(i + 1) % 10], py[(i + 1) % 10], i == 0 || i == 2 ? light : fill, a);
    for (int i = 1; i < 10; i += 2) p.tri(x, y, px[i], py[i], px[(i + 2) % 10], py[(i + 2) % 10], fill, a);
    for (int i = 0; i < 10; ++i) p.line(px[i], py[i], px[(i + 1) % 10], py[(i + 1) % 10], rim, a);
}

void starCollect(Painter& p, double t, const Ctx& o) {
    if (t < 0.55) {
        const double k = t / 0.55, grow = clamp01(k / 0.4), r = 0.6 * easeOut(grow) * (1 + 0.25 * std::sin(kPi * grow) * (1 - grow) * 2);
        p.glow(0, 0, 0.9, o.A[1], 0.9);
        starShape(p, 0, 0.05 * std::sin(kPi * k), r, 0.25 * std::sin(kTau * k), o.A[4], o.A[5], o.A[2]);
        p.dot(-r * 0.2, r * 0.25, kWhite);
    } else {
        const double u = (t - 0.55) / 0.45;
        p.glow(0, 0, 0.9, o.A[1], 1 - u);
        if (u < 0.3) starShape(p, 0, 0, 0.6 * (1 + u), 0, kWhite, kWhite, kWhite, 1 - u * 3.2);
        shell(p, o, u, 0, 0, o.count(16), 20, 0.5, 1.0, o.A, 0.25, 0.14, 0, kTau, true);
        p.ring(0, 0, 0.3 + 0.6 * easeOut(u), 0.3 + 0.6 * easeOut(u), 0.03, o.A[5], 1 - smooth(0.2, 0.9, u));
    }
}

void expOrbs(Painter& p, double t, const Ctx& o) {
    const int n = o.count(10);
    int arrived = 0;
    for (int i = 0; i < n; ++i) {
        const double start = 0.45 * i / n, u = clamp01((t - start) / 0.42);
        if (u <= 0) continue;
        if (u >= 1) { ++arrived; continue; }
        const double ang = o.n(i, 1) * kTau, far = 0.7 + 0.25 * o.n(i, 2), sx = std::cos(ang) * far, sy = std::sin(ang) * far;
        auto pos = [&](double v, double& x, double& y) {
            const double k = v * v, swing = std::sin(kPi * v) * 0.35 * (i % 2 ? 1 : -1);   // a curve in, speeding up
            x = sx * (1 - k) - sy * swing;
            y = sy * (1 - k) + sx * swing;
        };
        double x0, y0, x1, y1;
        pos(std::max(0.0, u - 0.18), x0, y0);
        pos(u, x1, y1);
        p.streak(x0, y0, x1, y1, o.A, 0.2, 0.8, 0, 1);
        p.disc(x1, y1, 0.055, o.A[4]);
        p.dot(x1, y1, kWhite);
    }
    const double pulse = clamp01(1 - std::abs(fract(t * n / 0.45 * 0.45) - 0.5) * 2);
    if (arrived > 0 && t < 0.92) {
        const double r = 0.05 + 0.012 * arrived + 0.03 * pulse, a = 1 - smooth(0.82, 0.92, t);
        p.glow(0, 0, 0.5, o.A[1], a);
        p.disc(0, 0, r * 1.5, o.A[3], a);
        p.disc(0, 0, r, kWhite, a);
    }
}

void chestGlow(Painter& p, double t, const Ctx& o) {
    const double gy = -0.75;
    p.glow(0, gy + 0.2, 0.9, o.A[1], 0.9);
    for (int i = 0; i < 7; ++i) {   // rays fanning up, breathing
        const double ang = kPi * (0.2 + 0.6 * i / 6.0), len = (i % 2 ? 1.05 : 1.45) * (0.85 + 0.15 * std::sin(kTau * (t + i * 0.21))), w = 0.07;
        const double ex = std::cos(ang) * len, ey = gy + std::sin(ang) * len, nx = -std::sin(ang) * w, ny = std::cos(ang) * w;
        p.tri(0, gy, ex + nx * 1.6, ey + ny * 1.6, ex - nx * 1.6, ey - ny * 1.6, o.A[2], 0.4);
        p.tri(0, gy, ex * 0.85 + nx * 0.7, gy + (ey - gy) * 0.85 + ny * 0.7, ex * 0.85 - nx * 0.7, gy + (ey - gy) * 0.85 - ny * 0.7, o.A[4]);
        p.tri(0, gy, ex * 0.6 + nx * 0.3, gy + (ey - gy) * 0.6 + ny * 0.3, ex * 0.6 - nx * 0.3, gy + (ey - gy) * 0.6 - ny * 0.3, kWhite);
    }
    p.disc(0, gy, 0.42, 0.1, kWhite);
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), x = (o.n(i, 2) - 0.5) * 1.3 * (0.3 + u), y = gy + 1.5 * u;
        if (o.n(i, 3) > 0.5 && u < 0.7) p.plus(x, y, kWhite, o.A[5], 1 - smooth(0.5, 0.9, u));
        else p.dot(x, y, kWhite, 1 - u);
    }
}

// ---- Emotes ----------------------------------------------------------------------

void alertMark(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 11> mark = {".##.", "####", "####", "####", "####", ".##.", ".##.", ".##.", "....", ".##.", ".##."};
    const double grow = clamp01(t / 0.2), a = 1 - smooth(0.75, 0.97, t);
    const double y = -0.25 + 0.4 * easeOut(grow) + 0.12 * std::sin(kPi * grow) * (1 - grow) * 2, shake = t > 0.25 && t < 0.6 ? 0.04 * std::sin(t * 90) : 0.0;
    const int s = glyphScale(o) * 2;
    p.glow(shake, y, 0.6, o.A[1], a);
    glyph(p, shake + p.unit() * s * 0.5, y - p.unit() * s * 0.5, mark, o.A[1], a, s);   // a drop shadow
    glyph(p, shake, y, mark, o.A[4], a, s);
    if (t > 0.15 && t < 0.7)
        for (int side = -1; side <= 1; side += 2) {
            p.line(side * 0.45, y + 0.3, side * 0.62, y + 0.42, o.A[5]);
            p.line(side * 0.5, y, side * 0.7, y, o.A[5]);
        }
}

void sleepZ(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 5> z = {"#####", "...#.", "..#..", ".#...", "#####"};
    for (int i = 0; i < 3; ++i) {
        const double u = fract(t + i / 3.0), x = -0.6 + 1.15 * u + 0.06 * std::sin(kTau * u), y = -0.7 + 1.35 * u;
        const int s = glyphScale(o) * (u < 0.33 ? 1 : u < 0.66 ? 2 : 3);
        const double a = smooth(0, 0.08, u) * (1 - smooth(0.75, 1, u));
        glyph(p, x, y, z, u > 0.66 ? kWhite : u > 0.33 ? o.A[4] : o.A[2], a, s);
    }
}

void musicNotes(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 8> note = {"..###", "..#.#", "..#..", "..#..", "..#..", "###..", "###..", ".#..."};
    static constexpr std::array<const char*, 8> pair = {".#####", ".#...#", ".#...#", ".#...#", "##..##", "##..##", "......", "......"};
    for (int i = 0; i < 4; ++i) {
        const double u = fract(t + i / 4.0), x = (i - 1.5) * 0.36 + 0.12 * std::sin(kTau * (u * 1.5 + i * 0.3)), y = -0.75 + 1.5 * u;
        const double a = smooth(0, 0.08, u) * (1 - smooth(0.7, 1, u));
        const Rgba8 c = i % 2 ? o.A[4] : o.B[4];
        if (i % 2) glyph(p, x, y, note, c, a, glyphScale(o));
        else glyph(p, x, y, pair, c, a, glyphScale(o));
    }
}

void sweatDrops(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.6, 0.95, t);
    for (int i = 0; i < 3; ++i) {
        const double u = clamp01(t * 1.5 - i * 0.12);
        if (u <= 0) continue;
        const double ang = kPi * (0.15 + 0.2 * i), d = 0.3 + 0.5 * easeOut(u), x = std::cos(ang) * d, y = -0.2 + std::sin(ang) * d - 0.3 * u * u, r = 0.14 - 0.015 * i;
        // A teardrop: round ahead, a point trailing back the way it came.
        const double tx = x - std::cos(ang) * r * 2.3, ty = y - std::sin(ang) * r * 2.3, nx = -std::sin(ang) * r, ny = std::cos(ang) * r;
        p.tri(x + nx, y + ny, x - nx, y - ny, tx, ty, o.A[2], a);
        p.disc(x, y, r, o.A[2], a);
        p.tri(x + nx * 0.6, y + ny * 0.6, x - nx * 0.6, y - ny * 0.6, lerp(x, tx, 0.7), lerp(y, ty, 0.7), o.A[4], a);
        p.disc(x, y, r * 0.68, o.A[4], a);
        p.disc(x + r * 0.25, y + r * 0.25, r * 0.25, kWhite, a);
    }
}

// ---- Sci-fi ----------------------------------------------------------------------

void rocketThrust(Painter& p, double t, const Ctx& o) {
    const double top = 0.85;
    p.glow(0, top - 0.3, 0.7, o.A[1], 1.0);
    struct Blob {
        double x, y, r, u;
    };
    std::vector<Blob> blobs;
    const int n = o.count(34);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * 2 + o.n(i, 1));
        blobs.push_back({(o.n(i, 2) - 0.5) * 0.16 * (1 - u) + 0.015 * std::sin(kTau * (u * 2 + o.n(i, 3))), top - 1.6 * u, 0.19 * std::pow(1 - u, 0.8) + 0.015, u});
    }
    for (const Blob& b : blobs) p.disc(b.x, b.y, b.r, at(o.A, 0.4 - 0.35 * b.u), 1 - smooth(0.6, 1, b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.7) p.disc(b.x, b.y, b.r * 0.65, at(o.A, 0.7 - 0.3 * b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.4) p.disc(b.x, b.y, b.r * 0.38, at(o.A, 0.98 - 0.3 * b.u));
    for (int k = 0; k < 3; ++k) {   // shock diamonds standing in the jet
        const double y = top - 0.22 - k * 0.24, r = (0.09 - k * 0.02) * ((o.frame + k) & 1 ? 1.0 : 0.75);
        p.tri(-r, y, r, y, 0, y + r * 1.3, kWhite);
        p.tri(-r, y, r, y, 0, y - r * 1.3, kWhite);
    }
    p.disc(0, top, 0.2, 0.06, kWhite);
}

void hologramScan(Painter& p, double t, const Ctx& o) {
    const double w = 0.55, h = 0.75, bar = lerp(h, -h, t);
    p.glow(0, 0, 1.0, o.A[1], 0.6);
    for (int Y = p.py(h); Y <= p.py(-h); ++Y) {
        const double v = p.uy(Y), near = 1 - clamp01(std::abs(v - bar) / 0.12);
        const bool glitch = o.n(Y + o.frame * 31, 1) > 0.93;
        const int shift = glitch ? static_cast<int>(std::lround((o.n(Y + o.frame, 2) - 0.5) * 8 * o.size / 64.0)) : 0;
        for (int X = p.px(-w); X <= p.px(w); ++X) {
            if (near > 0.5) p.put(X + shift, Y, near > 0.85 ? kWhite : o.A[5]);
            else if (Y & 1) p.put(X + shift, Y, glitch ? o.A[4] : o.A[2], 0.8 - 0.55 * fract((v - bar) / (2 * h)));   // fresh behind the bar, fading until it returns
        }
    }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2) {   // corner brackets
            p.line(sx * (w + 0.08), sy * (h + 0.08), sx * (w - 0.1), sy * (h + 0.08), o.A[4]);
            p.line(sx * (w + 0.08), sy * (h + 0.08), sx * (w + 0.08), sy * (h - 0.1), o.A[4]);
        }
}

void empPulse(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.55, 0.97, t);
    p.glow(0, 0, 0.9, o.A[1], 1.2 * (1 - smooth(0, 0.6, t)));
    for (int ringNo = 0; ringNo < 2; ++ringNo) {
        const double u = clamp01((t - 0.12 * ringNo) / (1 - 0.12 * ringNo));
        if (u <= 0) continue;
        const double r = 0.93 * easeOut(u);
        const int segs = 26;
        double lx = 0, ly = 0;
        for (int k = 0; k <= segs; ++k) {   // a ring of crackling arcs
            const double ang = kTau * k / segs, rr = r * (1 + 0.09 * (o.n(k % segs + o.frame * 29 + ringNo * 100, 1) - 0.5) * 2);
            const double x = std::cos(ang) * rr, y = std::sin(ang) * rr;
            if (k > 0) {
                p.line(lx, ly, x, y, ringNo ? o.A[2] : o.A[3], a * 0.8);
                if (!ringNo) p.line(lx * 0.97, ly * 0.97, x * 0.97, y * 0.97, (k + o.frame) % 3 ? o.A[4] : kWhite, a);
            }
            lx = x;
            ly = y;
        }
    }
    if (t < 0.2) {
        p.disc(0, 0, 0.26 * (1 - t / 0.2), kWhite);
        p.plus(0, 0, kWhite, kWhite, 1, static_cast<int>(std::lround(12 * (1 - t / 0.2) * o.size / 64.0)));
    }
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {
        const double ang = o.n(i + o.frame * 3, 2) * kTau, d = 0.93 * easeOut(t) * (0.5 + 0.5 * o.n(i + o.frame * 3, 3));
        p.dot(std::cos(ang) * d, std::sin(ang) * d, o.A[4], a);
    }
}

void glitchBlocks(Painter& p, double, const Ctx& o) {
    const int roll = o.frame / 2;
    const Rgba8 colours[] = {o.A[3], o.B[3], kWhite, o.A[5], o.B[4]};
    for (int i = 0; i < 11; ++i) {
        const int id = i * 17 + roll * 101;
        if (o.n(id, 1) < 0.3) continue;
        const double x = (o.n(id, 2) - 0.5) * 1.6, y = (o.n(id, 3) - 0.5) * 1.6, w = 0.06 + 0.4 * o.n(id, 4) * o.n(id, 4), h = 0.03 + 0.1 * o.n(id, 5);
        const Rgba8 c = colours[i % 5];
        p.each(x - w, y - h, x + w, y + h, [&](int X, int Y, double u, double v) {
            if (std::abs(u - x) <= w && std::abs(v - y) <= h) p.put(X, Y, c, o.n(id, 6) > 0.5 ? 1.0 : ((Y & 1) ? 1.0 : 0.0));
        });
    }
    for (int i = 0; i < 3; ++i) {   // tearing lines right across
        const double y = (o.n(i + roll * 53, 7) - 0.5) * 1.8;
        p.line(-1, y, 1, y, i % 2 ? o.A[4] : o.B[4], 0.5);
    }
}

void tractorBeam(Painter& p, double t, const Ctx& o) {
    const double top = 0.9, gy = -0.8;
    auto half = [&](double v) { return lerp(0.62, 0.12, (v - gy) / (top - gy)); };
    p.glow(0, gy, 0.8, o.A[1], 0.8);
    p.each(-0.65, gy, 0.65, top, [&](int X, int Y, double u, double v) {
        if (v < gy || v > top) return;
        const double d = std::abs(u) / half(v);
        if (d > 1) return;
        const double stripe = fract(v * 2 - t * 2);
        p.put(X, Y, d > 0.9 ? o.A[4] : stripe < 0.25 ? o.A[3] : o.A[2], d > 0.9 ? 1.0 : stripe < 0.25 ? 0.5 : 0.22);
    });
    for (int i = 0; i < 3; ++i) {   // rings climbing the beam
        const double u = fract(t + i / 3.0), y = lerp(gy, top, u), rx = half(y) + 0.03;
        p.ring(0, y, rx, rx * 0.25, 0.035, o.A[5], 1 - smooth(0.7, 1, u));
    }
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), y = lerp(gy, top, u);
        p.dot((o.n(i, 2) - 0.5) * 1.7 * half(y), y, kWhite, 1 - u);
    }
    p.disc(0, top, 0.2, 0.05, kWhite);
    p.ring(0, gy, 0.66, 0.15, 0.04, o.A[4]);
}

void radarPing(Painter& p, double t, const Ctx& o) {
    const double r = 0.88, sweep = kPi / 2 - kTau * t;
    p.glow(0, 0, 1.0, o.A[0], 0.5);
    p.each(-r, -r, r, r, [&](int X, int Y, double u, double v) {
        const double d = std::hypot(u, v);
        if (d > r) return;
        const double behind = fract((std::atan2(v, u) - sweep) / kTau);   // 0 just behind the arm
        if (behind < 0.22) p.put(X, Y, behind < 0.02 ? o.A[5] : at(o.A, 0.55 - 1.5 * behind), 1 - behind / 0.22);
    });
    p.ring(0, 0, r, r, 0.03, o.A[4]);
    p.ring(0, 0, r * 0.62, r * 0.62, 0.02, o.A[2], 0.6);
    p.ring(0, 0, r * 0.3, r * 0.3, 0.02, o.A[2], 0.6);
    p.line(-r, 0, r, 0, o.A[1], 0.4);
    p.line(0, -r, 0, r, o.A[1], 0.4);
    p.line(0, 0, std::cos(sweep) * r, std::sin(sweep) * r, kWhite);
    for (int i = 0; i < 4; ++i) {   // contacts light as the arm passes and fade
        const double ang = o.n(i, 1) * kTau, d = r * (0.3 + 0.6 * o.n(i, 2)), behind = fract((ang - sweep) / kTau);
        const double x = std::cos(ang) * d, y = std::sin(ang) * d;
        if (behind < 0.12) p.plus(x, y, kWhite, o.A[5]);
        else if (behind < 0.6) p.dot(x, y, o.A[4], 1 - behind);
    }
    p.disc(0, 0, 0.04, kWhite);
}
