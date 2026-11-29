// Third set of effects. Included by PixelFx.cpp inside its unnamed namespace,
// after PixelFxSet2.inc (it uses glyph, blade and starShape from there).

// A glyph that pops up with a bounce, holds, and fades.
template <std::size_t N> void popGlyph(Painter& p, double t, const Ctx& o, const std::array<const char*, N>& rows, Rgba8 fill, Rgba8 shade, bool shake) {
    const double grow = clamp01(t / 0.2), a = 1 - smooth(0.75, 0.97, t);
    const double y = -0.25 + 0.4 * easeOut(grow) + 0.12 * std::sin(kPi * grow) * (1 - grow) * 2, dx = shake && t > 0.25 && t < 0.6 ? 0.04 * std::sin(t * 90) : 0.0;
    const int s = glyphScale(o) * 2;
    p.glow(dx, y, 0.6, o.A[1], a);
    glyph(p, dx + p.unit() * s * 0.5, y - p.unit() * s * 0.5, rows, shade, a, s);
    glyph(p, dx, y, rows, fill, a, s);
}

// A crescent swept from angle a0 to a1 (either way round, up to a full
// turn) about (cx, cy): bright on the cutting edge, fading at the tail.
void arcSweep(Painter& p, double t, const Ctx& o, double a0, double a1, double cx, double cy, double outer, double thick) {
    const double total = std::abs(a1 - a0), dir = a1 >= a0 ? 1.0 : -1.0;
    const double head = easeOut(t * 2.6), tail = smooth(0.3, 0.95, t), fade = 1 - smooth(0.6, 0.95, t);
    p.each(-1, -1, 1, 1, [&](int X, int Y, double u, double v) {
        const double d = std::hypot(u - cx, v - cy);
        if (d > outer || d < outer - thick) return;
        double delta = std::fmod(dir * (std::atan2(v - cy, u - cx) - a0), kTau);
        if (delta < 0) delta += kTau;
        if (delta > total) return;
        const double s = delta / total;
        if (s < tail || s > head) return;
        const double f = (s - tail) / std::max(1e-6, head - tail), th = thick * std::sin(kPi * std::pow(f, 0.75)), inner = outer - th;
        if (d < inner) return;
        const double k = (d - inner) / std::max(1e-6, th);
        p.put(X, Y, k > 0.62 ? kWhite : at(o.A, 0.3 + 0.9 * k), fade * (k > 0.35 ? 1.0 : 0.3 + 1.6 * k) * (0.45 + 0.75 * f));
    });
}

// ---- Explosions ----------------------------------------------------------------

void implosion(Painter& p, double t, const Ctx& o) {
    const double hit = 0.68;
    if (t < hit) {
        const double u = t / hit, r = 0.95 * (1 - u * u);
        p.glow(0, 0, 0.3 + 0.5 * u, o.A[1], 0.4 + 0.9 * u);
        p.ring(0, 0, r, r, 0.03 + 0.05 * u, o.A[3], 0.5 + 0.5 * u);
        p.ring(0, 0, r * 0.7, r * 0.7, 0.02, o.A[2], 0.6 * u);
        const int n = o.count(30);
        for (int i = 0; i < n; ++i) {   // everything is dragged to the middle
            const double v = fract(u * 2 + o.n(i, 1)), ang = o.n(i, 2) * kTau, r1 = 0.95 * (1 - v) * (1 - v) + 0.03, r0 = 0.95 * (1 - std::max(0.0, v - 0.15)) * (1 - std::max(0.0, v - 0.15)) + 0.03;
            p.streak(std::cos(ang) * r0, std::sin(ang) * r0, std::cos(ang) * r1, std::sin(ang) * r1, o.A, 0.3, 0.95, 0.2, 1);
        }
        p.disc(0, 0, 0.04 + 0.08 * u, kWhite);
        return;
    }
    const double u = (t - hit) / (1 - hit);
    p.glow(0, 0, 0.9, o.A[2], 1.4 * (1 - u));
    if (u < 0.25) p.disc(0, 0, 0.12 + 2.2 * u, kWhite);
    p.ring(0, 0, 0.95 * easeOut(u), 0.95 * easeOut(u), 0.1 * (1 - u) + 0.02, u < 0.3 ? kWhite : o.A[4], 1 - smooth(0.3, 0.95, u));
    shell(p, o, u, 0, 0, o.count(18), 30, 0.5, 1.0, o.A, 0.1, 0.14, 0, kTau, true);
}

void sonicBoom(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 4; ++i) {
        const double u = clamp01((t - i * 0.1) / 0.65);
        if (u <= 0 || u >= 1) continue;
        const double x = -0.8 + 1.6 * easeOut(u), ry = 0.15 + 0.75 * easeOut(u), rx = ry * 0.28, a = 1 - smooth(0.4, 1, u);
        p.each(x, -ry, x + rx, ry, [&](int X, int Y, double uu, double v) {   // the leading half of a ring
            const double d = std::hypot((uu - x) / rx, v / ry);
            if (uu >= x && d <= 1 && d > 1 - 0.14 / ry) p.put(X, Y, i == 0 ? kWhite : o.A[4], a);
        });
    }
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double y = (o.n(i, 1) - 0.5) * 1.2, x = -0.9 + 1.5 * easeOut(t) * (0.5 + 0.5 * o.n(i, 2));
        p.streak(x - 0.3 * (1 - t), y, x, y, o.A, 0.3, 0.9, 0, 1 - smooth(0.4, 0.9, t));
    }
}

void fuseSpark(Painter& p, double t, const Ctx& o) {
    const Ramp& rope = *rampByName("dust");
    auto fuse = [](double s, double& x, double& y) {
        x = lerp(-0.85, 0.4, s);
        y = -0.35 + 0.5 * s + 0.12 * std::sin(s * 7);
    };
    double lx = 0, ly = 0;
    for (int k = 0; k <= 24; ++k) {
        double x, y;
        fuse(k / 24.0, x, y);
        if (k > 0) {
            p.line(lx, ly, x, y, rope[2]);
            p.line(lx, ly - p.unit(), x, y - p.unit(), k % 3 ? rope[1] : rope[3]);
        }
        lx = x;
        ly = y;
    }
    p.glow(lx, ly, 0.5, o.A[1], 1.1);
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {   // sparks spit from the burning end
        const double u = fract(t * 2 + o.n(i, 1)), ang = o.n(i, 2) * kTau, d = 0.08 + 0.5 * u * (0.4 + 0.6 * o.n(i, 3));
        const double x = lx + std::cos(ang) * d, y = ly + std::sin(ang) * d - 0.3 * u * u;
        p.streak(lx + std::cos(ang) * d * 0.7, ly + std::sin(ang) * d * 0.7 - 0.3 * u * u, x, y, o.A, 0.5, 1.0 - 0.5 * u, 0.3, 1 - smooth(0.5, 1, u));
    }
    const int arm = std::max(1, static_cast<int>(std::lround(((o.frame & 1) ? 3 : 2) * o.size / 48.0)));
    p.plus(lx, ly, kWhite, o.A[5], 1, arm);
    for (int i = 0; i < 4; ++i) {
        const double u = fract(t + i / 4.0);
        p.dot(lx - 0.05 + 0.08 * std::sin(u * 7 + i), ly + 0.1 + 0.6 * u, o.S[3], 1 - u);
    }
}

void smokeRing(Painter& p, double t, const Ctx& o) {
    const double y = -0.55 + 1.05 * easeOut(t), rx = 0.18 + 0.55 * easeOut(t), ry = rx * 0.36, a = 1 - smooth(0.45, 0.97, t);
    for (int pass = 0; pass < 3; ++pass)
        for (int i = 0; i < 16; ++i) {
            const double ang = kTau * i / 16 + 0.6 * t, r = (0.085 + 0.035 * o.n(i, 1)) * (0.75 + 0.9 * t);
            const double x = std::cos(ang) * rx, yy = y + std::sin(ang) * ry;
            if (pass == 0) p.disc(x, yy, r, o.A[1], a);
            else if (pass == 1) p.disc(x - r * 0.12, yy + r * 0.14, r * 0.7, o.A[3], a);
            else if (t < 0.6) p.disc(x - r * 0.22, yy + r * 0.26, r * 0.38, o.A[4], a);
        }
}

// ---- Fire ----------------------------------------------------------------------

void torch(Painter& p, double t, const Ctx& o) {
    const Ramp& wood = *rampByName("dust");
    p.glow(0, 0.2, 0.95, o.A[1], 0.8 + 0.15 * std::sin(kTau * t * 2));
    p.each(-0.09, -0.95, 0.09, -0.2, [&](int X, int Y, double u, double v) {   // the handle
        if (std::abs(u) <= 0.085 && v <= -0.2 && v >= -0.95) p.put(X, Y, u < -0.02 ? wood[3] : wood[1]);
    });
    p.tri(-0.24, -0.08, 0.24, -0.08, 0, -0.34, o.S[1]);   // the cup
    p.each(-0.24, -0.12, 0.24, -0.04, [&](int X, int Y, double u, double v) {
        if (std::abs(u) <= 0.24 && v >= -0.12 && v <= -0.04) p.put(X, Y, u < 0 ? o.S[3] : o.S[2]);
    });
    flameBody(p, t, o, o.count(34), -0.08, 0.5, 1.05);
    risingSparks(p, t, o, o.count(5), 40, 0.4, 1.0, 0.7, o.A);
}

void fireTrail(Painter& p, double t, const Ctx& o) {
    const double gy = -0.72;
    p.glow(0, gy + 0.1, 1.0, o.A[1], 0.9);
    const int n = o.count(22);
    for (int pass = 0; pass < 3; ++pass)
        for (int i = 0; i < n; ++i) {
            const double x = lerp(-0.95, 0.95, (i + 0.5 * o.n(i, 1)) / n), wave = 0.5 + 0.5 * std::sin(kTau * (t * (1 + i % 2) + o.n(i, 2)));
            const double h = (0.35 + 0.5 * o.n(i, 3)) * (0.55 + 0.45 * wave), w = 0.1, lean = 0.08 * std::sin(kTau * (t + o.n(i, 4)));
            const double k = pass == 0 ? 1.0 : pass == 1 ? 0.66 : 0.36;
            p.tri(x - w * k, gy, x + w * k, gy, x + lean, gy + h * k, pass == 0 ? o.A[2] : pass == 1 ? o.A[4] : o.A[5]);
            p.disc(x, gy + 0.02, w * k, 0.06 * k, pass == 0 ? o.A[2] : pass == 1 ? o.A[4] : kWhite);
        }
    risingSparks(p, t, o, o.count(8), 50, gy + 0.3, 0.6, 1.9, o.A);
}

void fireTornado(Painter& p, double t, const Ctx& o) {
    struct Knot {
        double x, y, r, depth, s;
    };
    std::vector<Knot> knots;
    for (int arm = 0; arm < 3; ++arm)
        for (int k = 0; k < 34; ++k) {
            const double s = k / 33.0, ang = kTau * (2.2 * s - t * 2 + arm / 3.0), rad = 0.1 + 0.42 * std::pow(s, 1.3);
            knots.push_back({std::cos(ang) * rad + 0.06 * std::sin(kTau * (s - t)), -0.85 + 1.75 * s, 0.06 + 0.07 * s, std::sin(ang), s});
        }
    std::sort(knots.begin(), knots.end(), [](const Knot& a, const Knot& b) { return a.depth > b.depth; });   // the far side first
    p.glow(0, -0.2, 1.0, o.A[1], 0.9);
    for (const Knot& q : knots) {
        const bool front = q.depth < 0;
        p.disc(q.x, q.y, q.r, front ? o.A[2] : o.A[1]);
        p.disc(q.x, q.y, q.r * 0.65, front ? o.A[4] : o.A[2]);
        if (front && q.s < 0.6) p.disc(q.x, q.y, q.r * 0.3, o.A[5]);
    }
    p.ring(0, -0.86, 0.45, 0.1, 0.04, o.A[3]);
    risingSparks(p, t, o, o.count(10), 60, -0.5, 1.0, 1.6, o.A);
}

void emberBurst(Painter& p, double t, const Ctx& o) {
    p.glow(0, -0.2, 0.8, o.A[1], 1.2 * (1 - smooth(0, 0.6, t)));
    shell(p, o, t, 0, -0.3, o.count(30), 10, 0.3, 1.0, o.A, -0.45, 0.1, 0, kTau, true);   // embers float up, not down
    if (t < 0.15) p.disc(0, -0.3, 0.22 * (1 - t / 0.15), kWhite);
}

// ---- Magic ---------------------------------------------------------------------

void manaOrb(Painter& p, double t, const Ctx& o) {
    const double r = 0.52, pulse = 0.5 + 0.5 * std::sin(kTau * t), turn = kTau * t;
    p.glow(0, 0, 0.98, o.A[1], 0.8 + 0.25 * pulse);
    p.disc(0, 0, r + 0.04, o.A[0]);
    p.disc(0, 0, r, o.A[1]);
    for (int i = 0; i < 2; ++i) {   // two currents chasing each other inside
        const double a = turn + i * kPi;
        for (int k = 0; k < 9; ++k) {
            const double b = a - k * 0.22, rad = r * (0.5 - 0.02 * k);
            p.disc(std::cos(b) * rad, std::sin(b) * rad * 0.85, 0.13 * (1 - k / 11.0), k < 2 ? o.A[5] : k < 5 ? o.A[3] : o.A[2]);
        }
    }
    p.disc(0, 0, 0.1 + 0.02 * pulse, o.A[5]);
    p.disc(0, 0, 0.05, kWhite);
    p.ring(0, 0, r + 0.04, r + 0.04, 0.035, o.A[4]);
    p.disc(-r * 0.45, r * 0.5, 0.09, 0.06, kWhite);
    for (int i = 0; i < 2; ++i) {
        const double a = -turn + i * kPi;
        p.plus(std::cos(a) * (r + 0.25), std::sin(a) * (r + 0.25) * 0.5, kWhite, o.A[5]);
    }
}

void enchantSpiral(Painter& p, double t, const Ctx& o) {
    const int n = 9;
    for (int pass = 0; pass < 2; ++pass)
        for (int strand = 0; strand < 2; ++strand)
            for (int i = 0; i < n; ++i) {
                const double s = fract(static_cast<double>(i) / n + t), ang = kTau * 1.5 * s + strand * kPi;
                const bool front = std::sin(ang) < 0;
                if (front != (pass == 1)) continue;   // the far side first
                const double x = std::cos(ang) * 0.5 * (1 - 0.3 * s), y = -0.85 + 1.7 * s, a = smooth(0, 0.08, s) * (1 - smooth(0.8, 1, s));
                if (!front) p.dot(x, y, o.A[2], a);
                else if (i % 3 == 0) p.plus(x, y, kWhite, o.A[5], a, 2);
                else p.plus(x, y, kWhite, o.A[4], a);
            }
}

void spiritWisps(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 3; ++i) {
        auto pos = [&](double tt, double& x, double& y) {
            x = 0.6 * std::sin(kTau * (tt + i / 3.0)) + 0.15 * std::sin(kTau * (2 * tt + o.n(i, 1)));
            y = 0.45 * std::sin(kTau * (2 * tt + i * 0.21)) + 0.2 * std::cos(kTau * (tt + o.n(i, 2)));
        };
        for (int k = 14; k >= 0; --k) {   // a tail that thins behind it
            double x, y;
            pos(t - k * 0.012, x, y);
            p.disc(x, y, 0.09 * (1 - k / 16.0), k < 2 ? o.A[5] : k < 6 ? o.A[3] : o.A[2], 1 - k / 16.0);
        }
        double x, y;
        pos(t, x, y);
        p.glow(x, y, 0.3, o.A[1], 1.0);
        p.disc(x, y, 0.06, kWhite);
        p.dot(x + 0.03, y + 0.02, o.S[0]);   // an eye
    }
}

void hexShield(Painter& p, double t, const Ctx& o) {
    const double r = 0.85, cell = 0.3;
    p.glow(0, 0, 1.0, o.A[1], 0.5);
    p.each(-r, -r, r, r, [&](int X, int Y, double u, double v) {
        const double d = std::hypot(u, v);
        if (d > r) return;
        // Distance to the nearest edge of a honeycomb.
        const double qx = u / cell, qy = v / cell, rx = 1.0, ry = 1.7320508;
        auto wrap = [](double a, double m) { return a - m * std::floor(a / m); };
        const double ax = wrap(qx, rx) - rx / 2, ay = wrap(qy, ry) - ry / 2, bx = wrap(qx - rx / 2, rx) - rx / 2, by = wrap(qy - ry / 2, ry) - ry / 2;
        const bool useA = ax * ax + ay * ay < bx * bx + by * by;
        const double gx = std::abs(useA ? ax : bx), gy = std::abs(useA ? ay : by), edge = 0.5 - std::max(gx, gx * 0.5 + gy * 0.8660254);
        const double wave = 0.5 + 0.5 * std::sin(kTau * (d * 1.6 - t * 2));   // light rolling out from the middle
        if (edge < 0.07) p.put(X, Y, wave > 0.75 ? kWhite : wave > 0.4 ? o.A[4] : o.A[3]);
        else p.put(X, Y, o.A[2], 0.1 + 0.3 * wave * d);
    });
    p.ring(0, 0, r, r, 0.04, o.A[4]);
}

void dispel(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.7, 0.97, t), r = 0.8 * (1 - easeOut(clamp01((t - 0.15) / 0.7)));
    p.glow(0, 0, 0.9, o.A[1], a);
    if (t < 0.15) {
        p.ring(0, 0, 0.8, 0.8, 0.07, kWhite);
        return;
    }
    const int n = 14;
    for (int i = 0; i < n; ++i) {   // the broken ring winds inwards
        const double ang = kTau * i / n + 3.5 * (0.8 - r), len = 0.32;
        const int steps = 6;
        for (int k = 0; k < steps; ++k) {
            const double b0 = ang - len * k / steps, b1 = ang - len * (k + 1) / steps;
            p.line(std::cos(b0) * r, std::sin(b0) * r, std::cos(b1) * r, std::sin(b1) * r, k < 2 ? kWhite : o.A[4], a * (1 - k / 7.0));
        }
    }
    const int m = o.count(14);
    for (int i = 0; i < m; ++i) {
        const double ang = o.n(i, 1) * kTau, d = r + 0.25 * o.n(i, 2);
        if (((o.frame + i) & 1) != 0) p.plus(std::cos(ang) * d, std::sin(ang) * d, kWhite, o.A[5], a);
    }
    if (r < 0.12 && t < 0.92) p.plus(0, 0, kWhite, kWhite, 1, static_cast<int>(std::lround(8 * (1 - smooth(0.8, 0.92, t)) * o.size / 64.0)));
}

void timeWarp(Painter& p, double t, const Ctx& o) {
    const double r = 0.72;
    p.glow(0, 0, 1.0, o.A[1], 0.7);
    p.disc(0, 0, r, o.A[0], 0.5);
    p.ring(0, 0, r, r, 0.05, o.A[4]);
    p.ring(0, 0, r, r, 0.02, o.A[5]);
    for (int i = 0; i < 12; ++i) {
        const double ang = kTau * i / 12, d0 = r * (i % 3 ? 0.84 : 0.74);
        p.line(std::cos(ang) * d0, std::sin(ang) * d0, std::cos(ang) * r * 0.93, std::sin(ang) * r * 0.93, i % 3 ? o.A[3] : kWhite);
    }
    const double hour = kPi / 2 + kTau * t, minute = kPi / 2 + kTau * t * 4;   // the hands run backwards
    for (int k = 4; k >= 1; --k) p.line(0, 0, std::cos(minute - k * 0.18) * r * 0.78, std::sin(minute - k * 0.18) * r * 0.78, o.A[2], 0.8 - k * 0.15);
    p.line(0, 0, std::cos(minute) * r * 0.78, std::sin(minute) * r * 0.78, kWhite);
    p.line(0, 0, std::cos(hour) * r * 0.5, std::sin(hour) * r * 0.5, o.A[5]);
    p.line(p.unit(), 0, std::cos(hour) * r * 0.5 + p.unit(), std::sin(hour) * r * 0.5, o.A[5]);
    p.disc(0, 0, 0.05, kWhite);
    for (int i = 0; i < 16; ++i) {   // an outer ring of marks turning the other way
        const double ang = kTau * (i - t * 2) / 16;
        p.dot(std::cos(ang) * (r + 0.14), std::sin(ang) * (r + 0.14), i % 2 ? o.A[3] : o.A[5]);
    }
}

// ---- Ice -----------------------------------------------------------------------

void icicleFall(Painter& p, double t, const Ctx& o) {
    const double gy = -0.8;
    for (int i = 0; i < 5; ++i) {
        const double x = (i - 2) * 0.36 + (o.n(i, 1) - 0.5) * 0.12, start = 0.08 * i, land = start + 0.3, len = 0.42 + 0.14 * o.n(i, 2), w = 0.095;
        if (t < start) continue;
        if (t < land) {
            const double k = (t - start) / (land - start), y = lerp(1.1, gy, k * k);
            p.tri(x - w, y + len, x + w, y + len, x, y, o.A[3]);
            p.tri(x - w, y + len, x - w * 0.1, y + len, x, y, o.A[5]);
            p.line(x - w, y + len, x, y, kWhite);
        } else {   // it breaks where it lands
            const double u = (t - land) / 0.3;
            if (u >= 1) continue;
            shell(p, o, u, x, gy, 7, 20 + i * 9, 0.15, 0.4, o.A, 1.2, 0.1, kPi * 0.15, kPi * 0.85, false);
            if (u < 0.3) p.plus(x, gy, kWhite, o.A[5], 1, 2);
            p.ring(x, gy, 0.2 * easeOut(u), 0.05 * easeOut(u), 0.02, o.A[4], 1 - u);
        }
    }
}

void frozenGround(Painter& p, double t, const Ctx& o) {
    const double cy = -0.3, grow = easeOut(t * 1.6), a = 1 - smooth(0.72, 0.98, t);
    p.glow(0, cy, 0.95, o.A[1], a * 0.8);
    p.each(-1, cy - 0.45, 1, cy + 0.45, [&](int X, int Y, double u, double v) {
        const double dx = u / 0.92, dy = (v - cy) / 0.36, d = std::hypot(dx, dy), ang = std::atan2(dy, dx);
        // A sheet with a ragged, frozen edge.
        const double edge = grow * (0.82 + 0.18 * std::sin(ang * 7 + o.seed) * std::sin(ang * 3 + 1));
        if (d > edge) return;
        const double streak = fract((u - v * 1.5) * 4);   // glints running across the ice
        p.put(X, Y, d > edge - 0.07 ? kWhite : streak < 0.08 ? o.A[5] : streak < 0.35 ? o.A[4] : o.A[3], a);
    });
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {
        const double ang = o.n(i, 1) * kTau, d = grow * o.n(i, 2) * 0.8;
        if (((o.frame / 2 + i) & 1) != 0) p.plus(std::cos(ang) * d * 0.92, cy + std::sin(ang) * d * 0.36, kWhite, o.A[5], a);
    }
}

// Banks of mist: each a few overlapping patches, thick in the middle.
void mistBanks(Painter& p, double t, const Ctx& o, int count, double y0, double y1) {
    for (int i = 0; i < count; ++i) {
        const double x = fract(o.n(i, 1) + t * (i % 2 ? 1 : 2)) * 3.6 - 1.8, y = lerp(y0, y1, (i + 0.5) / count) + 0.04 * std::sin(kTau * (t + o.n(i, 2)));
        for (int k = 0; k < 4; ++k) {
            const double cx = x + (k - 1.5) * 0.24 + (o.n(i * 4 + k, 3) - 0.5) * 0.1, cy = y + (o.n(i * 4 + k, 4) - 0.5) * 0.1;
            const double rx = 0.26 + 0.14 * o.n(i * 4 + k, 5), ry = 0.1 + 0.07 * o.n(i * 4 + k, 6);
            p.each(cx - rx, cy - ry, cx + rx, cy + ry, [&](int X, int Y, double u, double v) {
                const double dx = (u - cx) / rx, dy = (v - cy) / ry, d = dx * dx + dy * dy;
                if (d < 1) p.put(X, Y, d < 0.3 ? o.A[4] : o.A[2], 0.6 * (1 - d));
            });
        }
    }
}
void fogDrift(Painter& p, double t, const Ctx& o) { mistBanks(p, t, o, 6, -0.8, 0.8); }
void coldMist(Painter& p, double t, const Ctx& o) {
    mistBanks(p, t, o, 4, -0.9, -0.35);
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double s = std::sin(kPi * fract(t + o.n(i, 7)));
        if (s > 0.6) p.plus(o.n(i, 8) * 1.8 - 0.9, -0.85 + 0.6 * o.n(i, 9), kWhite, o.A[5]);
        else if (s > 0.3) p.dot(o.n(i, 8) * 1.8 - 0.9, -0.85 + 0.6 * o.n(i, 9), kWhite);
    }
}

// ---- Lightning -------------------------------------------------------------------

void teslaCoil(Painter& p, double t, const Ctx& o) {
    const int roll = o.frame / 2;
    const double top = 0.2, pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.glow(0, top, 0.95, o.A[1], 1.0 + 0.2 * pulse);
    for (int i = 0; i < 5; ++i) {   // arcs leaping off the ball
        const int id = i * 11 + roll * 7;
        if (o.n(id, 1) < 0.25) continue;
        const double ang = lerp(-0.2, kPi + 0.2, o.n(id, 2)), far = 0.45 + 0.4 * o.n(id, 3);
        bolt(p, o, 0, top, std::cos(ang) * far, top + std::sin(ang) * far * 0.9, id, 0.13, o.A[2], (o.frame & 1) ? kWhite : o.A[4]);
        p.dot(std::cos(ang) * far, top + std::sin(ang) * far * 0.9, kWhite);
    }
    p.each(-0.2, -0.95, 0.2, top - 0.1, [&](int X, int Y, double u, double v) {   // the coil
        const double half = v < -0.8 ? 0.2 : 0.08;
        if (std::abs(u) > half || v > top - 0.1) return;
        p.put(X, Y, v < -0.8 ? (u < 0 ? o.S[3] : o.S[1]) : (Y & 1) ? o.S[4] : o.S[2]);
    });
    p.disc(0, top, 0.15, o.S[4]);
    p.disc(-0.03, top + 0.03, 0.1, o.S[5]);
    p.disc(-0.05, top + 0.05, 0.04, kWhite);
}

void thunderBall(Painter& p, double t, const Ctx& o) {
    const int roll = o.frame / 2;
    const double hx = 0.4, pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.glow(hx, 0, 0.6, o.A[1], 1.1);
    for (int i = 0; i < 5; ++i) {   // arcs streaming behind it
        const int id = i * 13 + roll * 5;
        const double y = (o.n(id, 1) - 0.5) * 0.9, len = 0.6 + 0.6 * o.n(id, 2);
        bolt(p, o, hx, 0, hx - len, y, id, 0.12, o.A[2], i % 2 ? o.A[4] : kWhite, 1 - 0.12 * i);
    }
    const double r = 0.2 + 0.02 * pulse;
    p.disc(hx, 0, r, o.A[3]);
    p.disc(hx, 0, r * 0.72, o.A[5]);
    p.disc(hx, 0, r * 0.42, kWhite);
    for (int i = 0; i < 3; ++i) {
        const double ang = (i + o.n(i * 3 + roll, 3)) / 3.0 * kTau;
        bolt(p, o, hx, 0, hx + std::cos(ang) * 0.34, std::sin(ang) * 0.34, 40 + i + roll, 0.06, o.A[3], kWhite);
    }
}

// ---- Water -----------------------------------------------------------------------

void waveCrash(Painter& p, double t, const Ctx& o) {
    const double gy = -0.72, c = -1.3 + 2.1 * t, height = 0.95 * std::sin(kPi * clamp01(t * 1.15)) * (t < 0.7 ? 1.0 : 1 - smooth(0.7, 1, t) * 0.6);
    const double a = 1 - smooth(0.82, 0.98, t);
    p.each(-1, gy, 1, gy + 1.2, [&](int X, int Y, double u, double v) {
        if (v < gy) return;
        const double back = (c - u) / 1.5;   // 0 at the face, 1 far behind
        if (back < -0.12 || back > 1) return;
        // A steep face that leans over, and a long back.
        const double top = gy + height * (back < 0 ? 1 + back / 0.12 : std::pow(1 - back, 2.2)) + 0.02 * std::sin(u * 18 + t * 30);
        if (v > top) return;
        const double depth = (top - v) / std::max(0.05, height);
        p.put(X, Y, depth < 0.08 ? kWhite : depth < 0.25 ? o.A[5] : depth < 0.55 ? o.A[3] : o.A[2], a);
    });
    std::vector<Lump> foam;
    for (int i = 0; i < 6; ++i)
        foam.push_back({c + 0.04 - i * 0.07 + 0.03 * std::sin(i + t * 20), gy + height * (1 - i * 0.07) + 0.02, (0.07 + 0.04 * o.n(i + o.frame, 1)) * clamp01(height * 2)});
    for (const Lump& l : foam) p.disc(l.x, l.y, l.r, o.A[5], a);
    for (const Lump& l : foam) p.disc(l.x, l.y + l.r * 0.2, l.r * 0.65, kWhite, a);
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {   // spray off the crest
        const double u = fract(t * 3 + o.n(i, 2));
        p.dot(c + 0.1 + 0.35 * u * o.n(i, 3), gy + height + 0.3 * u - 1.1 * u * u, u < 0.5 ? kWhite : o.A[5], a * (1 - u));
    }
}

void waterJet(Painter& p, double t, const Ctx& o) {
    const double x1 = 0.55, w = 0.1;
    p.each(-1, -w, x1, w, [&](int X, int Y, double u, double v) {
        if (u > x1 || std::abs(v) > w * (1 + 0.15 * std::sin(u * 14 - t * kTau * 2))) return;
        const double phase = fract(-u * 1.3 + t * 2 + o.n(Y, 1) * 3), edge = std::abs(v) / w;
        p.put(X, Y, edge > 0.8 ? o.A[2] : phase < 0.14 ? kWhite : phase < 0.45 ? o.A[5] : o.A[4]);
    });
    std::vector<Lump> foam;   // where it strikes
    for (int i = 0; i < 7; ++i) {
        const double ang = kTau * (i + 0.5 * o.n(i + o.frame / 2, 2)) / 7;
        foam.push_back({x1 + 0.03 + std::cos(ang) * 0.08, std::sin(ang) * 0.22, 0.09 + 0.05 * o.n(i + o.frame / 2, 3)});
    }
    for (const Lump& l : foam) p.disc(l.x, l.y, l.r, o.A[4]);
    for (const Lump& l : foam) p.disc(l.x - 0.02, l.y, l.r * 0.65, kWhite);
    const int n = o.count(18);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t * 2 + o.n(i, 4)), ang = (o.n(i, 5) - 0.5) * 2.6 + kPi, d = 0.15 + 0.7 * u;
        p.dot(x1 + std::cos(ang) * d * 0.6 + 0.1, std::sin(ang) * d - 0.5 * u * u, u < 0.4 ? kWhite : o.A[5], 1 - u);
    }
}

void whirlpool(Painter& p, double t, const Ctx& o) {
    const double cy = -0.1, rx = 0.92, ry = 0.5;
    p.glow(0, cy, 1.0, o.A[0], 0.6);
    p.each(-rx, cy - ry, rx, cy + ry, [&](int X, int Y, double u, double v) {
        const double dx = u / rx, dy = (v - cy) / ry, d = std::hypot(dx, dy);
        if (d > 1) return;
        if (d < 0.1) return p.put(X, Y, o.A[0]);
        // Two arms winding into the middle, turning.
        const double band = fract(std::atan2(dy, dx) / kTau * 2 + std::log(d) * 0.9 + t);
        p.put(X, Y, band < 0.1 ? kWhite : band < 0.3 ? o.A[5] : band < 0.55 ? o.A[3] : d < 0.3 ? o.A[1] : o.A[2]);
    });
    p.ring(0, cy, rx, ry, 0.035, o.A[4]);
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {   // foam carried round
        const double u = fract(t + o.n(i, 1)), ang = o.n(i, 2) * kTau - kTau * u, d = 0.95 * (1 - u * 0.8);
        p.dot(std::cos(ang) * d * rx, cy + std::sin(ang) * d * ry, kWhite, 1 - u);
    }
}

// ---- Weather and nature ----------------------------------------------------------

void cloudsDrift(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 3; ++i) {
        const double x = fract(o.n(i, 1) + t + i / 3.0) * 3.4 - 1.7, y = 0.5 - i * 0.5, s = 0.8 + 0.4 * o.n(i, 2);
        std::vector<Lump> lumps;
        for (int k = 0; k < 5; ++k) lumps.push_back({x + (k - 2) * 0.17 * s, y + 0.1 * s * std::sin(k * 1.9 + i), (0.15 + 0.07 * o.n(i * 5 + k, 3)) * s});
        cloud(p, lumps, o.A[2], o.A[4], kWhite);
        p.each(x - 0.6 * s, y - 0.3 * s, x + 0.6 * s, y - 0.1 * s, [&](int X, int Y, double, double v) {   // a flat underside
            if (v < y - 0.13 * s && p.pass(X, Y, 1)) p.put(X, Y, Rgba8{0, 0, 0, 0});
        });
    }
}

void tornado(Painter& p, double t, const Ctx& o) {
    const double gy = -0.85, top = 0.92;
    p.each(-1, gy, 1, top, [&](int X, int Y, double u, double v) {
        if (v < gy || v > top) return;
        const double s = (v - gy) / (top - gy), half = 0.05 + 0.6 * std::pow(s, 1.7), cx = 0.16 * std::sin(kTau * (s * 1.1 - t)) * (1 - s * 0.6);
        const double d = (u - cx) / half;
        if (std::abs(d) > 1) return;
        // Bands winding round the funnel: lighter towards the lit left.
        const double band = fract(std::asin(std::clamp(d, -1.0, 1.0)) / kPi + s * 3 - t * 2);
        p.put(X, Y, std::abs(d) > 0.88 ? o.A[1] : band < 0.2 ? o.A[5] : band < 0.5 ? (d < 0 ? o.A[4] : o.A[3]) : (d < 0 ? o.A[3] : o.A[2]));
    });
    const int n = o.count(12);
    for (int i = 0; i < n; ++i) {   // debris whirling round the foot
        const double ang = kTau * (t * (1 + i % 2) + o.n(i, 1)), rad = 0.2 + 0.4 * o.n(i, 2), y = gy + 0.05 + 0.5 * o.n(i, 3);
        if (std::sin(ang) < 0.3) p.disc(std::cos(ang) * rad, y, 0.025, i % 2 ? o.A[1] : o.A[4]);
    }
    std::vector<Lump> dust;
    for (int i = 0; i < 5; ++i) dust.push_back({(i - 2) * 0.17, gy + 0.03, 0.08 + 0.05 * o.n(i + o.frame / 2, 4)});
    cloud(p, dust, o.A[2], o.A[3], o.A[4], 1, false);
}

void butterflies(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 4; ++i) {
        const double x = (o.n(i, 1) - 0.5) * 1.2 + 0.25 * std::sin(kTau * (t + o.n(i, 2))), y = (o.n(i, 3) - 0.5) * 1.2 + 0.15 * std::sin(kTau * (2 * t + o.n(i, 4)));
        const int flap = (o.frame + i) % 4;   // open, half, closed, half
        const double w = flap == 0 ? 0.16 : flap == 2 ? 0.03 : 0.1, h = 0.14;
        const Ramp& r = i % 2 ? o.B : o.A;
        for (int side = -1; side <= 1; side += 2) {
            p.tri(x, y, x + side * w, y + h, x + side * w * 0.9, y - h * 0.2, r[3]);
            p.tri(x, y, x + side * w * 0.8, y - h * 0.7, x + side * w * 0.9, y - h * 0.1, r[2]);
            if (flap != 2) p.dot(x + side * w * 0.6, y + h * 0.4, r[5]);
        }
        p.line(x, y - h * 0.5, x, y + h * 0.5, o.S[0]);
    }
}

void rainbow(Painter& p, double t, const Ctx& o) {
    const Rgba8 bands[6] = {(*rampByName("blood"))[3], (*rampByName("autumn"))[3], (*rampByName("gold"))[4], (*rampByName("heal"))[3], (*rampByName("water"))[3], (*rampByName("magic"))[3]};
    const double cy = -0.75, outer = 1.0, thick = 0.36;
    p.each(-1, cy, 1, 1, [&](int X, int Y, double u, double v) {
        if (v < cy) return;
        const double d = std::hypot(u, v - cy);
        if (d > outer || d < outer - thick) return;
        const int band = std::min(5, static_cast<int>((outer - d) / thick * 6));
        const double rise = (v - cy) / 0.5;   // it thins out towards the ground
        const double shimmer = 0.5 + 0.5 * std::sin(kTau * (std::atan2(v - cy, u) / kPi * 2 - t));
        p.put(X, Y, bands[band], std::min(1.0, 0.25 + rise) * (0.8 + 0.2 * shimmer));
    });
    for (int side = -1; side <= 1; side += 2) {
        std::vector<Lump> lumps;
        for (int k = 0; k < 4; ++k) lumps.push_back({side * (0.82 - 0.03 * k) + (k - 1.5) * 0.14, cy + 0.06 + 0.05 * std::sin(k * 2.0) + 0.015 * std::sin(kTau * (t + k * 0.2)), 0.15});
        cloud(p, lumps, o.A[3], o.A[5], kWhite);
    }
    for (int i = 0; i < 5; ++i) {
        const double ang = kPi * (0.15 + 0.7 * o.n(i, 1)), d = outer - thick * o.n(i, 2), s = std::sin(kPi * fract(t + o.n(i, 3)));
        if (s > 0.7) p.plus(std::cos(ang) * d, cy + std::sin(ang) * d, kWhite, kWhite);
    }
}

void fallingAsh(Painter& p, double t, const Ctx& o) {
    const Ramp& hot = *rampByName("fire");
    const int n = o.count(30);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), x = o.n(i, 2) * 2.2 - 1.1 + 0.12 * std::sin(kTau * (u * 2 + o.n(i, 3))), y = 1.08 - 2.16 * u;
        const int X = p.px(x), Y = p.py(y);
        if (o.n(i, 4) > 0.88) {   // a few flakes still glow
            p.put(X, Y, hot[4]);
            continue;
        }
        const Rgba8 c = o.n(i, 4) > 0.45 ? o.A[4] : o.A[2];
        p.put(X, Y, c);
        if (((o.frame / 2 + i) & 1) != 0) p.put(X + 1, Y, c);   // a flake turning as it falls
        else if (o.n(i, 5) > 0.5) p.put(X, Y + 1, c);
    }
}

// ---- Combat ----------------------------------------------------------------------

void risingSlash(Painter& p, double t, const Ctx& o) {
    arcSweep(p, t, o, -kPi * 0.42, kPi * 0.62, -0.2, -0.1, 0.92, 0.34);
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {
        const double ang = lerp(-kPi * 0.42, kPi * 0.62, o.n(i, 1)), d = 0.92 + 0.2 * t * o.n(i, 2);
        if (o.n(i, 1) < easeOut(t * 2.6)) p.dot(-0.2 + std::cos(ang) * d, -0.1 + std::sin(ang) * d + 0.2 * t, o.A[5], (1 - smooth(0.5, 0.95, t)) * (((o.frame + i) & 1) ? 1.0 : 0.5));
    }
}

void spinSlash(Painter& p, double t, const Ctx& o) {
    arcSweep(p, t, o, kPi * 0.5, kPi * 0.5 - kTau * 0.97, 0, 0, 0.9, 0.26);
    if (t > 0.35) {
        const double u = (t - 0.35) / 0.65;
        p.ring(0, 0, 0.9 + 0.08 * u, 0.9 + 0.08 * u, 0.02, o.A[4], 1 - smooth(0.1, 0.8, u));
        shell(p, o, u, 0, 0, o.count(12), 30, 0.95, 1.2, o.A, 0.1, 0.05, 0, kTau, false);
    }
}

void clawMarks(Painter& p, double t, const Ctx& o) {
    const double fade = 1 - smooth(0.6, 0.95, t);
    for (int i = 0; i < 3; ++i) {
        const double u = clamp01((t - 0.06 * i) / 0.25), off = (i - 1) * 0.36;
        if (u <= 0) continue;
        blade(p, 0.55 + off, 0.85, -0.3 + off, -0.85, 0.11, 0, easeOut(u), i == 1 ? kWhite : o.A[5], o.A[3], fade);
    }
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {   // drops shaken loose
        const double u = clamp01((t - 0.25) / 0.75), k = o.n(i, 1), x = lerp(0.55, -0.3, k) + (i % 3 - 1) * 0.36;
        if (u > 0) p.dot(x + (o.n(i, 2) - 0.5) * 0.2, lerp(0.85, -0.85, k) - 0.5 * u * u * (0.5 + o.n(i, 3)), o.A[2], fade);
    }
}

void punchImpact(Painter& p, double t, const Ctx& o) {
    const double pop = clamp01(t / 0.2), s = easeOut(pop) * (1 + 0.2 * std::sin(kPi * pop) * (1 - pop) * 2), a = 1 - smooth(0.5, 0.95, t);
    p.glow(0, 0, 0.9, o.A[1], a);
    auto burst = [&](double scale, Rgba8 c) {   // a jagged star with long and short spikes
        const int spikes = 11;
        for (int i = 0; i < spikes; ++i) {
            const double ang = kTau * i / spikes + 0.2, w = kTau / spikes * 0.62, len = scale * (i % 2 ? 0.62 : 0.95) * (0.9 + 0.2 * o.n(i, 1));
            p.tri(std::cos(ang - w) * scale * 0.34, std::sin(ang - w) * scale * 0.34, std::cos(ang + w) * scale * 0.34, std::sin(ang + w) * scale * 0.34,
                  std::cos(ang) * len, std::sin(ang) * len, c, a);
        }
        p.disc(0, 0, scale * 0.36, c, a);
    };
    burst(s, o.A[2]);
    burst(s * 0.82, o.A[4]);
    burst(s * 0.5, kWhite);
    if (t > 0.2) shell(p, o, (t - 0.2) / 0.8, 0, 0, o.count(10), 20, 0.7, 1.15, o.A, 0.1, 0.08, 0, kTau, false);
}

void dashLines(Painter& p, double t, const Ctx& o) {
    const int n = 9;
    for (int i = 0; i < n; ++i) {
        const double y = lerp(-0.7, 0.7, (i + 0.5 * o.n(i, 1)) / (n - 1.0) * 0.98), start = o.n(i, 2) * 0.25, u = clamp01((t - start) / 0.6);
        if (u <= 0 || u >= 1) continue;
        const double len = (0.5 + 0.7 * o.n(i, 3)) * std::sin(kPi * u), head = 0.95 - 1.5 * u;
        for (int k = 0; k < (i % 3 == 0 ? 2 : 1); ++k) p.streak(head + len, y - k * p.unit(), head, y - k * p.unit(), o.A, 0.3, 1.0, 0.55, 1);
        p.dot(head, y, kWhite);
    }
}

void groundPound(Painter& p, double t, const Ctx& o) {
    const double gy = -0.55, a = 1 - smooth(0.7, 0.98, t);
    p.ring(0, gy, 1.0 * easeOut(t * 1.4), 0.28 * easeOut(t * 1.4), 0.07 * (1 - t) + 0.02, o.A[4], 1 - smooth(0.3, 0.85, t));
    const double up = std::sin(kPi * clamp01(t * 1.25));
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < 7; ++i) {   // slabs of rock thrown up in a ring, the far ones first
            const double ang = kTau * (i + 0.5) / 7;
            if ((std::sin(ang) > 0) != (pass == 0)) continue;
            const double x = std::cos(ang) * 0.55, y = gy + std::sin(ang) * 0.16, h = (0.35 + 0.3 * o.n(i, 1)) * up, w = 0.11;
            if (h < 0.03) continue;
            p.tri(x - w, y, x + w, y, x + std::cos(ang) * 0.12, y + h, o.A[1], a);
            p.tri(x - w, y, x - w * 0.1, y, x + std::cos(ang) * 0.12, y + h, o.A[3], a);
        }
    std::vector<Lump> dust;
    for (int i = 0; i < 8; ++i) {
        const double ang = kTau * i / 8, d = 0.2 + 0.5 * easeOut(t);
        dust.push_back({std::cos(ang) * d, gy + std::sin(ang) * d * 0.28 + 0.1 * t, (0.09 + 0.06 * o.n(i, 2)) * easeOut(t * 3) * (1 - 0.4 * t)});
    }
    cloud(p, dust, o.A[2], o.A[3], o.A[4], 1 - smooth(0.25, 0.85, t), false);
    shell(p, o, t * 1.2, 0, gy, o.count(12), 40, 0.5, 1.1, o.A, 1.0, 0.06, kPi * 0.1, kPi * 0.9, false);
    if (t < 0.1) p.disc(0, gy, 0.5 * (1 - t / 0.1) + 0.1, 0.14, kWhite);
}

// ---- Pickups ---------------------------------------------------------------------

void checkMark(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.75, 0.97, t), draw = clamp01((t - 0.1) / 0.3), pop = easeOut(clamp01(t / 0.15));
    p.glow(0, 0, 0.9, o.A[1], a);
    p.disc(0, 0, 0.72 * pop, o.A[1], a);
    p.disc(0, 0, 0.64 * pop, o.A[3], a);
    const double pts[3][2] = {{-0.36, 0.0}, {-0.1, -0.28}, {0.4, 0.3}};
    const int steps = 26;
    for (int k = 0; k <= steps; ++k) {   // the tick is drawn in one stroke
        const double s = static_cast<double>(k) / steps;
        if (s > draw) break;
        const double split = 0.36, x = s < split ? lerp(pts[0][0], pts[1][0], s / split) : lerp(pts[1][0], pts[2][0], (s - split) / (1 - split));
        const double y = s < split ? lerp(pts[0][1], pts[1][1], s / split) : lerp(pts[1][1], pts[2][1], (s - split) / (1 - split));
        p.disc(x, y, 0.085, kWhite, a);
    }
    if (t > 0.4) {
        const double u = (t - 0.4) / 0.6;
        p.ring(0, 0, 0.72 + 0.25 * easeOut(u), 0.72 + 0.25 * easeOut(u), 0.03, o.A[5], 1 - smooth(0.1, 0.7, u));
        shell(p, o, u, 0, 0, o.count(10), 20, 0.8, 1.1, o.A, 0.15, 0.05, 0, kTau, true);
    }
}

void plusOne(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 7> text = {"......##.", "..#..###.", "..#...##.", "#####.##.", "..#...##.", "..#...##.", ".....####"};
    const double grow = clamp01(t / 0.18), y = -0.4 + 0.25 * easeOut(grow) + 0.55 * smooth(0.25, 1, t), a = 1 - smooth(0.65, 0.97, t);
    const int s = glyphScale(o) * 2;
    p.glow(0, y, 0.5, o.A[1], a);
    glyph(p, 0, y, text, t < 0.2 ? kWhite : o.A[4], a, s);
    for (int i = 0; i < 6; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / 6, d = 0.55 + 0.15 * t;
        if (((o.frame + i) & 1) != 0) p.plus(std::cos(ang) * d, y + std::sin(ang) * d * 0.6, kWhite, o.A[5], a);
    }
}

void lootBeam(Painter& p, double t, const Ctx& o) {
    const double gy = -0.82, pulse = 0.5 + 0.5 * std::sin(kTau * t);
    p.glow(0, gy, 0.7, o.A[1], 0.9 + 0.2 * pulse);
    p.each(-0.2, gy, 0.2, 1, [&](int X, int Y, double u, double v) {
        if (v < gy) return;
        const double k = (v - gy) / (1 - gy), half = 0.11 * (1 - 0.45 * k) + 0.012 * pulse, d = std::abs(u) / half;
        if (d > 1) return;
        const double flow = fract(v * 1.5 - t * 2);
        p.put(X, Y, d < 0.35 ? kWhite : d < 0.7 ? (flow < 0.3 ? o.A[5] : o.A[4]) : o.A[2], 1.25 - 1.05 * k);   // it thins out with height
    });
    p.ring(0, gy, 0.5 + 0.04 * pulse, 0.12, 0.04, o.A[4]);
    p.disc(0, gy, 0.26, 0.07, kWhite);
    const int n = o.count(10);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1)), x = (o.n(i, 2) - 0.5) * 0.9 * (1 - 0.5 * u), y = gy + 1.6 * u;
        if (o.n(i, 3) > 0.5 && u < 0.6) p.plus(x, y, kWhite, o.A[5], 1 - smooth(0.4, 0.8, u));
        else p.dot(x, y, o.A[5], 1 - u);
    }
}

void shineSweep(Painter& p, double t, const Ctx& o) {
    const double c = lerp(-2.2, 2.2, clamp01(t / 0.6));   // one pass, then a rest
    if (t < 0.6)
        p.each(-0.9, -0.9, 0.9, 0.9, [&](int X, int Y, double u, double v) {
            if (std::abs(u) > 0.9 || std::abs(v) > 0.9) return;
            const double d = u + v * 0.6 - c;
            if (std::abs(d) < 0.13) p.put(X, Y, std::abs(d) < 0.06 ? kWhite : o.A[5], 1 - std::abs(d) / 0.2);
            else if (std::abs(d + 0.3) < 0.04) p.put(X, Y, o.A[4], 0.6);
        });
    const double corners[2][2] = {{0.6, 0.65}, {-0.65, -0.55}};
    for (int i = 0; i < 2; ++i) {   // a glint that never quite goes out
        const double s = std::sin(kPi * fract(t + 0.35 + i * 0.5));
        if (s > 0.8) {
            p.plus(corners[i][0], corners[i][1], kWhite, o.A[5], 1, std::max(2, static_cast<int>(std::lround(3 * o.size / 48.0))));
            p.plus(corners[i][0], corners[i][1], kWhite, kWhite);
        } else if (s > 0.4) p.plus(corners[i][0], corners[i][1], kWhite, o.A[4]);
        else p.dot(corners[i][0], corners[i][1], o.A[4]);
    }
}

// ---- Emotes ----------------------------------------------------------------------

void questionMark(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 11> mark = {".###.", "#####", "##.##", "...##", "..###", ".###.", ".##..", ".##..", ".....", ".##..", ".##.."};
    popGlyph(p, t, o, mark, o.A[4], o.A[1], false);
}

void ideaBulb(Painter& p, double t, const Ctx& o) {
    static constexpr std::array<const char*, 11> bulb = {"..###..", ".#####.", "#######", "#######", "#######", ".#####.", ".#####.", "..###..", "..#.#..", "..###..", "...#..."};
    popGlyph(p, t, o, bulb, t > 0.2 && t < 0.75 ? o.A[5] : o.A[3], o.A[1], false);
    if (t > 0.2 && t < 0.75) {   // it lights
        const double y = 0.2, k = std::sin(kPi * (t - 0.2) / 0.55);
        for (int i = 0; i < 7; ++i) {
            const double ang = kPi * (-0.1 + 1.2 * i / 6.0), d0 = 0.42, d1 = 0.42 + 0.2 * k;
            p.line(std::cos(ang) * d0, y + std::sin(ang) * d0, std::cos(ang) * d1, y + std::sin(ang) * d1, kWhite);
        }
    }
}

void angerMark(Painter& p, double t, const Ctx& o) {
    // The comic-book vein: four strokes bowing in towards a gap in the middle.
    const double beat = 0.5 + 0.5 * std::sin(kTau * t * 2), c = 0.6 + 0.05 * beat, r = c - 0.13 - 0.03 * beat;
    p.glow(0, 0, 0.8, o.A[1], 0.6 + 0.3 * beat);
    for (int pass = 0; pass < 2; ++pass)
        for (int qx = -1; qx <= 1; qx += 2)
            for (int qy = -1; qy <= 1; qy += 2) {
                // A quarter circle about the corner, its bulge facing the centre.
                const double a0 = std::atan2(-qy * 1.0, 0.0), a1 = std::atan2(0.0, -qx * 1.0);
                double span = a1 - a0;
                while (span > kPi) span -= kTau;
                while (span < -kPi) span += kTau;
                for (int k = 0; k <= 16; ++k) {
                    const double a = a0 + span * k / 16.0;
                    p.disc(qx * c + std::cos(a) * r, qy * c + std::sin(a) * r, pass ? 0.045 : 0.085, pass ? o.A[4] : o.A[2]);
                }
            }
}

void dizzySpiral(Painter& p, double t, const Ctx& o) {
    const double r = 0.62;
    p.each(-r, -r, r, r, [&](int X, int Y, double u, double v) {
        const double d = std::hypot(u, v);
        if (d > r) return;
        const double band = fract(std::atan2(v, u) / kTau + d * 2.4 - t);
        if (band < 0.28) p.put(X, Y, band < 0.1 ? o.A[5] : o.A[3]);
    });
    for (int i = 0; i < 2; ++i) {
        const double ang = -kTau * t + i * kPi;
        starShape(p, std::cos(ang) * 0.8, std::sin(ang) * 0.5 + 0.1, 0.13, ang, o.A[4], o.A[5], o.A[2]);
    }
}

void typingDots(Painter& p, double t, const Ctx& o) {
    p.disc(0, 0.1, 0.8, 0.5, o.A[1]);
    p.tri(-0.5, -0.2, -0.15, -0.3, -0.6, -0.72, o.A[1]);
    p.disc(0, 0.12, 0.72, 0.42, kWhite);
    p.tri(-0.45, -0.18, -0.2, -0.26, -0.54, -0.6, kWhite);
    for (int i = 0; i < 3; ++i) {   // the dots hop one after another
        const double k = fract(t - i * 0.18), hop = k < 0.35 ? 0.16 * std::sin(kPi * k / 0.35) : 0.0;
        p.disc((i - 1) * 0.36, 0.1 + hop, 0.1, hop > 0.08 ? o.A[1] : o.A[2]);
    }
}

// ---- Sci-fi ----------------------------------------------------------------------

void dataStream(Painter& p, double t, const Ctx& o) {
    const int cell = std::max(3, p.size() / 16), cols = p.size() / cell, rows = p.size() / cell;
    for (int c = 0; c < cols; ++c) {
        if (o.n(c, 1) < 0.25) continue;
        const double head = fract(t * (1 + static_cast<int>(o.n(c, 2) * 2)) + o.n(c, 3)) * (rows + 8);
        const int tail = 5 + static_cast<int>(o.n(c, 4) * 6);
        for (int r = 0; r < rows; ++r) {
            const double behind = head - r;
            if (behind < 0 || behind > tail) continue;
            const Rgba8 col = behind < 1 ? kWhite : at(o.A, 0.85 - 0.75 * behind / tail);
            const int shape = static_cast<int>(o.n(c * 97 + r, 5 + (o.frame / 3 + c) % 3) * 512);   // a changing 3x3 character
            for (int k = 0; k < 9; ++k)
                if ((shape >> k) & 1) p.put(c * cell + k % 3, r * cell + k / 3, col, 1 - behind / (tail + 2.0));
        }
    }
}

void plasmaShot(Painter& p, double t, const Ctx& o) {
    p.glow(0.45, 0, 0.55, o.A[1], 1.1);
    comet(p, t, o, 0.45, 0, 1.25, 0.15, o.count(28));
    const int n = o.count(12);
    for (int i = 0; i < n; ++i) {   // sparks shed above and below
        const double u = fract(t * 2 + o.n(i, 20)), side = i % 2 ? 1.0 : -1.0;
        const double x = 0.4 - 1.2 * u, y = side * (0.12 + 0.3 * u * o.n(i, 21));
        if (i % 3 == 0 && u < 0.5) p.plus(x, y, kWhite, o.A[5], 1 - u);
        else p.dot(x, y, at(o.A, 0.95 - 0.6 * u), 1 - u);
    }
}

void pixelDissolve(Painter& p, double t, const Ctx& o) {
    const double rx = 0.3, ry = 0.72;
    for (int Y = 0; Y < p.size(); ++Y)
        for (int X = 0; X < p.size(); ++X) {
            const double u = p.ux(X), v = p.uy(Y);
            if (u * u / (rx * rx) + v * v / (ry * ry) > 1) continue;
            // The top goes first; each pixel leaves at its own moment.
            const double leave = 0.08 + 0.5 * (1 - (v + ry) / (2 * ry)) + 0.15 * o.n(X * 131 + Y, 1), age = (t - leave) / 0.32;
            const Rgba8 c = (X + Y) & 1 ? o.A[3] : o.A[4];
            if (age <= 0) {
                p.put(X, Y, std::abs(u) > rx * std::sqrt(std::max(0.0, 1 - v * v / (ry * ry))) - 0.05 ? o.A[5] : c);
            } else if (age < 1) {
                p.dot(u + (o.n(X * 131 + Y, 2) - 0.5) * 0.5 * age, v + 0.9 * age * (0.5 + o.n(X * 131 + Y, 3)), age < 0.3 ? kWhite : o.A[5], 1 - age);
            }
        }
}

void reticle(Painter& p, double t, const Ctx& o) {
    const double pulse = 0.5 + 0.5 * std::sin(kTau * t * 2), r = 0.5;
    p.ring(0, 0, r, r, 0.035, o.A[4]);
    for (int i = 0; i < 4; ++i) {
        const double ang = kTau * i / 4;
        p.line(std::cos(ang) * (r + 0.06), std::sin(ang) * (r + 0.06), std::cos(ang) * (r + 0.26), std::sin(ang) * (r + 0.26), o.A[5]);
        p.line(std::cos(ang) * 0.1, std::sin(ang) * 0.1, std::cos(ang) * 0.24, std::sin(ang) * 0.24, o.A[3]);
    }
    const double turn = kTau / 4 * t, far = 0.78 + 0.06 * pulse;   // brackets closing in as they turn
    for (int i = 0; i < 4; ++i) {
        const double ang = turn + kTau * i / 4 + kPi / 4, span = 0.34;
        for (int k = -6; k <= 6; ++k) {
            const double b = ang + span * k / 6.0;
            p.disc(std::cos(b) * far, std::sin(b) * far, 0.03, std::abs(k) > 4 ? kWhite : o.A[4]);
        }
    }
    p.disc(0, 0, 0.04 + 0.03 * pulse, pulse > 0.5 ? kWhite : o.A[5]);
}

void spinner(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 8; ++i) {
        const double ang = kPi / 2 - kTau * i / 8, age = fract(i / 8.0 - t);   // 0 = the newest dot
        const double r = 0.13 * (1 - 0.55 * (1 - age) * 0 - 0.5 * age) + 0.03;
        p.disc(std::cos(ang) * 0.6, std::sin(ang) * 0.6, r, age < 0.13 ? kWhite : at(o.A, 0.9 - 0.8 * age));
    }
}

void powerCore(Painter& p, double t, const Ctx& o) {
    const double pulse = 0.5 + 0.5 * std::sin(kTau * t * 2), r = 0.3 + 0.03 * pulse;
    p.glow(0, 0, 1.0, o.A[1], 0.9 + 0.3 * pulse);
    for (int i = 0; i < 3; ++i) {   // pulses spreading out
        const double u = fract(t + i / 3.0), rr = r + 0.62 * u;
        p.ring(0, 0, rr, rr, 0.04 * (1 - u) + 0.015, at(o.A, 0.9 - 0.6 * u), 1 - smooth(0.3, 1, u));
    }
    auto hexagon = [&](double rad, Rgba8 c) {
        for (int i = 0; i < 6; ++i) {
            const double a0 = kTau * i / 6 + kPi / 6, a1 = a0 + kTau / 6;
            p.tri(0, 0, std::cos(a0) * rad, std::sin(a0) * rad, std::cos(a1) * rad, std::sin(a1) * rad, c);
        }
    };
    hexagon(r + 0.07, o.A[1]);
    hexagon(r, o.A[3]);
    hexagon(r * 0.68, o.A[5]);
    hexagon(r * 0.36, kWhite);
    for (int i = 0; i < 6; ++i) {
        const double ang = kTau * i / 6 + kPi / 6;
        p.line(std::cos(ang) * (r + 0.1), std::sin(ang) * (r + 0.1), std::cos(ang) * (r + 0.2 + 0.05 * pulse), std::sin(ang) * (r + 0.2 + 0.05 * pulse), o.A[4]);
    }
}
