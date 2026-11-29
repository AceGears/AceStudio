// Fourth set of effects. Included by PixelFx.cpp inside its unnamed namespace,
// after PixelFxSet3.inc.

// A heart of half-width `s` centred on (cx, cy).
void heartShape(Painter& p, double cx, double cy, double s, Rgba8 fill, Rgba8 light, Rgba8 rim, double a = 1, double splitGap = 0) {
    auto inside = [](double x, double y) {
        const double q = x * x + y * y - 1;
        return q * q * q - x * x * y * y * y <= 0;
    };
    p.each(cx - s * 1.4 - splitGap, cy - s * 1.4, cx + s * 1.4 + splitGap, cy + s * 1.4, [&](int X, int Y, double u, double v) {
        // With a gap, the two halves are drawn apart along a jagged line.
        double ux = u - cx;
        if (splitGap > 0) {
            const double jag = 0.06 * s * ((static_cast<int>(std::floor((v - cy) / (0.22 * s))) & 1) ? 1 : -1);
            if (std::abs(ux - jag) < splitGap) return;
            ux += ux > jag ? -splitGap : splitGap;
        }
        const double x = ux / s / 0.85, y = (v - cy) / s / 0.85 + 0.15;
        if (!inside(x, y)) return;
        const bool edge = !inside(x * 1.22, (y - 0.02) * 1.22 + 0.02);
        const bool shine = (x + 0.45) * (x + 0.45) + (y - 0.55) * (y - 0.55) < 0.05;
        p.put(X, Y, shine ? kWhite : edge ? rim : y > 0.35 && x < 0 ? light : fill, a);
    });
}

// ---- Explosions ----------------------------------------------------------------

void fireworksShow(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 4; ++i) {   // one shell after another, all round the loop
        const double u = fract(t + i / 4.0), x = (o.n(i, 1) - 0.5) * 1.2, y = 0.1 + 0.6 * o.n(i, 2);
        const Ramp& r = i % 2 ? o.B : o.A;
        if (u < 0.2) {
            const double k = u / 0.2, yy = lerp(-1.0, y, easeOut(k));
            p.streak(x, yy - 0.15, x, yy, r, 0.2, 0.9, 0.3, 1);
        } else {
            const double k = (u - 0.2) / 0.8;
            p.glow(x, y, 0.5, r[1], 1 - k);
            shell(p, o, k, x, y, o.count(22), 10 + i * 7, 0.25, 0.5, r, 0.25, 0.25, 0, kTau, true);
            if (k < 0.08) p.disc(x, y, 0.05 + 0.6 * k, kWhite);
        }
    }
}

void sparkShower(Painter& p, double t, const Ctx& o) {
    const double sx = 0, sy = 0.8;
    p.glow(sx, sy, 0.5, o.A[1], 1.1);
    const int n = o.count(40);
    for (int i = 0; i < n; ++i) {   // sparks pour down and bounce once
        const double u = fract(t * (1 + static_cast<int>(o.n(i, 1) * 2)) + o.n(i, 2)), vx = (o.n(i, 3) - 0.5) * 1.6, gy = -0.85;
        auto pos = [&](double v, double& x, double& y) {
            x = sx + vx * v;
            y = sy + 0.4 * v - 3.6 * v * v;
            if (y < gy) y = gy + (gy - y) * 0.3;   // the bounce
        };
        double x0, y0, x1, y1;
        pos(std::max(0.0, u - 0.05), x0, y0);
        pos(u, x1, y1);
        p.streak(x0, y0, x1, y1, o.A, 0.6 - 0.4 * u, 1.0 - 0.5 * u, 0.3, 1 - smooth(0.7, 1, u));
        if (u < 0.3) p.dot(x1, y1, kWhite);
    }
    p.plus(sx, sy, kWhite, o.A[5], 1, (o.frame & 1) ? 3 : 2);
}

void bubblePop(Painter& p, double t, const Ctx& o) {
    if (t < 0.45) {
        const double k = t / 0.45, r = 0.2 + 0.35 * easeOut(k), wob = 0.03 * std::sin(k * 20);
        p.disc(0, 0, r + wob, r - wob, o.A[1], 0.3);
        p.ring(0, 0, r + wob, r - wob, 0.035, o.A[4]);
        p.disc(-r * 0.4, r * 0.4, r * 0.18, r * 0.12, kWhite);
        p.dot(r * 0.4, -r * 0.45, o.A[5]);
        return;
    }
    const double u = (t - 0.45) / 0.55, r = 0.55 + 0.35 * easeOut(u), a = 1 - smooth(0.3, 0.95, u);
    for (int i = 0; i < 10; ++i) {
        const double ang = kTau * (i + 0.5) / 10;
        p.streak(std::cos(ang) * (r - 0.12), std::sin(ang) * (r - 0.12), std::cos(ang) * r, std::sin(ang) * r, o.A, 0.6, 1.0, a, a);
        p.dot(std::cos(ang + 0.3) * r * 0.8, std::sin(ang + 0.3) * r * 0.8 - 0.4 * u * u, kWhite, a);
    }
}

// ---- Fire ----------------------------------------------------------------------

void flamethrower(Painter& p, double t, const Ctx& o) {
    struct Blob {
        double x, y, r, u;
    };
    std::vector<Blob> blobs;
    const int n = o.count(46);
    for (int i = 0; i < n; ++i) {   // a cone of fire blown to the right, billowing as it goes
        const double u = fract(t * 2 + o.n(i, 1));
        blobs.push_back({-0.95 + 1.85 * u, (o.n(i, 2) - 0.5) * 0.85 * u + 0.05 * std::sin(kTau * (u * 2 + o.n(i, 3))) + 0.12 * u * u, 0.05 + 0.2 * u, u});
    }
    p.glow(0, 0, 1.0, o.A[1], 0.9);
    auto alpha = [](double u) { return 1 - smooth(0.6, 1, u); };
    for (const Blob& b : blobs) p.disc(b.x, b.y, b.r, at(o.A, 0.45 - 0.35 * b.u), alpha(b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.75) p.disc(b.x, b.y, b.r * 0.66, at(o.A, 0.75 - 0.4 * b.u), alpha(b.u));
    for (const Blob& b : blobs)
        if (b.u < 0.5) p.disc(b.x, b.y, b.r * 0.36, at(o.A, 1.0 - 0.4 * b.u));
    p.disc(-0.93, 0, 0.07, kWhite);
}

void fireOrbit(Painter& p, double t, const Ctx& o) {
    const double rx = 0.72, ry = 0.3;
    auto flameAt = [&](int i) {
        const double ang = kTau * (t + i / 5.0), x = std::cos(ang) * rx, y = std::sin(ang) * ry, s = std::sin(ang) > 0 ? 0.8 : 1.0;
        const double h = (0.26 + 0.06 * o.n(i + o.frame * 7, 1)) * s, w = 0.085 * s;
        for (int k = 6; k >= 1; --k) {
            const double b = ang - k * 0.1;
            p.dot(std::cos(b) * rx, std::sin(b) * ry, at(o.A, 0.6 - 0.07 * k), 1 - k / 7.0);
        }
        p.tri(x - w, y, x + w, y, x - 0.03, y + h, o.A[2]);
        p.disc(x, y, w, w * 0.8, o.A[2]);
        p.tri(x - w * 0.6, y, x + w * 0.6, y, x - 0.02, y + h * 0.65, o.A[4]);
        p.disc(x, y, w * 0.6, w * 0.5, o.A[4]);
        p.disc(x, y, w * 0.3, w * 0.25, kWhite);
    };
    p.glow(0, 0, 0.95, o.A[1], 0.7);
    for (int i = 0; i < 5; ++i)
        if (std::sin(kTau * (t + i / 5.0)) > 0) flameAt(i);
    for (int i = 0; i < 5; ++i)
        if (std::sin(kTau * (t + i / 5.0)) <= 0) flameAt(i);
}

void smolder(Painter& p, double t, const Ctx& o) {
    const double gy = -0.7;
    p.glow(0, gy, 0.6, o.A[1], 0.6 + 0.3 * std::sin(kTau * t));
    for (int i = 0; i < 7; ++i) {   // coals that pulse
        const double x = (i - 3) * 0.16 + (o.n(i, 1) - 0.5) * 0.08, heat = 0.5 + 0.5 * std::sin(kTau * (t + o.n(i, 2)));
        p.disc(x, gy - 0.02 * (i % 2), 0.1, 0.07, o.S[0]);
        p.disc(x, gy - 0.02 * (i % 2), 0.07, 0.045, at(o.A, 0.15 + 0.5 * heat));
        if (heat > 0.8) p.dot(x, gy - 0.02 * (i % 2), o.A[5]);
    }
    for (int w = 0; w < 2; ++w)   // thin threads of smoke
        for (int k = 0; k < 26; ++k) {
            const double s = k / 25.0, x = (w ? 0.2 : -0.15) + 0.16 * s * std::sin(kTau * (s * 1.3 - t + w * 0.4)), y = gy + 0.1 + 1.5 * s;
            p.dot(x, y, s < 0.5 ? o.S[3] : o.S[2], 0.9 * (1 - s));
            if (s > 0.4) p.dot(x + p.unit(), y, o.S[2], 0.5 * (1 - s));
        }
    risingSparks(p, t, o, o.count(4), 30, gy, 0.3, 0.9, o.A);
}

// ---- Magic ---------------------------------------------------------------------

void runePortal(Painter& p, double t, const Ctx& o) {
    const double r = 0.82, pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.glow(0, 0, 1.0, o.A[1], 0.7 + 0.3 * pulse);
    p.ring(0, 0, r, r, 0.04, at(o.A, 0.6 + 0.3 * pulse));
    p.ring(0, 0, r * 0.8, r * 0.8, 0.025, o.A[3]);
    p.ring(0, 0, r * 0.42, r * 0.42, 0.025, o.A[4]);
    for (int i = 0; i < 16; ++i) {   // marks between the outer rings, turning
        const double ang = kTau * (i + t) / 16;
        if (i % 2) p.line(std::cos(ang) * r * 0.83, std::sin(ang) * r * 0.83, std::cos(ang) * r * 0.96, std::sin(ang) * r * 0.96, o.A[5]);
        else p.dot(std::cos(ang) * r * 0.9, std::sin(ang) * r * 0.9, kWhite);
    }
    for (int sq = 0; sq < 2; ++sq)   // two squares turning against each other
        for (int i = 0; i < 4; ++i) {
            const double a0 = kTau * (i / 4.0 + sq / 8.0) + (sq ? -1 : 1) * kTau * t / 4, a1 = a0 + kTau / 4;
            p.line(std::cos(a0) * r * 0.78, std::sin(a0) * r * 0.78, std::cos(a1) * r * 0.78, std::sin(a1) * r * 0.78, sq ? o.A[3] : o.A[4]);
        }
    for (int i = 0; i < 6; ++i) {
        const double ang = -kTau * (t - i / 6.0);
        p.plus(std::cos(ang) * r * 0.42, std::sin(ang) * r * 0.42, kWhite, o.A[5]);
    }
    p.disc(0, 0, 0.08 + 0.03 * pulse, kWhite);
}

void arcaneMissiles(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 3; ++i) {   // three bolts winding round one line of flight
        const double ph = i / 3.0;
        for (int k = 12; k >= 0; --k) {
            const double u = k / 12.0, x = 0.55 - 1.3 * u, y = 0.32 * std::sin(kTau * (t * 2 + ph - u * 0.9)) * (1 - 0.3 * u);
            p.disc(x, y, 0.045 * (1 - u) + 0.008, k < 2 ? o.A[5] : k < 6 ? o.A[3] : o.A[2], 1 - u * 0.8);
        }
        const double y0 = 0.32 * std::sin(kTau * (t * 2 + ph));
        p.glow(0.55, y0, 0.22, o.A[1], 0.9);
        p.disc(0.56, y0, 0.05, o.A[5]);
        p.dot(0.57, y0, kWhite);
    }
}

void holyNova(Painter& p, double t, const Ctx& o) {
    const double r = 0.95 * easeOut(t), a = 1 - smooth(0.5, 0.98, t);
    p.glow(0, 0, 1.0, o.A[1], 1.3 * (1 - smooth(0, 0.7, t)));
    p.ring(0, 0, r, r, 0.14 * (1 - t) + 0.02, o.A[3], a * 0.8);
    p.ring(0, 0, r, r, 0.035, kWhite, a);
    if (t < 0.6) {   // a cross of light at the heart
        const double k = std::sin(kPi * t / 0.6), len = 0.75 * k, w = 0.07 * k + 0.01;
        blade(p, -len, 0, len, 0, w, 0, 1, kWhite, o.A[5]);
        blade(p, 0, -len * 1.25, 0, len * 1.25, w, 0, 1, kWhite, o.A[5]);
        p.disc(0, 0, 0.12 * k, kWhite);
    }
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / n, d = r * (0.5 + 0.4 * o.n(i, 2));
        if (((o.frame + i) & 1) != 0) p.plus(std::cos(ang) * d, std::sin(ang) * d + 0.2 * t, kWhite, o.A[5], a);
    }
}

void darkPulse(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.6, 0.98, t);
    p.glow(0, 0, 0.9, o.A[0], 1.2 * (1 - t));
    for (int k = 2; k >= 0; --k) {   // rings of shadow, one inside the other
        const double u = clamp01((t - 0.1 * k) / (1 - 0.1 * k)), r = 0.95 * easeOut(u);
        if (u <= 0) continue;
        p.ring(0, 0, r, r, 0.16 * (1 - u) + 0.03, k == 0 ? o.S[0] : o.A[0], a);
        p.ring(0, 0, r, r, 0.03, k == 0 ? o.A[4] : o.A[2], a);
    }
    if (t < 0.3) {
        p.disc(0, 0, 0.3 * (1 - t / 0.3), o.S[0]);
        p.ring(0, 0, 0.32 * (1 - t / 0.3), 0.32 * (1 - t / 0.3), 0.03, o.A[5]);
    }
    shell(p, o, t, 0, 0, o.count(14), 30, 0.5, 1.0, o.A, -0.1, 0.12, 0, kTau, false);
}

void soulDrain(Painter& p, double t, const Ctx& o) {
    p.glow(-0.75, 0, 0.4, o.A[0], 0.8);
    p.glow(0.75, 0, 0.45, o.A[1], 1.0);
    const int n = o.count(18);
    for (int i = 0; i < n; ++i) {   // motes pulled from the left figure to the right one, along sagging arcs
        const double u = fract(t * (1 + i % 2) + o.n(i, 1)), bow = (o.n(i, 2) - 0.5) * 0.9;
        auto pos = [&](double v, double& x, double& y) {
            x = lerp(-0.75, 0.75, v * v * (3 - 2 * v));
            y = bow * std::sin(kPi * v) + 0.05 * std::sin(kTau * (v * 3 + o.n(i, 3)));
        };
        double x0, y0, x1, y1;
        pos(std::max(0.0, u - 0.1), x0, y0);
        pos(u, x1, y1);
        p.streak(x0, y0, x1, y1, o.A, 0.2, 0.5 + 0.5 * u, 0, 1);
        p.disc(x1, y1, 0.035, u > 0.6 ? kWhite : o.A[5]);
    }
    p.ring(-0.75, 0, 0.14, 0.14, 0.03, o.A[2]);
    p.disc(0.75, 0, 0.12 + 0.02 * std::sin(kTau * t * 2), o.A[4]);
    p.disc(0.75, 0, 0.07, kWhite);
}

void barrierWall(Painter& p, double t, const Ctx& o) {
    const double w = 0.2, gy = -0.85, top = 0.85;
    p.glow(0, 0, 0.9, o.A[1], 0.6);
    p.each(-w, gy, w, top, [&](int X, int Y, double u, double v) {
        if (std::abs(u) > w || v < gy || v > top) return;
        const double edge = std::abs(u) / w, rise = fract(v * 1.2 - t), sheen = 1 - clamp01(std::abs(fract(v * 0.5 - t * 1.0 + u) - 0.5) / 0.12);
        if (edge > 0.82) p.put(X, Y, o.A[4]);
        else if (sheen > 0) p.put(X, Y, kWhite, sheen * 0.8);
        else p.put(X, Y, rise < 0.15 ? o.A[4] : o.A[2], rise < 0.15 ? 0.7 : 0.3);
    });
    p.disc(0, gy, w + 0.12, 0.06, o.A[5]);
    p.disc(0, top, w + 0.06, 0.04, o.A[4]);
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 1));
        p.dot((i % 2 ? 1 : -1) * (w + 0.06 + 0.12 * o.n(i, 2)), lerp(gy, top, u), kWhite, 1 - u);
    }
}

void polymorphPuff(Painter& p, double t, const Ctx& o) {
    std::vector<Lump> lumps;
    for (int i = 0; i < 9; ++i) {
        const double ang = kTau * (i + o.n(i, 1)) / 9, far = 0.45 * easeOut(t * 2) * (0.5 + 0.5 * o.n(i, 2));
        lumps.push_back({std::cos(ang) * far, std::sin(ang) * far * 0.9 + 0.1 * t, (0.2 + 0.1 * o.n(i, 3)) * easeOut(t * 3) * (1 - 0.4 * smooth(0.5, 1, t))});
    }
    lumps.push_back({0, 0.05, 0.3 * easeOut(t * 3) * (1 - 0.5 * smooth(0.4, 1, t))});
    cloud(p, lumps, o.A[2], o.A[4], kWhite, 1 - smooth(0.4, 0.97, t), t < 0.7);
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {   // stars thrown out of the puff
        const double ang = kTau * (i + 0.5) / n, d = 0.3 + 0.6 * easeOut(t);
        starShape(p, std::cos(ang) * d, std::sin(ang) * d, 0.09 * (1 - smooth(0.5, 1, t)) + 0.02, t * 5 + i, o.B[4], o.B[5], o.B[2], 1 - smooth(0.6, 0.95, t));
    }
}

void magicSeal(Painter& p, double t, const Ctx& o) {
    const double cy = -0.2, sq = 0.42, pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    auto on = [&](double ang, double rad, double& x, double& y) {
        x = std::cos(ang) * rad;
        y = cy + std::sin(ang) * rad * sq;
    };
    p.glow(0, cy, 0.95, o.A[1], 0.6 + 0.3 * pulse);
    p.ring(0, cy, 0.9, 0.9 * sq, 0.035, o.A[4]);
    for (int i = 0; i < 5; ++i) {   // a five-pointed star, turning
        double x0, y0, x1, y1;
        on(kTau * (i / 5.0 + t / 5) + kPi / 2, 0.86, x0, y0);
        on(kTau * ((i + 2) / 5.0 + t / 5) + kPi / 2, 0.86, x1, y1);
        p.line(x0, y0, x1, y1, o.A[5]);
        p.plus(x0, y0, kWhite, o.A[5]);
    }
    p.ring(0, cy, 0.33, 0.33 * sq, 0.03, o.A[3]);
    for (int i = 0; i < 5; ++i) {   // pillars of light on the points
        double x, y;
        on(kTau * (i / 5.0 + t / 5) + kPi / 2, 0.86, x, y);
        const double h = 0.35 + 0.25 * std::sin(kTau * (t * 2 + i / 5.0));
        p.streak(x, y, x, y + h, o.A, 0.9, 0.2, 1, 0);
    }
}

void crystalOrbit(Painter& p, double t, const Ctx& o) {
    const double rx = 0.7, ry = 0.28;
    auto shard = [&](int i) {
        const double ang = kTau * (t + i / 4.0), x = std::cos(ang) * rx, y = std::sin(ang) * ry + 0.06 * std::sin(kTau * (t * 2 + i * 0.3));
        const double s = std::sin(ang) > 0 ? 0.75 : 1.0, h = 0.24 * s, w = 0.085 * s;
        p.tri(x - w, y, x, y + h, x, y - h, std::sin(ang) > 0 ? o.A[3] : o.A[4]);
        p.tri(x + w, y, x, y + h, x, y - h, std::sin(ang) > 0 ? o.A[1] : o.A[2]);
        p.line(x - w, y, x, y + h, o.A[5]);
        if (((o.frame + i * 3) % 8) < 2) p.plus(x, y + h, kWhite, o.A[5]);
    };
    p.glow(0, 0, 0.9, o.A[1], 0.6);
    for (int i = 0; i < 4; ++i)
        if (std::sin(kTau * (t + i / 4.0)) > 0) shard(i);
    p.ring(0, 0, rx, ry, 0.02, o.A[2], 0.5);
    for (int i = 0; i < 4; ++i)
        if (std::sin(kTau * (t + i / 4.0)) <= 0) shard(i);
}

// ---- Ice -----------------------------------------------------------------------

void snowSwirl(Painter& p, double t, const Ctx& o) {
    const int n = o.count(36);
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < n; ++i) {   // flakes carried round and up
            const double u = fract(t + o.n(i, 1)), ang = kTau * (o.n(i, 2) + u * 1.5), rad = 0.25 + 0.45 * o.n(i, 3);
            const bool front = std::sin(ang) < 0;
            if (front != (pass == 1)) continue;
            const double x = std::cos(ang) * rad, y = -0.85 + 1.7 * u, a = smooth(0, 0.1, u) * (1 - smooth(0.8, 1, u));
            if (!front) p.dot(x, y, o.A[2], a);
            else if (o.n(i, 4) > 0.7) p.plus(x, y, kWhite, o.A[4], a);
            else p.dot(x, y, kWhite, a);
        }
    p.ring(0, -0.86, 0.6, 0.12, 0.03, o.A[3], 0.7);
}

void iceWall(Painter& p, double t, const Ctx& o) {
    const double gy = -0.8, up = easeOut(clamp01(t / 0.25)), a = 1 - smooth(0.75, 0.98, t);
    p.glow(0, gy + 0.4, 0.95, o.A[1], a * 0.8);
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < 7; ++i) {   // blocks of ice rising shoulder to shoulder
            if ((i % 2) != pass) continue;
            const double x = (i - 3) * 0.26, h = (0.9 + 0.5 * o.n(i, 1)) * up * (1 - 0.2 * std::abs(i - 3) / 3.0), w = 0.17;
            if (h < 0.03) continue;
            p.each(x - w, gy, x + w, gy + h, [&](int X, int Y, double u, double v) {
                const double k = (v - gy) / h, half = w * (k > 0.8 ? 1 - (k - 0.8) / 0.2 * 0.7 : 1.0);   // a cut top
                if (k < 0 || k > 1 || std::abs(u - x) > half) return;
                const double f = (u - x) / w, glint = fract((u - v * 0.7) * 3 + i * 0.3);
                p.put(X, Y, f < -0.55 ? o.A[5] : glint < 0.1 ? kWhite : f > 0.5 ? o.A[2] : o.A[3], a);
            });
        }
    const int n = o.count(10);
    for (int i = 0; i < n; ++i)
        if (((o.frame / 2 + i) & 1) != 0) p.plus((o.n(i, 2) - 0.5) * 1.7, gy + 1.3 * o.n(i, 3) * up, kWhite, o.A[5], a);
}

// ---- Lightning -------------------------------------------------------------------

void sparkRing(Painter& p, double t, const Ctx& o) {
    const int roll = o.frame / 2, nodes = 6;
    const double r = 0.72;
    p.glow(0, 0, 1.0, o.A[1], 0.9);
    for (int i = 0; i < nodes; ++i) {   // arcs jumping from node to node round a ring
        const double a0 = kTau * (i + t) / nodes, a1 = kTau * (i + 1 + t) / nodes;
        bolt(p, o, std::cos(a0) * r, std::sin(a0) * r, std::cos(a1) * r, std::sin(a1) * r, i * 5 + roll * 3, 0.1, o.A[2], (i + roll) % 2 ? kWhite : o.A[4]);
    }
    for (int i = 0; i < nodes; ++i) {
        const double a0 = kTau * (i + t) / nodes;
        p.disc(std::cos(a0) * r, std::sin(a0) * r, 0.07, o.A[4]);
        p.disc(std::cos(a0) * r, std::sin(a0) * r, 0.04, kWhite);
    }
}

void zap(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.5, 0.95, t);
    p.glow(0.8, 0, 0.5, o.A[2], 1.3 * (1 - smooth(0.2, 0.8, t)));
    if (t < 0.6 || (o.frame & 1) == 0) {
        const int v = o.frame / 2;
        bolt(p, o, -0.95, 0, 0.8, 0, v, 0.2, t < 0.4 ? o.A[3] : o.A[2], t < 0.4 ? kWhite : o.A[4], a, clamp01(t / 0.12));
        if (t > 0.12 && t < 0.5) bolt(p, o, -0.2, 0, 0.35, 0.45, 10 + v, 0.08, o.A[2], o.A[4], a);
    }
    if (t > 0.12) {
        const double u = (t - 0.12) / 0.88;
        shell(p, o, u, 0.8, 0, o.count(10), 40, 0.25, 0.6, o.A, 0.4, 0.1, kPi * 0.5, kPi * 1.5, false);
        if (u < 0.3) p.plus(0.8, 0, kWhite, o.A[5], 1, static_cast<int>(std::lround(7 * (1 - u / 0.3) * o.size / 64.0)));
    }
}

// ---- Water -----------------------------------------------------------------------

void waterOrb(Painter& p, double t, const Ctx& o) {
    const double wob = 0.03 * std::sin(kTau * t * 2), rx = 0.55 + wob, ry = 0.55 - wob;
    p.glow(0, 0, 0.95, o.A[1], 0.6);
    p.disc(0, 0, rx + 0.04, ry + 0.04, o.A[1]);
    p.disc(0, 0, rx, ry, o.A[2]);
    p.each(-rx, -ry, rx, ry, [&](int X, int Y, double u, double v) {   // light bending through it
        const double d = u * u / (rx * rx) + v * v / (ry * ry);
        if (d > 0.85) return;
        const double band = fract(v * 1.4 + 0.25 * std::sin(u * 5 + kTau * t) - t);
        if (band < 0.18) p.put(X, Y, o.A[4]);
        else if (band < 0.3) p.put(X, Y, o.A[3]);
    });
    p.disc(-rx * 0.4, ry * 0.45, rx * 0.2, ry * 0.13, kWhite);
    p.dot(rx * 0.45, -ry * 0.5, o.A[5]);
    for (int i = 0; i < 4; ++i) {   // drops shed and falling
        const double u = fract(t + i / 4.0);
        p.disc((i - 1.5) * 0.25, -ry - 0.05 - 0.6 * u * u, 0.035 * (1 - u * 0.5), o.A[4], 1 - smooth(0.6, 1, u));
    }
}

void steam(Painter& p, double t, const Ctx& o) {
    struct Puff {
        double x, y, r, u;
    };
    std::vector<Puff> puffs;
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + (i + o.n(i, 1)) / n);
        // Each puff keeps its own line and spreads from it: a plume, not a single thread.
        puffs.push_back({(o.n(i, 2) - 0.5) * (0.35 + 0.9 * u) + 0.05 * std::sin(kTau * (u + o.n(i, 3))), -0.85 + 1.7 * u, 0.07 + 0.15 * u, u});
    }
    auto alpha = [](double u) { return smooth(0, 0.08, u) * (1 - smooth(0.3, 0.95, u)) * 0.85; };   // steam thins fast
    for (const Puff& q : puffs) p.disc(q.x, q.y, q.r, o.A[3], alpha(q.u));
    for (const Puff& q : puffs) p.disc(q.x - q.r * 0.15, q.y + q.r * 0.15, q.r * 0.65, kWhite, alpha(q.u));
    p.disc(0, -0.88, 0.4, 0.05, o.A[4]);
}

// ---- Weather and nature ----------------------------------------------------------

void sunRays(Painter& p, double t, const Ctx& o) {
    const double r = 0.3, pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.glow(0, 0, 1.0, o.A[1], 0.9);
    for (int i = 0; i < 12; ++i) {   // long and short rays, turning slowly
        const double ang = kTau * (i + 2 * t) / 12, len = (i % 2 ? 0.62 : 0.86) + 0.05 * pulse, w = kTau / 12 * 0.28;
        p.tri(std::cos(ang - w) * (r + 0.06), std::sin(ang - w) * (r + 0.06), std::cos(ang + w) * (r + 0.06), std::sin(ang + w) * (r + 0.06), std::cos(ang) * len,
              std::sin(ang) * len, i % 2 ? o.A[3] : o.A[4]);
    }
    p.disc(0, 0, r + 0.03, o.A[2]);
    p.disc(0, 0, r, o.A[4]);
    p.disc(-0.04, 0.04, r * 0.72, o.A[5]);
    p.disc(-0.1, 0.1, r * 0.25, kWhite);
}

void windLeaves(Painter& p, double t, const Ctx& o) {
    const int n = o.count(14);
    for (int i = 0; i < n; ++i) {   // leaves tumbling along on a gust
        const double u = fract(t * (1 + i % 2) + o.n(i, 1)), y0 = (o.n(i, 2) - 0.5) * 1.6;
        const double x = -1.2 + 2.4 * u, y = y0 + 0.16 * std::sin(kTau * (u * 1.5 + o.n(i, 3))) - 0.2 * u;
        const double spin = kTau * (u * 3 + o.n(i, 4)), len = 0.06 + 0.03 * o.n(i, 5), hx = std::cos(spin) * len, hy = std::sin(spin) * len * 0.6;
        const double shade = 0.3 + 0.5 * o.n(i, 6);
        p.streak(x - hx, y - hy, x + hx, y + hy, o.A, shade, shade + 0.2);
        p.streak(x - hx * 0.6, y - hy * 0.6 - p.unit(), x + hx * 0.6, y + hy * 0.6 - p.unit(), o.A, shade - 0.15, shade);
    }
    for (int i = 0; i < 4; ++i) {   // the gust itself
        const double u = fract(t + i / 4.0), y = (o.n(i, 7) - 0.5) * 1.5, head = -1.2 + 2.6 * u;
        p.streak(head - 0.5, y, head, y + 0.03, o.S, 0.5, 0.95, 0, 0.7);
    }
}

void meteorShower(Painter& p, double t, const Ctx& o) {
    const int n = o.count(6);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + (i + 0.5 * o.n(i, 1)) / n), x0 = o.n(i, 2) * 2.2 - 0.4, len = 0.35 + 0.25 * o.n(i, 3);
        const double x = x0 - 1.5 * u, y = 1.15 - 2.3 * u, a = 1 - smooth(0.7, 1, u);
        p.streak(x + len, y + len * 1.5, x, y, o.A, 0.05, 0.95, 0, a);
        p.streak(x + len * 0.5 + p.unit(), y + len * 0.75, x + p.unit(), y, o.A, 0.3, 0.8, 0, a * 0.7);
        p.disc(x, y, 0.035, kWhite, a);
    }
    for (int i = 0; i < o.count(12); ++i) p.dot(o.n(i, 4) * 2 - 1, o.n(i, 5) * 2 - 1, o.S[4], 0.3 + 0.7 * std::sin(kPi * fract(t + o.n(i, 6))));
}

// ---- Combat ----------------------------------------------------------------------

void swordClash(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.55, 0.95, t), reach = easeOut(t * 4), back = 0.1 * std::sin(kPi * clamp01((t - 0.2) / 0.4));
    p.glow(0, 0, 0.7, o.B[2], 1.4 * (1 - smooth(0.1, 0.6, t)));
    blade(p, -0.9 - back, -0.75 - back, 0.25, 0.3, 0.07, 1 - reach, 1, o.A[5], o.A[3], a);   // two blades meeting
    blade(p, 0.9 + back, -0.75 - back, -0.25, 0.3, 0.07, 1 - reach, 1, kWhite, o.A[3], a);
    if (t > 0.15) {
        const double u = (t - 0.15) / 0.85;
        shell(p, o, u, 0, 0.12, o.count(16), 20, 0.4, 1.1, o.B, 0.5, 0.12, 0, kTau, true);
        if (u < 0.35) {
            const int arm = std::max(1, static_cast<int>(std::lround(10 * (1 - u / 0.35) * o.size / 64.0)));
            p.plus(0, 0.12, kWhite, o.B[5], 1, arm);
            p.disc(0, 0.12, 0.13 * (1 - u / 0.35), kWhite);
        }
    }
}

void bite(Painter& p, double t, const Ctx& o) {
    const double shut = t < 0.35 ? easeOut(t / 0.35) : 1.0, a = 1 - smooth(0.6, 0.95, t), gap = 0.75 * (1 - shut);
    const int teeth = 6;
    for (int jaw = -1; jaw <= 1; jaw += 2)
        for (int i = 0; i < teeth; ++i) {   // two rows of fangs snapping together
            const double x = (i - (teeth - 1) / 2.0) * 0.26 + (jaw > 0 ? 0.0 : 0.13), h = (i == 1 || i == 4 ? 0.5 : 0.36), w = 0.11;
            const double base = jaw * (gap + h * 0.55 + 0.02);
            p.tri(x - w, base, x + w, base, x, base - jaw * h, o.A[1], a);
            p.tri(x - w * 0.75, base, x + w * 0.75, base, x, base - jaw * h * 0.86, kWhite, a);
            p.tri(x + w * 0.1, base, x + w * 0.75, base, x, base - jaw * h * 0.86, o.A[5], a);
        }
    if (t > 0.35) {
        const double u = (t - 0.35) / 0.65;
        shell(p, o, u, 0, 0, o.count(12), 30, 0.5, 1.0, o.B, 0.6, 0.08, 0, kTau, false);
        if (u < 0.3) blade(p, -0.95, 0, 0.95, 0, 0.09 * (1 - u / 0.3), 0, 1, kWhite, o.B[4]);
    }
}

void shuriken(Painter& p, double t, const Ctx& o) {
    const double turn = kTau * t, r = 0.62;   // a quarter turn per frame set: four-fold, so one loop is seamless
    p.glow(0, 0, 0.8, o.A[1], 0.5);
    for (int k = 1; k <= 3; ++k)   // a smear behind each point
        for (int i = 0; i < 4; ++i) {
            const double ang = turn / 1.0 + kTau * i / 4 - k * 0.22;
            p.dot(std::cos(ang) * r * 0.95, std::sin(ang) * r * 0.95, o.A[3], 1 - k / 4.0);
        }
    for (int i = 0; i < 4; ++i) {
        const double ang = turn + kTau * i / 4, side = ang + kPi / 2;
        const double tx = std::cos(ang) * r, ty = std::sin(ang) * r, bx = std::cos(side) * 0.2, by = std::sin(side) * 0.2;
        p.tri(bx, by, -bx * 0.3, -by * 0.3, tx, ty, o.A[2]);
        p.tri(bx * 0.6, by * 0.6, 0, 0, tx, ty, o.A[4]);
        p.dot(tx, ty, kWhite);
    }
    p.disc(0, 0, 0.14, o.A[1]);
    p.disc(0, 0, 0.07, o.S[0]);
}

void burnStatus(Painter& p, double t, const Ctx& o) {
    for (int pass = 0; pass < 3; ++pass)
        for (int i = 0; i < 3; ++i) {   // three little flames, as over a burning character
            const double x = (i - 1) * 0.5, y = -0.35 + (i == 1 ? 0.25 : 0.0), flick = 0.75 + 0.25 * std::sin(kTau * (t * 2 + i / 3.0));
            const double h = 0.62 * flick, w = 0.17, lean = 0.06 * std::sin(kTau * (t + i * 0.3)), k = pass == 0 ? 1.0 : pass == 1 ? 0.66 : 0.34;
            p.tri(x - w * k, y, x + w * k, y, x + lean, y + h * k, pass == 0 ? o.A[2] : pass == 1 ? o.A[4] : o.A[5]);
            p.disc(x, y, w * k, w * 0.75 * k, pass == 0 ? o.A[2] : pass == 1 ? o.A[4] : kWhite);
        }
    risingSparks(p, t, o, o.count(5), 20, 0.1, 0.95, 1.4, o.A);
}

void freezeStatus(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 4; ++i) {   // small crystals that grow, glint and melt, one after another
        const double u = fract(t + i / 4.0), s = std::sin(kPi * u), x = (i % 2 ? 0.45 : -0.45) + (o.n(i, 1) - 0.5) * 0.2, y = (i < 2 ? 0.35 : -0.35) + (o.n(i, 2) - 0.5) * 0.2;
        const double h = 0.3 * s + 0.03, w = 0.12 * s + 0.015;
        p.tri(x - w, y, x, y + h, x, y - h, o.A[4]);
        p.tri(x + w, y, x, y + h, x, y - h, o.A[2]);
        p.line(x - w, y, x, y + h, kWhite);
        if (s > 0.85) p.plus(x, y + h, kWhite, o.A[5], 1, 2);
    }
    const int n = o.count(8);
    for (int i = 0; i < n; ++i) {
        const double u = fract(t + o.n(i, 3));
        p.dot((o.n(i, 4) - 0.5) * 1.6, 0.8 - 1.6 * u, kWhite, 1 - u);
    }
}

void poisonStatus(Painter& p, double t, const Ctx& o) {
    const int n = o.count(7);
    for (int i = 0; i < n; ++i) {   // bubbles rising and bursting
        const double u = fract(t + (i + 0.5 * o.n(i, 1)) / n), x = (o.n(i, 2) - 0.5) * 1.3 + 0.06 * std::sin(kTau * (u * 2 + o.n(i, 3)));
        const double y = -0.8 + 1.5 * u, r = (0.07 + 0.08 * o.n(i, 4)) * (0.5 + 0.5 * u);
        if (u < 0.82) {
            p.disc(x, y, r, o.A[1]);
            p.disc(x, y, r * 0.8, o.A[3]);
            p.disc(x - r * 0.3, y + r * 0.3, r * 0.3, o.A[5]);
        } else {
            const double k = (u - 0.82) / 0.18;
            for (int j = 0; j < 6; ++j) p.dot(x + std::cos(kTau * j / 6) * r * (1 + k), y + std::sin(kTau * j / 6) * r * (1 + k), o.A[4], 1 - k);
        }
    }
    for (int i = 0; i < 3; ++i) {   // drips
        const double u = fract(t * 2 + i / 3.0), x = (i - 1) * 0.5;
        p.streak(x, 0.8 - 0.5 * u * u + 0.1, x, 0.8 - 0.5 * u * u, o.A, 0.3, 0.7, 0.2, 1 - u);
    }
}

void shieldUp(Painter& p, double t, const Ctx& o) {
    const double grow = clamp01(t / 0.22), s = 0.75 * easeOut(grow) * (1 + 0.2 * std::sin(kPi * grow) * (1 - grow) * 2), a = 1 - smooth(0.72, 0.97, t);
    p.glow(0, 0, 0.95, o.A[1], a);
    auto shield = [&](double k, Rgba8 c) {   // a heater shield: flat top, pointed foot
        p.each(-s * k, -s * k * 1.15, s * k, s * k * 0.9, [&](int X, int Y, double u, double v) {
            const double top = s * k * 0.85, foot = -s * k * 1.1;
            if (v > top || v < foot) return;
            const double half = v > 0 ? s * k * 0.78 : s * k * 0.78 * std::sqrt(std::max(0.0, 1 - std::pow(v / foot, 2.0)));
            if (std::abs(u) <= half) p.put(X, Y, c, a);
        });
    };
    shield(1.0, o.A[1]);
    shield(0.86, o.A[3]);
    p.each(-s, -s, 0, s, [&](int X, int Y, double u, double v) {   // the lit left half
        if (u < 0 && v < s * 0.7 && v > -s * 0.9 && std::abs(u) < s * 0.62 * (v > 0 ? 1 : std::sqrt(std::max(0.0, 1 - std::pow(v / (-s * 0.95), 2.0))))) p.put(X, Y, o.A[4], a);
    });
    blade(p, 0, -s * 0.7, 0, s * 0.6, 0.05 * s, 0, 1, kWhite, o.A[5], a);
    blade(p, -s * 0.45, s * 0.15, s * 0.45, s * 0.15, 0.05 * s, 0, 1, kWhite, o.A[5], a);
    if (t > 0.2 && t < 0.6) {
        const double u = (t - 0.2) / 0.4;
        p.ring(0, 0, s + 0.3 * u, s * 1.1 + 0.3 * u, 0.03, o.A[5], 1 - u);
    }
}

void speedLines(Painter& p, double t, const Ctx& o) {
    const int n = o.count(16);
    for (int i = 0; i < n; ++i) {   // lines streaming past, as behind something moving right
        const double u = fract(t * (1 + i % 3) + o.n(i, 1)), y = (o.n(i, 2) - 0.5) * 1.8, len = 0.25 + 0.5 * o.n(i, 3);
        const double head = 1.2 - 2.6 * u;
        p.streak(head + len, y, head, y, o.A, 0.3, 1.0, 0.4, 1);
        if (o.n(i, 4) > 0.6) p.streak(head + len * 0.7, y - p.unit(), head, y - p.unit(), o.A, 0.3, 0.8, 0.3, 0.9);
    }
}

// ---- Pickups ---------------------------------------------------------------------

void clickRipple(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.5, 0.97, t);
    for (int k = 0; k < 2; ++k) {
        const double u = clamp01((t - 0.15 * k) / (1 - 0.15 * k)), r = 0.1 + 0.8 * easeOut(u);
        if (u > 0) p.ring(0, 0, r, r, 0.08 * (1 - u) + 0.02, k ? o.A[3] : o.A[5], a);
    }
    for (int i = 0; i < 8; ++i) {
        const double ang = kTau * (i + 0.5) / 8, d0 = 0.3 + 0.5 * easeOut(t), d1 = d0 + 0.14 * (1 - t);
        p.streak(std::cos(ang) * d0, std::sin(ang) * d0, std::cos(ang) * d1, std::sin(ang) * d1, o.A, 0.9, 0.6, a, a * 0.6);
    }
    if (t < 0.25) p.disc(0, 0, 0.14 * (1 - t / 0.25) + 0.03, kWhite);
}

void pingDot(Painter& p, double t, const Ctx& o) {
    for (int i = 0; i < 2; ++i) {   // rings leaving a steady dot
        const double u = fract(t + i / 2.0), r = 0.12 + 0.8 * u;
        p.ring(0, 0, r, r, 0.06 * (1 - u) + 0.02, at(o.A, 0.9 - 0.5 * u), 1 - smooth(0.3, 1, u));
    }
    const double pulse = 0.5 + 0.5 * std::sin(kTau * t * 2);
    p.disc(0, 0, 0.17 + 0.02 * pulse, o.A[2]);
    p.disc(0, 0, 0.12 + 0.02 * pulse, o.A[4]);
    p.disc(-0.03, 0.03, 0.05, kWhite);
}

void coinCollect(Painter& p, double t, const Ctx& o) {
    const double y = -0.5 + 1.2 * easeOut(t * 1.3), a = 1 - smooth(0.65, 0.95, t), w = std::abs(std::cos(kTau * t * 2.5)), r = 0.3;
    p.glow(0, y, 0.6, o.A[1], a);
    p.streak(0, -0.6, 0, y - r, o.A, 0.1, 0.6, 0, a * 0.7);
    if (w < 0.15) p.disc(0, y, 0.035, r, o.A[4], a);
    else {
        p.disc(0, y, r * w, r, o.A[1], a);
        p.disc(0, y, r * w * 0.86, r * 0.88, o.A[3], a);
        p.disc(0, y, r * w * 0.6, r * 0.62, o.A[4], a);
        p.disc(-r * w * 0.25, y + r * 0.3, r * w * 0.16, r * 0.2, kWhite, a);
    }
    if (t > 0.45) {
        const double u = (t - 0.45) / 0.55;
        shell(p, o, u, 0, y, o.count(10), 20, 0.3, 0.6, o.A, 0.2, 0.08, 0, kTau, true);
    }
}

void starRain(Painter& p, double t, const Ctx& o) {
    const int n = o.count(9);
    for (int i = 0; i < n; ++i) {   // little stars tumbling down
        const double u = fract(t + (i + 0.5 * o.n(i, 1)) / n), x = o.n(i, 2) * 1.8 - 0.9 + 0.08 * std::sin(kTau * (u * 2 + o.n(i, 3))), y = 1.1 - 2.2 * u;
        starShape(p, x, y, 0.09 + 0.05 * o.n(i, 4), kTau * (u * 2 + o.n(i, 5)), o.A[4], o.A[5], o.A[2]);
        p.dot(x, y + 0.2, o.A[3], 0.6);
    }
}

// ---- Emotes ----------------------------------------------------------------------

void heartBeat(Painter& p, double t, const Ctx& o) {
    // Two quick beats, then a rest: lub-dub.
    const double b1 = std::max(0.0, std::sin(kPi * clamp01(t / 0.18))), b2 = std::max(0.0, std::sin(kPi * clamp01((t - 0.25) / 0.18)));
    const double s = 0.5 + 0.09 * b1 + 0.06 * b2;
    p.glow(0, 0, 0.9, o.A[1], 0.6 + 0.5 * std::max(b1, b2));
    heartShape(p, 0, 0, s, o.A[3], o.A[4], o.A[1]);
    if (b1 > 0.5 || b2 > 0.5)
        for (int side = -1; side <= 1; side += 2) {
            p.line(side * 0.75, 0.3, side * 0.9, 0.4, o.A[5]);
            p.line(side * 0.8, 0.0, side * 0.95, 0.0, o.A[5]);
        }
}

void brokenHeart(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.7, 0.97, t), crack = clamp01((t - 0.25) / 0.2), apart = 0.14 * easeOut(clamp01((t - 0.45) / 0.3));
    const double shake = t > 0.1 && t < 0.3 ? 0.03 * std::sin(t * 120) : 0.0;
    p.glow(0, 0, 0.8, o.A[1], a * 0.7);
    heartShape(p, shake, -0.25 * smooth(0.5, 1, t), 0.52, crack > 0 ? o.A[2] : o.A[3], crack > 0 ? o.A[3] : o.A[4], o.A[1], a, crack > 0 ? 0.02 + apart : 0.0);
    if (t > 0.45) {
        const int n = o.count(6);
        for (int i = 0; i < n; ++i) {
            const double u = (t - 0.45) / 0.55;
            p.dot((o.n(i, 1) - 0.5) * 0.4, 0.1 - 1.2 * u * u * (0.4 + o.n(i, 2)), o.A[3], a);
        }
    }
}

void tears(Painter& p, double t, const Ctx& o) {
    for (int side = -1; side <= 1; side += 2) {   // two streams arcing out and down
        const int n = 9;
        for (int i = 0; i < n; ++i) {
            const double u = fract(t * 2 + static_cast<double>(i) / n), x = side * (0.25 + 0.55 * u), y = 0.45 + 0.35 * u - 1.6 * u * u;
            p.disc(x, y, 0.055 * (1 - 0.3 * u), o.A[3], 1 - smooth(0.7, 1, u));
            p.dot(x - 0.015, y + 0.015, kWhite, 1 - smooth(0.7, 1, u));
        }
        p.disc(side * 0.25, 0.45, 0.07, o.A[4]);
    }
    for (int i = 0; i < 4; ++i) {   // where they land
        const double u = fract(t * 2 + i / 4.0), x = (i % 2 ? 1 : -1) * (0.72 + 0.1 * (i / 2));
        p.ring(x, -0.82, 0.12 * u + 0.02, 0.04 * u + 0.01, 0.02, o.A[4], 1 - u);
    }
}

void shockLines(Painter& p, double t, const Ctx& o) {
    const double a = 1 - smooth(0.6, 0.95, t), pop = easeOut(clamp01(t / 0.12));
    const int n = 10;
    for (int i = 0; i < n; ++i) {   // jagged strokes flying off a startled head
        const double ang = kPi * (0.08 + 0.84 * i / (n - 1.0)), d0 = 0.35 + 0.1 * pop, d1 = d0 + (i % 2 ? 0.3 : 0.5) * pop, shake = t < 0.5 ? 0.02 * std::sin(t * 80 + i) : 0.0;
        const double mx = std::cos(ang) * (d0 + d1) / 2 - std::sin(ang) * 0.05, my = std::sin(ang) * (d0 + d1) / 2 + std::cos(ang) * 0.05 - 0.4;
        p.line(std::cos(ang) * d0 + shake, std::sin(ang) * d0 - 0.4, mx + shake, my, i % 2 ? o.A[4] : kWhite, a);
        p.line(mx + shake, my, std::cos(ang) * d1 + shake, std::sin(ang) * d1 - 0.4, i % 2 ? o.A[4] : kWhite, a);
    }
}

void thoughtBubble(Painter& p, double t, const Ctx& o) {
    const double bob = 0.02 * std::sin(kTau * t);
    std::vector<Lump> lumps;
    for (int i = 0; i < 7; ++i) lumps.push_back({0.1 + std::cos(kTau * i / 7) * 0.42, 0.25 + bob + std::sin(kTau * i / 7) * 0.24, 0.24});
    lumps.push_back({0.1, 0.25 + bob, 0.36});
    for (const Lump& l : lumps) p.disc(l.x, l.y, l.r + 0.05, o.A[1]);
    for (const Lump& l : lumps) p.disc(l.x, l.y, l.r, kWhite);
    for (int k = 0; k < 2; ++k) {   // the trail of small bubbles
        const double x = -0.45 - 0.2 * k, y = -0.3 - 0.25 * k, r = 0.1 - 0.035 * k;
        p.disc(x, y, r + 0.04, o.A[1]);
        p.disc(x, y, r, kWhite);
    }
    const double k = (t < 0.5 ? t : 1 - t) * 2 * 3.7;   // dots appear one by one, then go one by one
    for (int i = 0; i < 3; ++i)
        if (k > i + 0.6) p.disc(-0.18 + i * 0.28, 0.25 + bob, 0.065, o.A[2]);
}

// ---- Sci-fi ----------------------------------------------------------------------

void hyperspace(Painter& p, double t, const Ctx& o) {
    const int n = o.count(46);
    for (int i = 0; i < n; ++i) {   // stars stretching as they rush outwards
        const double u = fract(t * (1 + i % 2) + o.n(i, 1)), ang = o.n(i, 2) * kTau, d1 = 0.06 + 1.35 * u * u, d0 = 0.06 + 1.35 * std::pow(std::max(0.0, u - 0.12 - 0.1 * u), 2.0);
        p.streak(std::cos(ang) * d0, std::sin(ang) * d0, std::cos(ang) * d1, std::sin(ang) * d1, o.A, 0.3, 0.6 + 0.4 * u, 0.2, 1);
        if (u > 0.5) p.dot(std::cos(ang) * d1, std::sin(ang) * d1, kWhite);
    }
    p.glow(0, 0, 0.3, o.A[1], 0.8);
}

void countdownRing(Painter& p, double t, const Ctx& o) {
    const double r = 0.72, left = 1 - clamp01(t / 0.72), end = clamp01((t - 0.72) / 0.2);
    if (end < 1) p.ring(0, 0, r, r, 0.14, o.A[0], end > 0 ? 1 - smooth(0, 0.6, end) : 1.0);
    if (left > 0)
        p.each(-r, -r, r, r, [&](int X, int Y, double u, double v) {   // the bar empties clockwise from the top
            const double d = std::hypot(u, v);
            if (d > r || d < r - 0.14) return;
            const double turn = fract((kPi / 2 - std::atan2(v, u)) / kTau);
            if (turn > 1 - left) p.put(X, Y, d > r - 0.045 ? o.A[5] : left < 0.25 && (o.frame & 1) ? kWhite : o.A[3]);
        });
    const double ang = kPi / 2 - kTau * (1 - left);
    if (left > 0) p.plus(std::cos(ang) * (r - 0.07), std::sin(ang) * (r - 0.07), kWhite, o.A[5]);
    if (end > 0 && end < 1) {   // done: a flash and a ring
        p.ring(0, 0, r + 0.2 * end, r + 0.2 * end, 0.05 * (1 - end) + 0.01, kWhite, 1 - end);
        p.plus(0, 0, kWhite, kWhite, 1 - end, static_cast<int>(std::lround(8 * (1 - end) * o.size / 64.0)));
    }
}

void scanDown(Painter& p, double t, const Ctx& o) {
    const double rx = 0.36, top = 0.85, bot = -0.85, y = lerp(top, bot, clamp01(t / 0.8)), a = 1 - smooth(0.82, 0.98, t);
    p.glow(0, y, 0.6, o.A[1], a);
    p.each(-rx, y, rx, top, [&](int X, int Y, double u, double v) {   // a grid left on what has been scanned, fading above
        if (std::abs(u) > rx || v < y) return;
        const double age = (v - y) / 0.5;
        if (age > 1) return;
        if ((X % 4 == 0) || (Y % 4 == 0)) p.put(X, Y, o.A[3], (1 - age) * 0.8 * a);
    });
    p.ring(0, y, rx + 0.14, 0.09, 0.035, o.A[5], a);
    p.ring(0, y, rx + 0.14, 0.09, 0.015, kWhite, a);
    p.each(-rx, y - 0.02, rx, y + 0.02, [&](int X, int Y, double u, double v) {
        if (std::abs(u) <= rx && std::abs(v - y) < 0.02) p.put(X, Y, kWhite, a);
    });
    const int n = o.count(8);
    for (int i = 0; i < n; ++i)
        if (((o.frame + i) & 1) != 0) p.dot((o.n(i, 1) - 0.5) * 2 * rx, y + 0.05 + 0.2 * o.n(i + o.frame, 2), o.A[5], a);
}

void electricFence(Painter& p, double, const Ctx& o) {
    const int roll = o.frame / 2;
    for (int post = -1; post <= 1; post += 2) {   // two posts
        const double x = post * 0.8;
        p.each(x - 0.06, -0.9, x + 0.06, 0.75, [&](int X, int Y, double u, double v) {
            if (std::abs(u - x) <= 0.06 && v >= -0.9 && v <= 0.75) p.put(X, Y, (u - x) * post < 0 ? o.S[3] : o.S[1]);
        });
        p.disc(x, 0.78, 0.1, o.S[4]);
    }
    p.glow(0, 0, 0.9, o.A[1], 0.6);
    for (int k = 0; k < 4; ++k) {   // wires, each alive now and then
        const double y = 0.6 - k * 0.4;
        const bool live = o.n(k * 11 + roll * 3, 1) > 0.4;
        if (live) bolt(p, o, -0.74, y, 0.74, y, k * 7 + roll * 5, 0.07, o.A[2], (k + roll) % 2 ? kWhite : o.A[4]);
        else p.line(-0.74, y, 0.74, y, o.S[2]);
        p.disc(-0.74, y, 0.04, live ? kWhite : o.S[4]);
        p.disc(0.74, y, 0.04, live ? kWhite : o.S[4]);
    }
}
