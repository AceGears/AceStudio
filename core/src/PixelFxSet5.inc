// Fifth set of effects. Included by PixelFx.cpp inside its unnamed namespace,
// after PixelFxSet4.inc.

// ---- Explosions ----------------------------------------------------------------

void dustBurst(Painter& p, double t, const Ctx& o) {
    struct Puff {
        double x, y, r;
    };
    std::vector<Puff> puffs;
    for (int i = 0; i < 14; ++i) {   // a ring of dust thrown outwards that thins as it spreads
        const double ang = kTau * (i + 0.6 * o.n(i, 1)) / 14, d = (0.2 + 0.6 * o.n(i, 2)) * easeOut(t);
        puffs.push_back({std::cos(ang) * d, std::sin(ang) * d * 0.8 + 0.12 * t, (0.1 + 0.08 * o.n(i, 3)) * (0.5 + 0.7 * easeOut(t * 2)) * (1 - 0.45 * smooth(0.5, 1, t))});
    }
    const double a = 1 - smooth(0.35, 0.97, t);
    for (const Puff& q : puffs) p.disc(q.x, q.y, q.r, o.A[2], a);
    for (const Puff& q : puffs) p.disc(q.x - q.r * 0.12, q.y + q.r * 0.14, q.r * 0.7, o.A[3], a);
    if (t < 0.6)
        for (const Puff& q : puffs) p.disc(q.x - q.r * 0.22, q.y + q.r * 0.26, q.r * 0.36, o.A[5], a);
    shell(p, o, t * 1.2, 0, 0, o.count(12), 30, 0.5, 1.0, o.A, 0.5, 0.05, 0, kTau, false);
}

void firecrackers(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 7; ++i) {   // a string of them going off left to right
        const double start = 0.1 * i, u = (t - start) / 0.3, x = -0.78 + i * 0.26, y = -0.2 + 0.25 * std::sin(i * 1.7);
        if (u <= 0 || u >= 1) continue;
        p.glow(x, y, 0.35, o.A[2], 1.2 * (1 - u));
        if (u < 0.25) {
            p.disc(x, y, 0.07 + 0.25 * u, kWhite);
            p.plus(x, y, kWhite, o.A[5], 1, std::max(2, static_cast<int>(std::lround(5 * o.size / 64.0))));
        } else {
            const double k = (u - 0.25) / 0.75;
            std::vector<Lump> smoke{{x, y + 0.1 * k, 0.09 + 0.06 * k}, {x + 0.07, y + 0.05 + 0.12 * k, 0.07 + 0.05 * k}};
            cloud(p, smoke, o.S[2], o.S[3], o.S[4], 1 - smooth(0.2, 1, k), false);
        }
        shell(p, o, u, x, y, 6, 20 + i * 5, 0.2, 0.42, o.A, 0.6, 0.2, 0, kTau, false);
    }
}

void paintSplat(Painter& p, double t, const Ctx& o) {
    const double land = clamp01(t / 0.18), a = 1 - smooth(0.75, 0.98, t), s = easeOut(land);
    // A blot with fingers, and drops thrown further out.
    p.disc(0, 0, 0.36 * s, 0.32 * s, o.A[3], a);
    for (int i = 0; i < 9; ++i) {
        const double ang = kTau * (i + 0.5 * o.n(i, 1)) / 9, len = (0.35 + 0.35 * o.n(i, 2)) * s, w = 0.07 + 0.05 * o.n(i, 3);
        blade(p, 0, 0, std::cos(ang) * len * 1.5, std::sin(ang) * len * 1.5, w, 0, 0.72, o.A[3], o.A[3], a);
        p.disc(std::cos(ang) * len * 1.12, std::sin(ang) * len * 1.12, w * 0.8, o.A[3], a);
        const double far = len * 1.3 + (0.15 + 0.3 * o.n(i, 4)) * s;
        p.disc(std::cos(ang + 0.2) * far, std::sin(ang + 0.2) * far, 0.03 + 0.03 * o.n(i, 5), o.A[3], a);
    }
    p.disc(-0.1 * s, 0.1 * s, 0.14 * s, 0.1 * s, o.A[5], a);
    p.disc(0.02, -0.04, 0.3 * s, 0.24 * s, o.A[2], a * 0.35);
    if (t > 0.2) {   // it runs
        const double u = (t - 0.2) / 0.8;
        for (int i = 0; i < 3; ++i) {
            const double x = (i - 1) * 0.2 + (o.n(i, 6) - 0.5) * 0.1, len = (0.3 + 0.35 * o.n(i, 7)) * easeOut(u);
            p.each(x - 0.035, -0.25 - len, x + 0.035, -0.2, [&](int X, int Y, double uu, double v) {
                if (std::abs(uu - x) <= 0.035 && v <= -0.2 && v >= -0.25 - len) p.put(X, Y, o.A[3], a);
            });
            p.disc(x, -0.25 - len, 0.05, o.A[3], a);
        }
    }
}

// ---- Fire ----------------------------------------------------------------------

void fireWall(Painter& p, double t, const Ctx& o) {
    const double gy = -0.85;
    p.glow(0, -0.2, 1.0, o.A[1], 0.9);
    struct Blob {
        double x, y, r, u;
    };
    std::vector<Blob> blobs;
    const int n = o.count(70);
    for (int i = 0; i < n; ++i) {   // a wall: fire rising everywhere along the base
        const double u = fract(t * (1 + static_cast<int>(o.n(i, 1) * 2)) + o.n(i, 2)), x0 = o.n(i, 3) * 1.9 - 0.95;
        blobs.push_back({x0 + 0.06 * std::sin(kTau * (u * 1.5 + o.n(i, 4))), gy + (1.1 + 0.5 * o.n(i, 5)) * std::pow(u, 0.9), 0.17 * std::pow(1 - u, 0.8) + 0.02, u});
    }
    p.each(-1, gy - 0.05, 1, gy + 0.2, [&](int X, int Y, double, double v) {
        if (v >= gy - 0.05 && v <= gy + 0.2) p.put(X, Y, v < gy + 0.08 ? o.A[4] : o.A[3]);
    });
    for (const Blob& b : blobs) p.disc(b.x, b.y, b.r, at(o.A, 0.38 - 0.3 * b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.75) p.disc(b.x, b.y - b.r * 0.15, b.r * 0.66, at(o.A, 0.66 - 0.3 * b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.45) p.disc(b.x, b.y - b.r * 0.25, b.r * 0.38, at(o.A, 0.95 - 0.3 * b.u));
}

void lantern(Painter& p, double t, const Ctx& o) {
    const double flick = 0.85 + 0.15 * std::sin(kTau * t * 3) * std::sin(kTau * t), sway = 0.03 * std::sin(kTau * t);
    p.glow(sway, 0, 1.0, o.A[1], 1.0 * flick);
    p.glow(sway, 0, 0.5, o.A[2], 1.2 * flick);
    p.line(sway * 0.3, 0.95, sway, 0.55, o.S[2]);   // the hook
    p.each(sway - 0.24, -0.45, sway + 0.24, 0.5, [&](int X, int Y, double u, double v) {   // the frame
        const double du = std::abs(u - sway);
        if (v > 0.38 || v < -0.36) {
            if (du <= 0.24 && v <= 0.5 && v >= -0.45) p.put(X, Y, du < 0.1 ? o.S[3] : o.S[1]);
        } else if (du > 0.19 && du <= 0.22) p.put(X, Y, o.S[1]);
        else if (du <= 0.19) p.put(X, Y, v < -0.1 ? o.A[3] : o.A[4]);   // the glass, lit from inside
    });
    p.disc(sway, -0.05, 0.08, 0.14 * flick, o.A[5]);
    p.disc(sway, -0.08, 0.04, 0.08 * flick, kWhite);
    for (int i = 0; i < 3; ++i) {   // moths
        const double ang = kTau * (t * (1 + i % 2) + i / 3.0), x = sway + std::cos(ang) * (0.45 + 0.1 * i), y = 0.05 + std::sin(ang * 2) * 0.25;
        p.dot(x, y, o.S[5]);
        if (((o.frame + i) & 1) != 0) { p.dot(x - p.unit(), y + p.unit(), o.S[4]); p.dot(x + p.unit(), y + p.unit(), o.S[4]); }
    }
}

void matchStrike(Painter& p, double t, const Ctx& o) {
    const Ramp& wood = *rampByName("dust");
    const double hx = 0.1, hy = 0.05, a = 1 - smooth(0.8, 0.98, t);
    p.streak(-0.7, -0.75, hx, hy, wood, 0.3, 0.6, a, a);
    p.streak(-0.7 + p.unit(), -0.75, hx + p.unit(), hy, wood, 0.5, 0.8, a, a);
    if (t < 0.12) {   // the scrape
        for (int i = 0; i < 6; ++i) p.dot(hx + (o.n(i, 1) - 0.3) * 0.4 * t / 0.12, hy + (o.n(i, 2) - 0.5) * 0.2, kWhite);
        p.disc(hx, hy, 0.06, o.B[2]);
        return;
    }
    const double flare = t < 0.3 ? 1 + 1.4 * std::sin(kPi * (t - 0.12) / 0.18) : 1.0, h = 0.42 * flare * (1 - 0.25 * smooth(0.6, 1, t));
    p.glow(hx, hy + 0.15, 0.45 + 0.2 * (flare - 1), o.A[1], a * std::min(flare, 1.5));   // the flare-up lights more, not the whole canvas
    p.each(hx - 0.35, hy, hx + 0.35, hy + h + 0.1, [&](int X, int Y, double u, double v) {
        const double k = (v - hy) / h;
        if (k < 0 || k > 1) return;
        const double half = 0.15 * flare * std::sin(kPi * std::pow(k, 0.55)) * (1 - 0.35 * k), d = std::abs(u - hx - 0.04 * std::sin(kTau * t * 3) * k) / std::max(1e-6, half);
        if (d <= 1) p.put(X, Y, d < 0.3 && k < 0.5 ? kWhite : d < 0.6 ? o.A[5] : d < 0.85 ? o.A[4] : o.A[3], a);
    });
    p.disc(hx, hy, 0.05, o.S[0], a);
    if (t < 0.4) shell(p, o, (t - 0.12) / 0.28, hx, hy, o.count(10), 20, 0.2, 0.5, o.A, 0.3, 0.2, 0, kTau, false);
}

// ---- Magic ---------------------------------------------------------------------

void fairyDust(Painter& p, double t, const Ctx& o) {
    auto path = [&](double tt, double& x, double& y) {
        x = 0.62 * std::sin(kTau * tt);
        y = 0.4 * std::sin(kTau * 2 * tt) + 0.15 * std::cos(kTau * tt);
    };
    const int n = o.count(34);
    for (int i = 0; i < n; ++i) {   // dust shed along the path, sinking and winking out
        const double age = (i + o.n(i, 1)) / n;
        double x, y;
        path(t - age * 0.5, x, y);
        x += (o.n(i, 2) - 0.5) * 0.14 * age;
        y -= 0.5 * age * age + (o.n(i, 3) - 0.5) * 0.06;
        const double a = 1 - smooth(0.5, 1, age);
        if (((o.frame + i) % 3) == 0 && age < 0.6) p.plus(x, y, kWhite, at(o.A, 0.9 - 0.4 * age), a);
        else p.dot(x, y, at(o.A, 0.95 - 0.6 * age), a);
    }
    double x, y;
    path(t, x, y);
    p.glow(x, y, 0.3, o.A[1], 1.1);
    p.disc(x, y, 0.05, kWhite);
    const double flap = (o.frame & 1) ? 0.11 : 0.05;   // wings
    p.tri(x, y, x - 0.1, y + flap, x - 0.09, y - 0.02, o.B[5]);
    p.tri(x, y, x + 0.1, y + flap, x + 0.09, y - 0.02, o.B[5]);
}

void curseSkull(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 11> skull = {"..#####..", ".#######.", "#########", "#########", "##..#..##", "##..#..##", "#########", ".###.###.", "..#####..", "..#.#.#..", "..#.#.#.."};
    const double grow = clamp01(t / 0.2), y = -0.3 + 0.35 * easeOut(grow) + 0.25 * smooth(0.4, 1, t), a = 1 - smooth(0.65, 0.97, t);
    const int s = glyphScale(o) * 2;
    p.glow(0, y, 0.8, o.A[0], a);
    for (int i = 0; i < 5; ++i) {   // wisps curling up round it
        const double u = fract(t * 2 + i / 5.0), ang = kTau * (i / 5.0 + u * 0.4);
        p.disc(std::cos(ang) * (0.55 - 0.15 * u), y - 0.3 + 0.8 * u, 0.06 * (1 - u), o.A[2], a * (1 - u));
    }
    glyph(p, p.unit() * s * 0.5, y - p.unit() * s * 0.5, skull, o.A[0], a, s);
    glyph(p, 0, y, skull, t < 0.15 ? kWhite : o.A[4], a, s);
}

void ghost(Painter& p, double t, const Ctx& o) {
    const double bob = 0.07 * std::sin(kTau * t), sway = 0.05 * std::sin(kTau * t + 1);
    p.glow(sway, bob, 0.9, o.A[1], 0.6);
    p.each(-0.6, -0.9, 0.6, 0.9, [&](int X, int Y, double u, double v) {
        const double x = u - sway, y = v - bob, top = 0.7, rx = 0.4;
        // A dome on a sheet whose hem ripples.
        const double hem = -0.55 + 0.09 * std::sin(x * 16 - kTau * t * 2);
        if (std::abs(x) > rx || y < hem) return;
        if (y > 0.3 && (x * x) / (rx * rx) + (y - 0.3) * (y - 0.3) / ((top - 0.3) * (top - 0.3)) > 1) return;
        const bool edge = std::abs(x) > rx - 0.06 || (y > 0.3 && (x * x) / ((rx - 0.06) * (rx - 0.06)) + (y - 0.3) * (y - 0.3) / ((top - 0.36) * (top - 0.36)) > 1);
        p.put(X, Y, edge ? o.A[3] : x < -0.1 ? kWhite : o.A[5], y < hem + 0.25 ? 0.35 + 2.4 * (y - hem) : 1.0);   // it thins towards the hem
    });
    for (int side = -1; side <= 1; side += 2) p.disc(sway + side * 0.14, bob + 0.3, 0.055, 0.08, o.S[0]);   // eyes
    p.disc(sway, bob + 0.1, 0.06, 0.05 + 0.03 * std::sin(kTau * t), o.S[0]);                                   // a mouth
}

void levitate(Painter& p, double t, const Ctx& o) {
    const double gy = -0.82;
    p.glow(0, gy, 0.7, o.A[1], 0.7);
    for (int i = 0; i < 3; ++i) {   // rings pressed down against the ground
        const double u = fract(t + i / 3.0), rx = 0.25 + 0.5 * u;
        p.ring(0, gy + 0.3 * (1 - u), rx, rx * 0.26, 0.035, at(o.A, 0.9 - 0.5 * u), 1 - smooth(0.4, 1, u));
    }
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {   // dust and pebbles lifted round a figure that is not drawn
        const double u = fract(t + o.n(i, 1)), side = i % 2 ? 1.0 : -1.0, x = side * (0.3 + 0.35 * o.n(i, 2)), y = gy + 1.4 * u;
        const double a = smooth(0, 0.1, u) * (1 - smooth(0.6, 1, u));
        if (o.n(i, 3) > 0.7) p.disc(x, y, 0.035, o.S[3], a);
        else p.streak(x, y - 0.1, x, y, o.A, 0.2, 0.9, 0, a);
    }
}

void bless(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.7, 0.97, t), open = easeOut(clamp01(t / 0.3));
    p.glow(0, 0.6, 1.0, o.A[1], a);
    for (int i = 0; i < 7; ++i) {   // rays opening downwards like a fan
        const double ang = -kPi / 2 + (i - 3) * 0.2 * open, len = (i % 2 ? 1.3 : 1.6) * open, w = 0.05;
        const double ex = std::cos(ang) * len, ey = 0.95 + std::sin(ang) * len, nx = -std::sin(ang) * w, ny = std::cos(ang) * w;
        p.tri(0, 0.95, ex + nx * 2, ey + ny * 2, ex - nx * 2, ey - ny * 2, o.A[2], a * 0.4);
        p.tri(0, 0.95, ex + nx, ey + ny, ex - nx, ey - ny, i % 2 ? o.A[4] : o.A[5], a * 0.9);
    }
    p.disc(0, 0.95, 0.22, 0.1, kWhite, a);
    const int n = o.count(12);
    for (int i = 0; i < n; ++i) {
        const double u = clamp01(t * 1.3 - o.n(i, 1) * 0.3), x = (o.n(i, 2) - 0.5) * 1.3 * u, y = 0.9 - 1.6 * u;
        if (u > 0 && ((o.frame + i) & 1)) p.plus(x, y, kWhite, o.A[5], a);
        else if (u > 0) p.dot(x, y, kWhite, a);
    }
}

// ---- Ice -----------------------------------------------------------------------

void snowballHit(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.6, 0.97, t);
    if (t < 0.15) {
        const double k = t / 0.15, x = lerp(-0.9, 0, k);
        p.disc(x, 0.1 * (1 - k), 0.14, o.A[4]);
        p.disc(x - 0.03, 0.1 * (1 - k) + 0.03, 0.09, kWhite);
        p.streak(x - 0.4, 0.14 * (1 - k), x - 0.14, 0.1 * (1 - k), o.A, 0.2, 0.7, 0, 0.8);
        return;
    }
    const double u = (t - 0.15) / 0.85;
    std::vector<Lump> lumps;
    for (int i = 0; i < 8; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / 8, d = (0.15 + 0.5 * o.n(i, 2)) * easeOut(u);
        lumps.push_back({std::cos(ang) * d, std::sin(ang) * d - 0.35 * u * u, (0.1 + 0.07 * o.n(i, 3)) * (1 - 0.5 * u)});
    }
    cloud(p, lumps, o.A[3], o.A[5], kWhite, a);
    shell(p, o, u, 0, 0, o.count(16), 30, 0.4, 1.0, o.A, 0.8, 0.05, 0, kTau, false);
    if (u < 0.2) p.disc(0, 0, 0.3 * (1 - u * 5) + 0.05, kWhite);
}

void hail(Painter& p, double t, const Ctx& o) {
    const double gy = -0.85;
    const int n = o.count(18);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * (1 + static_cast<int>(o.n(i, 1) * 2)) + o.n(i, 2)), x0 = o.n(i, 3) * 2.2 - 1.0, fall = 0.6;
        if (u < fall) {
            const double k = u / fall, y = lerp(1.15, gy, k), x = x0 - 0.2 * k;
            p.streak(x + 0.03, y + 0.14, x, y, o.A, 0.3, 0.7, 0.2, 0.8);
            p.disc(x, y, 0.04, kWhite);
        } else {   // each stone bounces once
            const double k = (u - fall) / (1 - fall), x = x0 - 0.2 - 0.18 * k, y = gy + 0.35 * std::sin(kPi * k);
            p.disc(x, y, 0.04, k < 0.5 ? kWhite : o.A[4], 1 - smooth(0.7, 1, k));
            if (k < 0.2) p.ring(x0 - 0.2, gy, 0.1, 0.03, 0.02, o.A[4]);
        }
    }
}

// ---- Lightning -------------------------------------------------------------------

void shockStatus(Painter& p, double, const Ctx& o) {
    const int roll = o.frame / 2;
    const double rx = 0.4, ry = 0.75;
    for (int i = 0; i < 5; ++i) {   // arcs crawling over a figure that is not drawn
        const int id = i * 17 + roll * 9;
        if (o.n(id, 1) < 0.3) continue;
        const double a0 = o.n(id, 2) * kTau, a1 = a0 + (o.n(id, 3) - 0.5) * 2.4;
        bolt(p, o, std::cos(a0) * rx, std::sin(a0) * ry, std::cos(a1) * rx * 0.8, std::sin(a1) * ry * 0.8, id, 0.1, o.A[2], (i + roll) % 2 ? kWhite : o.A[4]);
        p.plus(std::cos(a0) * rx, std::sin(a0) * ry, kWhite, o.A[5]);
    }
    for (int i = 0; i < o.count(6); ++i) p.dot((o.n(i + roll * 5, 4) - 0.5) * 1.2, (o.n(i + roll * 5, 5) - 0.5) * 1.7, o.A[4]);
}

void stormFlash(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.55, 0.95, t);
    const bool lit = t < 0.12 || (t > 0.2 && t < 0.3);
    std::vector<Lump> lumps;
    for (int i = 0; i < 9; ++i) lumps.push_back({(i - 4) * 0.23, 0.72 + 0.08 * std::sin(i * 2.3), 0.22 + 0.06 * o.n(i, 1)});
    if (lit) {
        p.glow(0, 0.3, 1.0, o.B[2], 1.5);
        bolt(p, o, -0.2, 0.6, 0.15, -0.9, o.frame / 2, 0.2, o.B[3], kWhite);
        bolt(p, o, 0.0, 0.0, 0.6, -0.4, 5 + o.frame / 2, 0.1, o.B[2], o.B[4]);
    }
    cloud(p, lumps, lit ? o.A[3] : o.A[0], lit ? o.A[5] : o.A[1], lit ? kWhite : o.A[2], a);
    if (!lit && t > 0.3) {   // the afterglow on the ground
        p.ring(0.15, -0.9, 0.6 * easeOut((t - 0.3) / 0.7), 0.1 * easeOut((t - 0.3) / 0.7), 0.03, o.B[4], a);
    }
}

// ---- Water -----------------------------------------------------------------------

void fishJump(Painter& p, double t, const Ctx& o) {
    const Ramp& body = *rampByName("autumn");
    const double gy = -0.55, u = clamp01((t - 0.1) / 0.52);
    auto ripple = [&](double x, double start) {
        const double k = (t - start) / 0.38;
        if (k <= 0 || k >= 1) return;
        p.ring(x, gy, 0.45 * easeOut(k), 0.11 * easeOut(k), 0.03, o.A[4], 1 - smooth(0.3, 1, k));
        for (int i = 0; i < 5; ++i) {
            const double ang = lerp(kPi * 0.25, kPi * 0.75, i / 4.0), v = k * 0.5;
            const double y = gy + std::sin(ang) * 1.6 * v - 3.4 * v * v;
            if (y > gy) p.dot(x + std::cos(ang) * 0.9 * v, y, i % 2 ? kWhite : o.A[5]);
        }
    };
    ripple(-0.5, 0.08);
    ripple(0.5, 0.6);
    if (u > 0 && u < 1) {   // the fish goes over in an arc, nose first
        const double x = lerp(-0.5, 0.5, u), y = gy + 1.15 * std::sin(kPi * u), ang = std::atan2(1.15 * kPi * std::cos(kPi * u), 1.0);
        const double cx = std::cos(ang), sx = std::sin(ang), len = 0.2, wid = 0.08;
        p.tri(x - cx * len, y - sx * len, x - cx * (len + 0.14) - sx * 0.1, y - sx * (len + 0.14) + cx * 0.1, x - cx * (len + 0.14) + sx * 0.1, y - sx * (len + 0.14) - cx * 0.1, body[2]);
        for (int k = -6; k <= 6; ++k) {
            const double f = k / 6.0, r = wid * std::sqrt(1 - f * f * 0.8);
            p.disc(x + cx * len * f, y + sx * len * f, r, body[3]);
        }
        for (int k = -5; k <= 5; ++k) p.disc(x + cx * len * k / 6.0 + sx * 0.03, y + sx * len * k / 6.0 - cx * 0.03, wid * 0.4, body[5]);
        p.dot(x + cx * len * 0.7 - sx * 0.02, y + sx * len * 0.7 + cx * 0.02, o.S[0]);
    }
    p.each(-1, gy - 0.06, 1, gy, [&](int X, int Y, double uu, double v) {   // the water line
        if (v <= gy && v >= gy - 0.06 && fract(uu * 3 + t) < 0.6) p.put(X, Y, o.A[3], 0.7);
    });
}

void waves(Painter& p, double t, const Ctx& o) {
    for (int row = 0; row < 3; ++row) {   // three rows of swell, the near one biggest
        const double base = 0.3 - row * 0.45, amp = 0.07 + 0.035 * row, speed = (row % 2 ? -1 : 1) * (1 + row % 2);
        for (int X = 0; X < p.size(); ++X) {
            const double u = p.ux(X), top = base + amp * std::sin(kTau * (u * (0.8 + 0.15 * row) + speed * t + row * 0.3));
            const double slope = std::cos(kTau * (u * (0.8 + 0.15 * row) + speed * t + row * 0.3));
            for (int Y = std::max(0, p.py(top)); Y < p.size() && (row == 2 || Y <= p.py(base - 0.7)); ++Y) {   // each row fills down behind the next
                const double depth = top - p.uy(Y);
                p.put(X, Y, depth < 0.035 ? (slope > 0.3 ? kWhite : o.A[5]) : depth < 0.11 ? o.A[4] : depth < 0.24 ? o.A[3] : o.A[2]);
            }
        }
    }
    for (int i = 0; i < o.count(6); ++i) {
        const double s = std::sin(kPi * fract(t + o.n(i, 1)));
        if (s > 0.7) p.plus(o.n(i, 2) * 1.8 - 0.9, o.n(i, 3) * 0.9 - 0.7, kWhite, o.A[5]);
    }
}

// ---- Weather and nature ----------------------------------------------------------

void birds(Painter& p, double t, const Ctx& o) {
    for (int flock = 0; flock < 2; ++flock)
    for (int i = 0; i < 5; ++i) {   // a loose V crossing the sky; a second follows half a loop behind
        const double rank = std::abs(i - 2), x = fract(t + flock * 0.5) * 3.2 - 1.6 - rank * 0.2, y = 0.3 - flock * 0.6 - rank * 0.18 * (i < 2 ? 1 : -1) * (i == 2 ? 0 : 1) + 0.03 * std::sin(kTau * (t * 2 + i * 0.2));
        const int beat = (o.frame + i) % 4;
        const double lift = beat == 0 ? 0.1 : beat == 2 ? -0.06 : 0.02, span = 0.13;
        p.line(x - span, y + lift, x, y, o.A[5]);
        p.line(x + span, y + lift, x, y, o.A[5]);
        p.line(x - span, y + lift - p.unit(), x, y - p.unit(), o.A[3]);
        p.line(x + span, y + lift - p.unit(), x, y - p.unit(), o.A[3]);
        p.dot(x, y, kWhite);
    }
}

void dandelion(Painter& p, double t, const Ctx& o) {
    const int n = o.count(9);
    for (int i = 0; i < n; ++i) {   // seeds drifting up and across under their parachutes
        const double u = fract(t + o.n(i, 1)), x = o.n(i, 2) * 2.0 - 1.2 + 0.5 * u + 0.08 * std::sin(kTau * (u * 2 + o.n(i, 3))), y = -1.0 + 2.1 * u;
        const int X = p.px(x), Y = p.py(y);
        for (int k = -2; k <= 2; ++k) p.put(X + k, Y - 2 - (k == 0 ? 1 : std::abs(k) == 1 ? 1 : 0), kWhite);   // the tuft
        p.put(X - 1, Y - 2, o.A[4]);
        p.put(X + 1, Y - 2, o.A[4]);
        p.put(X, Y - 1, o.A[3]);
        p.put(X, Y, o.A[3]);
        p.put(X, Y + 1, o.A[1]);   // the seed
    }
}

void bigSnowflakes(Painter& p, double t, const Ctx& o) {
    const int n = o.count(6);
    for (int i = 0; i < n; ++i) {   // large six-armed flakes turning as they fall
        const double u = fract(t + (i + 0.4 * o.n(i, 1)) / n), x = o.n(i, 2) * 1.6 - 0.8 + 0.1 * std::sin(kTau * (u + o.n(i, 3))), y = 1.2 - 2.4 * u;
        const double r = 0.13 + 0.07 * o.n(i, 4), turn = kTau * (u * (i % 2 ? 1 : -1) / 6 + o.n(i, 5));
        for (int arm = 0; arm < 6; ++arm) {
            const double ang = turn + kTau * arm / 6, ex = x + std::cos(ang) * r, ey = y + std::sin(ang) * r;
            p.line(x, y, ex, ey, o.A[5]);
            for (int side = -1; side <= 1; side += 2) {   // barbs
                const double b = ang + side * 0.8, mx = x + std::cos(ang) * r * 0.6, my = y + std::sin(ang) * r * 0.6;
                p.line(mx, my, mx + std::cos(b) * r * 0.3, my + std::sin(b) * r * 0.3, o.A[4]);
            }
            p.dot(ex, ey, kWhite);
        }
        p.dot(x, y, kWhite);
    }
}

// ---- Combat ----------------------------------------------------------------------

void arrowVolley(Painter& p, double t, const Ctx& o) {
    const Ramp& wood = *rampByName("dust");
    const double gy = -0.8;
    for (int i = 0; i < 6; ++i) {   // arrows come down at a slant and stick
        const double start = 0.07 * i, land = start + 0.3, tx = -0.6 + i * 0.25 + (o.n(i, 1) - 0.5) * 0.1, ang = -kPi * 0.36, len = 0.34;
        if (t < start) continue;
        const double k = clamp01((t - start) / (land - start)), a = 1 - smooth(0.8, 0.98, t);
        const double quiver = t > land && t < land + 0.15 ? 0.04 * std::sin((t - land) * 120) * (1 - (t - land) / 0.15) : 0.0;
        const double hx = tx + std::cos(ang) * (1 - k) * -1.6, hy = gy + std::sin(ang) * (1 - k) * -1.6;   // the head
        const double bx = hx - std::cos(ang + quiver) * len, by = hy - std::sin(ang + quiver) * len;
        p.line(bx, by, hx, hy, wood[3], a);
        p.dot(hx, hy, o.A[5], a);
        p.dot(hx - std::cos(ang) * 0.03, hy - std::sin(ang) * 0.03, o.A[4], a);
        for (int side = -1; side <= 1; side += 2)   // fletching
            p.line(bx, by, bx - std::cos(ang + side * 0.7) * 0.07, by - std::sin(ang + side * 0.7) * 0.07, o.B[3], a);
        if (k >= 1 && t < land + 0.2) p.ring(tx, gy, 0.14 * (t - land) / 0.2 + 0.02, 0.04, 0.02, o.S[4], 1 - (t - land) / 0.2);
    }
}

void healBurst(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.55, 0.97, t);
    p.glow(0, 0, 0.9, o.A[1], 1.2 * (1 - smooth(0, 0.6, t)));
    p.ring(0, 0, 0.9 * easeOut(t), 0.9 * easeOut(t), 0.08 * (1 - t) + 0.02, o.A[3], a * 0.8);
    const int n = 9;
    for (int i = 0; i < n; ++i) {   // plus signs thrown out and floating up
        const double ang = kTau * (i + 0.5 * o.n(i, 1)) / n, d = (0.3 + 0.5 * o.n(i, 2)) * easeOut(t), x = std::cos(ang) * d, y = std::sin(ang) * d + 0.3 * t;
        const int arm = std::max(1, static_cast<int>(std::lround((i % 3 == 0 ? 3 : 2) * o.size / 64.0)));
        const int X = p.px(x), Y = p.py(y);
        for (int k = -arm; k <= arm; ++k) {
            p.put(X + k, Y, k == 0 ? kWhite : o.A[4], a); p.put(X + k, Y + 1, o.A[3], a);
            p.put(X, Y + k, k == 0 ? kWhite : o.A[4], a); p.put(X + 1, Y + k, o.A[3], a);
        }
    }
    if (t < 0.25) {
        const int arm = std::max(2, static_cast<int>(std::lround(9 * (1 - t / 0.25) * o.size / 64.0)));
        p.plus(0, 0, kWhite, o.A[5], 1, arm);
        p.disc(0, 0, 0.14 * (1 - t / 0.25), kWhite);
    }
}

void selectionArrow(Painter& p, double t, const Ctx& o) {
    const double bob = 0.1 * std::sin(kTau * t), y = 0.25 + bob, w = 0.34, h = 0.36;
    p.glow(0, y, 0.6, o.A[1], 0.7);
    p.tri(-w - 0.05, y + h * 0.5 + 0.05, w + 0.05, y + h * 0.5 + 0.05, 0, y - h * 0.5 - 0.07, o.A[1]);   // an arrow pointing down
    p.tri(-w, y + h * 0.5, w, y + h * 0.5, 0, y - h * 0.5, o.A[3]);
    p.tri(-w, y + h * 0.5, 0, y + h * 0.5, 0, y - h * 0.5, o.A[4]);
    p.line(-w, y + h * 0.5, w, y + h * 0.5, kWhite);
    const double ry = 0.07 + 0.01 * std::sin(kTau * t), rx = 0.42 - 0.08 * bob / 0.1;   // its mark on the ground
    p.ring(0, -0.75, rx, ry, 0.03, o.A[4]);
    p.ring(0, -0.75, rx * 0.6, ry * 0.6, 0.02, o.A[2], 0.7);
}

void bleed(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 4; ++i) {   // drops form, fall and spot the ground
        const double u = fract(t + i / 4.0), x = (i - 1.5) * 0.36 + (o.n(i, 1) - 0.5) * 0.1, top = 0.5, gy = -0.8;
        if (u < 0.3) {
            const double k = u / 0.3;
            p.disc(x, top - 0.05 * k, 0.035 + 0.035 * k, 0.035 + 0.06 * k, o.A[3]);
        } else if (u < 0.6) {
            const double k = (u - 0.3) / 0.3, y = lerp(top - 0.1, gy, k * k);
            p.tri(x - 0.045, y, x + 0.045, y, x, y + 0.16, o.A[3]);
            p.disc(x, y, 0.05, o.A[3]);
            p.dot(x - 0.015, y + 0.015, o.A[5]);
        } else {
            const double k = (u - 0.6) / 0.4;
            p.disc(x, gy, 0.05 + 0.1 * easeOut(k), 0.025 + 0.02 * easeOut(k), o.A[2], 1 - smooth(0.5, 1, k));
            for (int j = -1; j <= 1; j += 2) p.dot(x + j * 0.15 * k, gy + 0.12 * std::sin(kPi * k), o.A[4], 1 - k);
        }
    }
}

// ---- Pickups ---------------------------------------------------------------------

void levelStars(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.82, 0.98, t);
    p.glow(0, 0, 1.0, o.A[1], a * 0.8);
    for (int i = 0; i < 3; ++i) {   // one, two, three: each lands with a bounce and a flash
        const double start = 0.08 + 0.2 * i, k = clamp01((t - start) / 0.18), x = (i - 1) * 0.6, y = i == 1 ? 0.12 : 0.0, big = i == 1 ? 0.34 : 0.27;
        p.ring(x, y, big * 0.75, big * 0.75, 0.03, o.S[2], a * 0.8);   // the empty slot
        if (k <= 0) continue;
        const double r = big * easeOut(k) * (1 + 0.35 * std::sin(kPi * k) * (1 - k) * 2);
        starShape(p, x, y, r, 0.6 * (1 - easeOut(k)), k < 1 ? kWhite : o.A[4], k < 1 ? kWhite : o.A[5], o.A[2], a);
        if (k >= 1) p.dot(x - r * 0.2, y + r * 0.25, kWhite, a);
        const double u = (t - start - 0.14) / 0.3;
        if (u > 0 && u < 1) shell(p, o, u, x, y, 8, 40 + i * 9, 0.3, 0.5, o.A, 0.3, 0.1, 0, kTau, true);
    }
}

void chestBurst(Painter& p, double t, const Ctx& o) {
    const double gy = -0.75, a = 1 - smooth(0.75, 0.98, t);
    p.glow(0, gy + 0.2, 0.9, o.A[1], 1.2 * (1 - smooth(0.1, 0.8, t)));
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {   // coins and gems fountain up and rain down
        const double ang = lerp(kPi * 0.3, kPi * 0.7, (i + o.n(i, 1)) / n), spd = 2.6 + 1.2 * o.n(i, 2), x = std::cos(ang) * spd * t * 0.7, y = gy + std::sin(ang) * spd * t - 3.0 * t * t;
        if (y < gy - 0.1) continue;
        if (i % 4 == 3) {   // a gem
            p.tri(x - 0.06, y, x + 0.06, y, x, y - 0.09, o.B[3], a);
            p.tri(x - 0.06, y, x + 0.06, y, x, y + 0.05, o.B[5], a);
        } else {
            const double w = std::abs(std::cos(kTau * (t * 3 + o.n(i, 3))));
            p.disc(x, y, std::max(0.02, 0.07 * w), 0.07, o.A[2], a);
            p.disc(x, y, std::max(0.012, 0.045 * w), 0.05, o.A[4], a);
        }
    }
    for (int i = 0; i < 7; ++i) {
        const double ang = kPi * (0.2 + 0.6 * i / 6.0), len = (i % 2 ? 0.7 : 1.0) * std::sin(kPi * clamp01(t * 1.4)), w = 0.05;
        const double ex = std::cos(ang) * len, ey = gy + std::sin(ang) * len, nx = -std::sin(ang) * w, ny = std::cos(ang) * w;
        p.tri(0, gy, ex + nx, ey + ny, ex - nx, ey - ny, o.A[5], 0.5 * a);
    }
    const int m = o.count(10);
    for (int i = 0; i < m; ++i) {
        const double u = clamp01(t * 1.5 - o.n(i, 4) * 0.4);
        if (u > 0 && u < 1 && ((o.frame + i) & 1)) p.plus((o.n(i, 5) - 0.5) * 1.5, gy + 0.2 + 1.3 * o.n(i, 6) * easeOut(u), kWhite, o.A[5], 1 - u);
    }
}

void keyShine(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 13> key = {"..####..", ".######.", "###..###", "##....##", "###..###", ".######.", "..####..", "...##...", "...##...", "...####.", "...##...", "...####.", "...##..."};
    const double bob = 0.05 * std::sin(kTau * t), band = lerp(-1.6, 1.6, clamp01(t / 0.6));
    const int s = glyphScale(o) * (o.size >= 48 ? 2 : 1), h = 13 * s, w = 8 * s;
    p.glow(0, bob, 0.85, o.A[1], 0.7);
    glyph(p, p.unit() * s, bob - p.unit() * s, key, o.A[1], 1, s);
    glyph(p, 0, bob, key, o.A[4], 1, s);
    const int X0 = p.px(0) - w / 2, Y0 = p.py(bob) - h / 2;
    for (int r = 0; r < 13; ++r)
        for (int k = 0; k < 8; ++k) {
            if (key[static_cast<std::size_t>(r)][k] != '#') continue;
            for (int yy = 0; yy < s; ++yy)
                for (int xx = 0; xx < s; ++xx) {
                    const int X = X0 + k * s + xx, Y = Y0 + r * s + yy;
                    const double d = p.ux(X) + p.uy(Y) * 0.6 - band;
                    if (t < 0.6 && std::abs(d) < 0.12) p.put(X, Y, kWhite);   // the sheen
                    else if (k < 3 && xx == 0) p.put(X, Y, o.A[5]);           // a lit left edge
                }
        }
    const double sp = std::sin(kPi * clamp01((t - 0.6) / 0.3));
    if (t > 0.6 && t < 0.9) p.plus(-0.2, bob + 0.55, kWhite, o.A[5], 1, std::max(1, static_cast<int>(std::lround(4 * sp * o.size / 48.0))));
}

// ---- Emotes ----------------------------------------------------------------------

void loveHearts(Painter& p, double t, const Ctx& o) {
    const int n = 6;
    for (int i = 0; i < n; ++i) {   // hearts floating up, growing a little, then fading
        const double u = fract(t + static_cast<double>(i) / n), x = (o.n(i, 1) - 0.5) * 1.3 + 0.1 * std::sin(kTau * (u * 1.5 + o.n(i, 2))), y = -0.8 + 1.6 * u;
        const double s = (0.1 + 0.08 * o.n(i, 3)) * (0.6 + 0.6 * u), a = smooth(0, 0.1, u) * (1 - smooth(0.65, 1, u));
        heartShape(p, x, y, s, i % 2 ? o.A[3] : o.B[3], i % 2 ? o.A[4] : o.B[4], i % 2 ? o.A[1] : o.B[1], a);
    }
}

void angrySteam(Painter& p, double t, const Ctx& o) {
    for (int side = -1; side <= 1; side += 2)
        for (int k = 0; k < 2; ++k) {   // a puff snorted up and out to each side, then another
            const double u = fract(t + k * 0.5 + (side > 0 ? 0.12 : 0.0)), x = side * (0.22 + 0.4 * easeOut(u)), y = -0.1 + 0.55 * easeOut(u);
            const double r = 0.07 + 0.11 * u, a = 1 - smooth(0.45, 1, u);
            std::vector<Lump> lumps{{x, y, r}, {x + side * r * 0.9, y + r * 0.5, r * 0.75}, {x - side * r * 0.5, y + r * 0.8, r * 0.65}};
            cloud(p, lumps, o.A[3], o.A[5], kWhite, a);
            if (u < 0.35) p.streak(side * 0.12, -0.2, side * 0.2, -0.08, o.A, 0.6, 0.95, 0.5, 1);   // the snort itself
        }
}

void laugh(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 7> ha = {"#...#..###.", "#...#.#...#", "#...#.#...#", "#####.#####", "#...#.#...#", "#...#.#...#", "#...#.#...#"};
    for (int i = 0; i < 3; ++i) {   // "HA" popping up in turn, each a little higher
        const double u = fract(t + i / 3.0), hop = 0.12 * std::sin(kPi * clamp01(u / 0.25)), x = (i - 1) * 0.5, y = -0.3 + i * 0.3 + hop + 0.1 * u;
        const double a = smooth(0, 0.06, u) * (1 - smooth(0.6, 0.95, u));
        glyph(p, x + p.unit(), y - p.unit(), ha, o.A[1], a, glyphScale(o));
        glyph(p, x, y, ha, u < 0.2 ? kWhite : o.A[4], a, glyphScale(o));
    }
}

// ---- Sci-fi ----------------------------------------------------------------------

void tracers(Painter& p, double t, const Ctx& o) {
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {   // rounds flying right, each a bright dash with a fading tail
        const double u = fract(t * (2 + i % 2) + o.n(i, 1)), y = (o.n(i, 2) - 0.5) * 1.5, head = -1.2 + 2.6 * u;
        p.streak(head - 0.5, y, head - 0.14, y, o.A, 0.1, 0.6, 0, 0.9);
        p.line(head - 0.14, y, head, y, o.A[5]);
        p.line(head - 0.1, y - p.unit(), head - 0.02, y - p.unit(), o.A[4]);
        p.dot(head, y, kWhite);
    }
    p.glow(-0.95, 0, 0.3, o.A[2], (o.frame & 1) ? 1.2 : 0.5);   // the muzzle, off to the left
}

void swarm(Painter& p, double t, const Ctx& o) {
    const double cx = 0.2 * std::sin(kTau * t), cy = 0.15 * std::sin(kTau * 2 * t);
    p.glow(cx, cy, 0.7, o.A[1], 0.6);
    const int n = o.count(40);
    for (int i = 0; i < n; ++i) {   // motes orbiting a wandering centre, each on its own tilted ring
        const double ang = kTau * (t * (1 + i % 3) * (i % 2 ? 1 : -1) + o.n(i, 1)), rad = 0.15 + 0.5 * o.n(i, 2), tilt = o.n(i, 3) * kPi;
        const double ex = std::cos(ang) * rad, ey = std::sin(ang) * rad * 0.4;
        const double x = cx + ex * std::cos(tilt) - ey * std::sin(tilt), y = cy + ex * std::sin(tilt) + ey * std::cos(tilt);
        p.dot(x, y, std::sin(ang) < 0 ? (i % 5 == 0 ? kWhite : o.A[5]) : o.A[2]);
    }
}

void circuit(Painter& p, double t, const Ctx& o) {
    // Fixed traces on a board; pulses of light run along them.
    struct Trace {
        double x0, y0, x1, y1, x2, y2;
    };
    const Trace traces[] = {{-0.9, 0.6, -0.2, 0.6, -0.2, 0.1},  {0.9, 0.7, 0.4, 0.7, 0.4, 0.1},   {-0.9, -0.2, -0.5, -0.2, -0.5, -0.7},
                            {0.9, -0.5, 0.2, -0.5, 0.2, -0.1},  {-0.3, -0.9, -0.3, -0.4, 0.0, -0.4}, {0.6, -0.9, 0.6, -0.2, 0.9, -0.2},
                            {-0.9, 0.2, -0.6, 0.2, -0.6, 0.85}, {0.1, 0.9, 0.1, 0.4, 0.4, 0.4}};
    int i = 0;
    for (const Trace& tr : traces) {
        p.line(tr.x0, tr.y0, tr.x1, tr.y1, o.A[1]);
        p.line(tr.x1, tr.y1, tr.x2, tr.y2, o.A[1]);
        p.disc(tr.x2, tr.y2, 0.04, o.A[2]);
        const double l1 = std::hypot(tr.x1 - tr.x0, tr.y1 - tr.y0), l2 = std::hypot(tr.x2 - tr.x1, tr.y2 - tr.y1), u = fract(t * (1 + i % 2) + o.n(i, 1));
        for (int k = 0; k < 6; ++k) {   // the pulse and its tail
            const double s = (u - k * 0.03) * (l1 + l2);
            if (s < 0) continue;
            const double x = s < l1 ? lerp(tr.x0, tr.x1, s / l1) : lerp(tr.x1, tr.x2, std::min(1.0, (s - l1) / l2));
            const double y = s < l1 ? lerp(tr.y0, tr.y1, s / l1) : lerp(tr.y1, tr.y2, std::min(1.0, (s - l1) / l2));
            p.dot(x, y, k == 0 ? kWhite : at(o.A, 0.9 - 0.12 * k));
        }
        if (u > 0.9) p.plus(tr.x2, tr.y2, kWhite, o.A[5]);
        ++i;
    }
    p.each(-0.2, -0.15, 0.25, 0.3, [&](int X, int Y, double u, double v) {   // a chip in the middle
        if (u >= -0.2 && u <= 0.25 && v >= -0.15 && v <= 0.3) p.put(X, Y, (u < -0.14 || v > 0.24) ? o.S[3] : o.S[1]);
    });
    p.dot(-0.1, 0.2, (o.frame / 4) % 2 ? o.A[5] : o.A[2]);
}

void loadingBar(Painter& p, double t, const Ctx& o) {
    const double x0 = -0.8, x1 = 0.8, h = 0.14, fill = t < 0.7 ? easeOut(t / 0.7) : 1.0, drain = 1 - smooth(0.85, 0.99, t);
    p.each(x0 - 0.05, -h - 0.05, x1 + 0.05, h + 0.05, [&](int X, int Y, double u, double v) {
        const bool frame = std::abs(v) > h || u < x0 || u > x1;
        if (std::abs(v) > h + 0.05 || u < x0 - 0.05 || u > x1 + 0.05) return;
        if (frame) return p.put(X, Y, o.A[4]);
        const double edge = lerp(x0, x1, fill);
        p.put(X, Y, o.A[0]);
        if (u > edge) return;
        const double stripe = fract((u + v * 0.8) * 3 - t * 4);   // stripes sliding along the filled part
        p.put(X, Y, v > h * 0.4 ? o.A[5] : stripe < 0.5 ? o.A[3] : o.A[2], drain);   // the fill dissolves before the loop starts over
    });
    if (t < 0.7) p.plus(lerp(x0, x1, fill), 0, kWhite, o.A[5], 1, 2);
    else if (t < 0.88) {   // full: a flash
        const double u = (t - 0.7) / 0.18;
        p.ring(0, 0, 0.9 + 0.1 * u, h + 0.12 + 0.2 * u, 0.03, kWhite, 1 - u);
    }
}
