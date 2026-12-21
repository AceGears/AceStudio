#include "acestudio/core/FrameStrip.h"

#include "acestudio/core/AnimCodec.h"
#include "acestudio/core/AnimationQA.h"
#include "acestudio/core/FileUtil.h"
#include "acestudio/core/PaletteIO.h"
#include "acestudio/core/PngCodec.h"
#include "acestudio/core/Transform.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace acestudio::frames {

namespace {

constexpr int kBorder = 4;            // the band along the border that is sampled for the background colour
constexpr int kFlatWithin = 8;        // a border pixel this close to the border's median is background
constexpr int kMinTolerance = 3;      // measured tolerance: the background's noise + 2, within these
constexpr int kMaxAutoTolerance = 12;
constexpr int kOpaqueFrom = 128;      // alpha from which a pixel counts as drawn
constexpr int kEdgeTolerance = 24;    // soft edge: this close to the background colour
constexpr int kMixContrast = 64;      // a mix of background and subject is told only when the two are this far apart
constexpr int kBlendedEdge = 2;       // the blended rim trimmed unasked, in pixels
constexpr int kBlendedShare = 40;     // ... when this share (%) of the subject's boundary is close to the background colour
constexpr std::int64_t kMaxCutPixels = std::int64_t{8192} * 4096;
constexpr int kShadowFromLight = 64;  // a drawn shadow is looked for on a background this light or lighter
constexpr int kShadowDarkest = 700;   // ... as a shade of the background between 70%
constexpr int kShadowLightest = 985;  // ... and 98.5% of it
constexpr int kShadowOpenEdge = 8;    // ... with this many pixels bordering the background directly

using Bits = std::vector<std::uint8_t>;   // one byte per pixel, row-major

int deviation(Rgba8 p, Rgba8 bg) {
    return std::max({std::abs(int{p.r} - int{bg.r}), std::abs(int{p.g} - int{bg.g}), std::abs(int{p.b} - int{bg.b})});
}

bool inBorderBand(int x, int y, int w, int h) {
    return x < kBorder || y < kBorder || x >= w - kBorder || y >= h - kBorder;
}

std::uint8_t median(std::vector<std::uint8_t>& values) {
    const auto mid = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::nth_element(values.begin(), mid, values.end());
    return *mid;
}

// The pixels of `open` that can be reached from the picture's border (4-connected).
Bits reachedFromBorder(const Bits& open, int w, int h) {
    Bits reached(open.size(), 0);
    std::vector<int> queue;
    const auto visit = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x);
        if (!open[i] || reached[i]) return;
        reached[i] = 1;
        queue.push_back(y * w + x);
    };
    for (int x = 0; x < w; ++x) { visit(x, 0); visit(x, h - 1); }
    for (int y = 0; y < h; ++y) { visit(0, y); visit(w - 1, y); }
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int x = queue[head] % w, y = queue[head] / w;
        visit(x + 1, y); visit(x - 1, y); visit(x, y + 1); visit(x, y - 1);
    }
    return reached;
}

// Every pixel becomes the smallest (erode) or the largest value in the square of radius `r` around
// it; the square is clipped to the picture.
Bits squareFilter(const Bits& src, int w, int h, int r, bool erode) {
    if (r <= 0) return src;
    const auto pass = [&](const Bits& in, bool horizontal) {
        Bits res(in.size(), 0);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                bool value = erode;
                for (int k = -r; k <= r; ++k) {
                    const int xx = horizontal ? x + k : x, yy = horizontal ? y : y + k;
                    if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                    const bool v = in[static_cast<std::size_t>(yy) * static_cast<std::size_t>(w) + static_cast<std::size_t>(xx)] != 0;
                    value = erode ? (value && v) : (value || v);
                }
                res[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] = value ? 1 : 0;
            }
        return res;
    };
    return pass(pass(src, true), false);
}

// The background that the border reaches through openings wider than 2 * gap pixels: every
// square of side 2 * gap + 1 that is all background colour and whose centre is connected to the
// border through such centres. gap 0 = everything connected to the border.
Bits backgroundFromBorder(const Bits& like, int w, int h, int gap) {
    if (gap <= 0) return reachedFromBorder(like, w, h);
    return squareFilter(reachedFromBorder(squareFilter(like, w, h, gap, true), w, h), w, h, gap, false);
}

// Connected pieces of a mask: `label` is 0 outside the mask and 1.. inside; area[label] is the
// piece's pixel count (area[0] is unused).
struct Pieces {
    std::vector<int> label;
    std::vector<int> area;
};

Pieces findPieces(const Bits& mask, int w, int h, bool diagonal) {
    Pieces out;
    out.label.assign(mask.size(), 0);
    out.area.push_back(0);
    std::vector<int> queue;
    for (int start = 0; start < w * h; ++start) {
        if (!mask[static_cast<std::size_t>(start)] || out.label[static_cast<std::size_t>(start)] != 0) continue;
        const int id = static_cast<int>(out.area.size());
        out.area.push_back(0);
        queue.assign(1, start);
        out.label[static_cast<std::size_t>(start)] = id;
        for (std::size_t head = 0; head < queue.size(); ++head) {
            const int x = queue[head] % w, y = queue[head] / w;
            ++out.area[static_cast<std::size_t>(id)];
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    if ((dx == 0 && dy == 0) || (!diagonal && dx != 0 && dy != 0)) continue;
                    const int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                    const std::size_t n = static_cast<std::size_t>(ny) * static_cast<std::size_t>(w) + static_cast<std::size_t>(nx);
                    if (!mask[n] || out.label[n] != 0) continue;
                    out.label[n] = id;
                    queue.push_back(ny * w + nx);
                }
        }
    }
    return out;
}

int tallestOf(const std::vector<Image>& images) {
    int tallest = 0;
    for (const Image& img : images) tallest = std::max(tallest, img.height());
    return tallest;
}

} // namespace

Result<CutResult> cutBackground(const Image& src, const CutOptions& opt) {
    if (src.isNull()) return Error{ErrorCode::InvalidArgument, "cutBackground: the picture is empty"};
    const int w = src.width(), h = src.height();
    // The cut keeps several bytes per pixel: refuse what would need gigabytes.
    if (static_cast<std::int64_t>(w) * h > kMaxCutPixels)
        return Error{ErrorCode::InvalidArgument, "cutBackground: the picture is too large to cut (" + std::to_string(w) + " x " + std::to_string(h) +
                                                     "; the limit is 8192 x 4096 pixels)"};
    const auto px = src.pixels();
    const auto at = [w](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x); };

    std::vector<std::uint8_t> rs, gs, bs;
    std::size_t borderPixels = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!inBorderBand(x, y, w, h)) continue;
            ++borderPixels;
            const Rgba8 p = px[at(x, y)];
            if (p.a < kOpaqueFrom) continue;
            rs.push_back(p.r); gs.push_back(p.g); bs.push_back(p.b);
        }
    CutResult out;
    if ((borderPixels - rs.size()) * 10 >= borderPixels) {
        // A tenth or more of the border is transparent: the picture was cut out before. (A
        // generated picture has no transparent pixel; a trimmed cut-out has its subject on the
        // border, which must not be taken for a background.)
        out.alreadyTransparent = true;
        out.image = src;
        out.bounds = src.opaqueBounds();
        Bits subject(px.size(), 0);
        for (std::size_t i = 0; i < px.size(); ++i) subject[i] = px[i].a > 0 ? 1 : 0;
        out.pieces = static_cast<int>(findPieces(subject, w, h, true).area.size()) - 1;
        if (out.pieces == 0) return Error{ErrorCode::InvalidArgument, "cutBackground: the picture is empty (fully transparent)"};
        return out;
    }
    {
        std::vector<std::uint8_t> r = rs, g = gs, b = bs;
        out.background = Rgba8{median(r), median(g), median(b), 255};
    }
    // The background's own noise, from the border pixels that are background (a subject may touch
    // the border): the 99th percentile of their distance from the background colour.
    std::vector<std::uint8_t> noise;
    for (std::size_t i = 0; i < rs.size(); ++i) {
        const int d = deviation(Rgba8{rs[i], gs[i], bs[i], 255}, out.background);
        if (d <= kFlatWithin) noise.push_back(static_cast<std::uint8_t>(d));
    }
    if (noise.size() * 2 < borderPixels)
        return Error{ErrorCode::InvalidArgument,
                     "cutBackground: no flat background around the picture (" + std::to_string(noise.size() * 100 / borderPixels) +
                         "% of its border is one colour). Use a picture on a plain background, or cut it out with the AI model (ai remove-bg)"};
    std::sort(noise.begin(), noise.end());
    const int measured = std::clamp((noise.empty() ? 0 : int{noise[(noise.size() - 1) * 99 / 100]}) + 2, kMinTolerance, kMaxAutoTolerance);
    out.tolerance = opt.tolerance > 0 ? opt.tolerance : measured;

    Bits like(px.size(), 0);
    for (std::size_t i = 0; i < px.size(); ++i)
        like[i] = px[i].a < kOpaqueFrom || deviation(px[i], out.background) <= out.tolerance ? 1 : 0;
    // A key colour is followed through any opening; otherwise only through wide ones.
    Bits background = backgroundFromBorder(like, w, h, opt.key ? 0 : std::max(0, opt.gap));
    for (std::size_t i = 0; i < px.size(); ++i)
        if (px[i].a < kOpaqueFrom) background[i] = 1;   // what is transparent already is background wherever it lies

    // What is left of the background's colour lies inside the subject (or behind a hairline gap).
    const int minHole = opt.minHoleArea > 0 ? opt.minHoleArea : std::max(4, w * h / 16384);
    // Only what is the background's colour within its own noise counts: with a larger tolerance,
    // light stone that resembles a grey background is not a hole.
    {
        Bits inside(px.size(), 0);
        for (std::size_t i = 0; i < px.size(); ++i) inside[i] = !background[i] && deviation(px[i], out.background) <= measured ? 1 : 0;
        const Pieces patches = findPieces(inside, w, h, false);
        for (std::size_t id = 1; id < patches.area.size(); ++id)
            if (patches.area[id] >= minHole) {
                ++out.enclosedPatches;
                out.enclosedPixels += patches.area[id];
            }
        if (opt.key)
            for (std::size_t i = 0; i < px.size(); ++i)
                if (patches.label[i] != 0 && patches.area[static_cast<std::size_t>(patches.label[i])] >= minHole) background[i] = 1;
    }

    // A shadow drawn onto the background: a darker shade of the background's own colour, beside
    // the subject and open to the background, at least 0.3% of the subject. What it found on 190
    // generated pictures, and what it takes for a shadow by mistake (a grey rock without an outline
    // on a grey background): docs/research/frames-to-strip-2026-12.md.
    if (std::max({out.background.r, out.background.g, out.background.b}) >= kShadowFromLight) {
        const int bgSum = int{out.background.r} + int{out.background.g} + int{out.background.b};
        Bits shade(px.size(), 0);
        int subject = 0;
        for (std::size_t i = 0; i < px.size(); ++i) {
            if (background[i]) continue;
            ++subject;
            const Rgba8 p = px[i];
            const int k = (int{p.r} + int{p.g} + int{p.b}) * 1000 / bgSum;   // how dark, in thousandths of the background
            if (k < kShadowDarkest || k >= kShadowLightest) continue;
            // A pure shade: every channel is the background's times k, within 6 levels.
            const bool pure = std::abs(int{p.r} * 1000 - k * int{out.background.r}) <= 6000 &&
                              std::abs(int{p.g} * 1000 - k * int{out.background.g}) <= 6000 &&
                              std::abs(int{p.b} * 1000 - k * int{out.background.b}) <= 6000;
            shade[i] = pure ? 1 : 0;
        }
        const Pieces patches = findPieces(shade, w, h, false);
        // A shadow lies open to the background; stone of the same grey lies behind its outline.
        std::vector<int> open(patches.area.size(), 0);   // each patch's pixels that border the background directly
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const std::size_t i = at(x, y);
                if (patches.label[i] == 0) continue;
                if ((x > 0 && background[i - 1]) || (x + 1 < w && background[i + 1]) || (y > 0 && background[at(x, y - 1)]) ||
                    (y + 1 < h && background[at(x, y + 1)]))
                    ++open[static_cast<std::size_t>(patches.label[i])];
            }
        for (std::size_t i = 0; i < px.size(); ++i) {
            const std::size_t id = static_cast<std::size_t>(patches.label[i]);
            if (id == 0 || open[id] < kShadowOpenEdge || std::int64_t{patches.area[id]} * 1000 < std::int64_t{subject} * 3) continue;
            ++out.shadowPixels;
            if (opt.shadow) background[i] = 1;
        }
    }

    // A pixel at the subject's edge that belongs to the rim a generator leaves between subject
    // and background: close to the background's colour, or a mix of that colour and of the
    // subject behind it (the pixel on the far side from a background neighbour). The second is
    // what a dark outline on white or on a key colour leaves: a hairline that is neither colour.
    const auto mixOf = [](Rgba8 p, Rgba8 bg, Rgba8 q) {
        const std::int64_t v[3] = {int{q.r} - int{bg.r}, int{q.g} - int{bg.g}, int{q.b} - int{bg.b}};
        const std::int64_t u[3] = {int{p.r} - int{bg.r}, int{p.g} - int{bg.g}, int{p.b} - int{bg.b}};
        if (std::max({std::abs(v[0]), std::abs(v[1]), std::abs(v[2])}) < kMixContrast) return false;   // too alike to tell
        const std::int64_t vv = v[0] * v[0] + v[1] * v[1] + v[2] * v[2], uv = u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
        if (uv <= 0 || uv * 5 > vv * 4) return false;       // no more than four fifths of the way to the subject
        for (int c = 0; c < 3; ++c)                          // and on the line between the two
            if (std::abs(u[c] * vv - uv * v[c]) > kEdgeTolerance * vv) return false;
        return true;
    };
    const auto rimAt = [&](int x, int y) {
        const std::size_t i = at(x, y);
        if (deviation(px[i], out.background) <= kEdgeTolerance) return true;
        // Across the pixel in eight directions: at a corner of the rim the subject lies diagonally behind.
        constexpr int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, -1, 1, -1, -1, 1, 1};
        for (int k = 0; k < 8; ++k) {
            const int bx = x + dx[k], by = y + dy[k], qx = x - dx[k], qy = y - dy[k];
            if (bx < 0 || by < 0 || bx >= w || by >= h || !background[at(bx, by)]) continue;
            if (qx < 0 || qy < 0 || qx >= w || qy >= h || background[at(qx, qy)]) continue;
            if (mixOf(px[i], out.background, px[at(qx, qy)])) return true;
        }
        return false;
    };
    // Unasked, the rim is trimmed where the picture has one: where much of the subject's
    // boundary is rim (62% and more on generated pictures on grey, none on hard-edged art). Not
    // on a dark background: there the rim is dark, reads as outline, and real outlines are as
    // close to the background as a rim is.
    int edge = opt.edge;
    if (edge == CutOptions::kAutoEdge) {
        edge = 0;
        if (std::max({out.background.r, out.background.g, out.background.b}) >= kShadowFromLight) {
            std::int64_t boundary = 0, blended = 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    const std::size_t i = at(x, y);
                    if (background[i]) continue;
                    if (!((x > 0 && background[i - 1]) || (x + 1 < w && background[i + 1]) || (y > 0 && background[at(x, y - 1)]) ||
                          (y + 1 < h && background[at(x, y + 1)])))
                        continue;
                    ++boundary;
                    if (rimAt(x, y)) ++blended;
                }
            if (boundary > 0 && blended * 100 >= boundary * kBlendedShare) edge = kBlendedEdge;
        }
    }
    // Soft edge: what is rim and touches the background, `edge` deep.
    for (int pass = 0; pass < edge; ++pass) {
        std::vector<std::size_t> rim;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const std::size_t i = at(x, y);
                if (background[i]) continue;
                if (((x > 0 && background[i - 1]) || (x + 1 < w && background[i + 1]) ||
                     (y > 0 && background[at(x, y - 1)]) || (y + 1 < h && background[at(x, y + 1)])) &&
                    rimAt(x, y))
                    rim.push_back(i);
            }
        if (rim.empty()) break;
        for (const std::size_t i : rim) background[i] = 1;
    }

    // Pieces of the subject: specks go, and with largestOnly everything but the largest piece.
    {
        Bits subject(px.size(), 0);
        for (std::size_t i = 0; i < px.size(); ++i) subject[i] = background[i] ? 0 : 1;
        const Pieces pieces = findPieces(subject, w, h, true);
        std::size_t largest = 0;
        for (std::size_t id = 1; id < pieces.area.size(); ++id)
            if (largest == 0 || pieces.area[id] > pieces.area[largest]) largest = id;
        std::vector<std::uint8_t> keep(pieces.area.size(), 0);
        for (std::size_t id = 1; id < pieces.area.size(); ++id) {
            const bool speck = static_cast<double>(pieces.area[id]) < static_cast<double>(pieces.area[largest]) * opt.speckShare;
            keep[id] = id == largest || (!opt.largestOnly && !speck) ? 1 : 0;
            if (keep[id]) ++out.pieces;
            else ++out.specksRemoved;
        }
        for (std::size_t i = 0; i < px.size(); ++i)
            if (!keep[static_cast<std::size_t>(pieces.label[i])]) background[i] = 1;
    }

    if (out.pieces == 0) return Error{ErrorCode::InvalidArgument, "cutBackground: the picture is nothing but background"};

    out.image = src;
    {
        auto dst = out.image.pixels();
        for (std::size_t i = 0; i < dst.size(); ++i)
            if (background[i]) dst[i] = Rgba8::transparent();
    }
    out.bounds = out.image.opaqueBounds();
    out.touchesEdge = out.bounds.x == 0 || out.bounds.y == 0 || out.bounds.x + out.bounds.w == w || out.bounds.y + out.bounds.h == h;
    return out;
}

Result<Image> reduceArea(const Image& src, int width, int height) {
    const int sw = src.width(), sh = src.height();
    if (src.isNull() || width < 1 || height < 1) return Error{ErrorCode::InvalidArgument, "reduceArea: the size must be at least 1 x 1"};
    if (width > sw || height > sh)
        return Error{ErrorCode::InvalidArgument, "reduceArea: " + std::to_string(width) + " x " + std::to_string(height) +
                                                     " is larger than the picture (" + std::to_string(sw) + " x " + std::to_string(sh) + ")"};
    if (width == sw && height == sh) return src;
    // Exact integer arithmetic, so every compiler gives the same pixels. Lengths along x are in
    // units of 1/width of a source pixel: source pixel i spans [i * width, (i + 1) * width), result
    // pixel o spans [o * sw, (o + 1) * sw). The same along y.
    using U64 = std::uint64_t;
    const auto overlap = [](int o, int i, int srcSize, int dstSize) {
        const std::int64_t from = std::max(std::int64_t{o} * srcSize, std::int64_t{i} * dstSize);
        const std::int64_t to = std::min(std::int64_t{o + 1} * srcSize, std::int64_t{i + 1} * dstSize);
        return static_cast<U64>(std::max<std::int64_t>(0, to - from));
    };
    Image out(width, height);
    const auto in = src.pixels();
    auto dst = out.pixels();
    const U64 cell = static_cast<U64>(sw) * static_cast<U64>(sh);   // a result pixel's area in those units
    for (int oy = 0; oy < height; ++oy) {
        const int y0 = static_cast<int>(std::int64_t{oy} * sh / height);
        const int y1 = static_cast<int>((std::int64_t{oy + 1} * sh + height - 1) / height);
        for (int ox = 0; ox < width; ++ox) {
            const int x0 = static_cast<int>(std::int64_t{ox} * sw / width);
            const int x1 = static_cast<int>((std::int64_t{ox + 1} * sw + width - 1) / width);
            U64 cover = 0, r = 0, g = 0, b = 0;   // weights: area x alpha
            for (int y = y0; y < y1; ++y) {
                const U64 wy = overlap(oy, y, sh, height);
                for (int x = x0; x < x1; ++x) {
                    const Rgba8 p = in[static_cast<std::size_t>(y) * static_cast<std::size_t>(sw) + static_cast<std::size_t>(x)];
                    const U64 wgt = wy * overlap(ox, x, sw, width) * p.a;
                    cover += wgt;
                    r += wgt * p.r;
                    g += wgt * p.g;
                    b += wgt * p.b;
                }
            }
            if (cover == 0 || cover * 2 < cell * 255) continue;   // under half covered: transparent
            const auto mean = [cover](U64 sum) { return static_cast<std::uint8_t>((sum + cover / 2) / cover); };
            dst[static_cast<std::size_t>(oy) * static_cast<std::size_t>(width) + static_cast<std::size_t>(ox)] = Rgba8{mean(r), mean(g), mean(b), 255};
        }
    }
    return out;
}

namespace {

// See StripOptions::view.
constexpr double kFrontSymmetry = 0.60, kSideSymmetry = 0.48;

// The share of the head that is alike left and right: of the pixels that the
// top 42% of the figure or its mirror image cover, those where both have the
// figure in colours no more than 48 apart. A face seen from the front and
// hair seen from the back are alike; a profile is not.
double headSymmetry(const Image& cell) {
    const IntRect b = cell.opaqueBounds();
    if (b.empty()) return 0;
    const int rows = std::max(1, b.h * 42 / 100);
    int x0 = cell.width(), x1 = -1;
    for (int y = b.y; y < b.y + rows; ++y)
        for (int x = b.x; x < b.x + b.w; ++x)
            if (cell.pixel(x, y).a > 0) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
            }
    if (x1 < x0) return 0;
    long covered = 0, same = 0;
    for (int y = b.y; y < b.y + rows; ++y)
        for (int x = x0; x <= x1; ++x) {
            const Rgba8 p = cell.pixel(x, y), q = cell.pixel(x0 + x1 - x, y);
            if (p.a == 0 && q.a == 0) continue;
            ++covered;
            if (p.a > 0 && q.a > 0 && std::abs(int{p.r} - int{q.r}) <= 48 && std::abs(int{p.g} - int{q.g}) <= 48 &&
                std::abs(int{p.b} - int{q.b}) <= 48)
                ++same;
        }
    return covered ? static_cast<double>(same) / static_cast<double>(covered) : 0;
}

} // namespace

Result<StripResult> buildStrip(const std::vector<Image>& figures, const StripOptions& opt) {
    int n = static_cast<int>(figures.size());
    if (n == 0) return Error{ErrorCode::InvalidArgument, "buildStrip: no frames"};
    const auto frameName = [](int i) { return "frame " + std::to_string(i + 1); };
    if (opt.scaleFrom >= n)
        return Error{ErrorCode::InvalidArgument, "buildStrip: there is no " + frameName(opt.scaleFrom) + " to take the scale from (" +
                                                     std::to_string(n) + " frames)"};
    if (opt.height < 0 || opt.cellWidth < 0 || opt.cellHeight < 0)
        return Error{ErrorCode::InvalidArgument, "buildStrip: the height and the cell cannot be negative"};
    if (opt.colors < 0 || opt.colors == 1 || opt.colors > static_cast<int>(Palette::kMaxColors))
        return Error{ErrorCode::InvalidArgument, "buildStrip: a shared palette holds 2 to 256 colours"};

    std::vector<IntRect> bounds;
    std::vector<int> heights;
    for (int i = 0; i < n; ++i) {
        bounds.push_back(figures[static_cast<std::size_t>(i)].opaqueBounds());
        if (bounds.back().empty()) return Error{ErrorCode::InvalidArgument, "buildStrip: " + frameName(i) + " is empty"};
        heights.push_back(bounds.back().h);
    }
    std::sort(heights.begin(), heights.end());
    // What sets the scale: a named frame, or the median height.
    const int reference = opt.scaleFrom >= 0 ? bounds[static_cast<std::size_t>(opt.scaleFrom)].h : heights[heights.size() / 2];

    StripResult out;
    std::vector<Image> scaled;
    std::vector<int> anchor2;   // twice each figure's anchor column (a figure's middle can lie between two pixels)
    for (int i = 0; i < n; ++i) {
        const IntRect& b = bounds[static_cast<std::size_t>(i)];
        Image fig = figures[static_cast<std::size_t>(i)].copy(b);
        if (opt.mirror) fig = flipHorizontal(fig);
        StripFrame info;
        info.source = b;
        if (opt.height > 0) {
            const int basis = opt.fitEach ? b.h : reference;
            if (basis < opt.height) {
                // Name the frame that sets the scale.
                int which = i;
                for (int k = 0; k < n && !opt.fitEach; ++k)
                    if (bounds[static_cast<std::size_t>(k)].h == reference && (opt.scaleFrom < 0 || k == opt.scaleFrom)) { which = k; break; }
                return Error{ErrorCode::InvalidArgument, "buildStrip: " + frameName(which) + " is " + std::to_string(basis) +
                                                             " px tall and would have to be enlarged to reach " + std::to_string(opt.height) +
                                                             " px; figures are only reduced"};
            }
            info.scale = static_cast<double>(opt.height) / static_cast<double>(basis);
            const int w = std::max(1, static_cast<int>(std::lround(b.w * info.scale)));
            const int h = opt.fitEach ? opt.height : std::max(1, static_cast<int>(std::lround(b.h * info.scale)));
            auto small = reduceArea(fig, w, h);
            if (!small) return small.error();
            // Rows and columns that were less than half covered are gone: measure again.
            const IntRect left = small.value().opaqueBounds();
            if (left.empty()) return Error{ErrorCode::InvalidArgument, "buildStrip: nothing is left of " + frameName(i) + " at this size"};
            fig = small.value().copy(left);
        }
        info.width = fig.width();
        info.height = fig.height();
        // The head: the middle of what the top 42% of the figure holds.
        const int headRows = std::max(1, fig.height() * 42 / 100);
        int first = -1, last = -1;
        for (int x = 0; x < fig.width() && opt.anchor == Anchor::Head; ++x)
            for (int y = 0; y < headRows; ++y)
                if (fig.pixel(x, y).a > 0) {
                    if (first < 0) first = x;
                    last = x;
                    break;
                }
        anchor2.push_back(first < 0 ? fig.width() : first + last + 1);
        out.frames.push_back(info);
        scaled.push_back(std::move(fig));
    }

    // Hold the head steady by what it shows. The middle of its outline is where the head is only
    // as long as the outline is the same in every frame, and a redrawn one is not.
    if (opt.anchor == Anchor::Head && opt.steadyHead && n >= 2) {
        const Image& ref = scaled.front();
        const int rows = std::max(1, ref.height() * 42 / 100);
        constexpr int kFar = 1 << 14;   // keeps the divisions below on one side of zero
        const int refLeft = (kFar - anchor2.front() + 1) / 2;
        for (int i = 1; i < n; ++i) {
            const Image& fig = scaled[static_cast<std::size_t>(i)];
            const int left = (kFar - anchor2[static_cast<std::size_t>(i)] + 1) / 2;
            // The share of the head (of the pixels either frame has there) that differs with the
            // frame moved dx to the right; up to two rows of bob are allowed for, and not applied.
            const auto differing = [&](int dx) {
                double least = 1.0;
                for (int dy = -2; dy <= 2; ++dy) {
                    long covered = 0, changed = 0;
                    for (int y = 0; y < rows; ++y)
                        for (int x = -2; x < ref.width() + 2; ++x) {
                            const int fx = x + refLeft - left - dx, fy = y + (fig.height() - ref.height()) + dy;
                            const bool inRef = x >= 0 && x < ref.width();
                            const bool inFig = fx >= 0 && fx < fig.width() && fy >= 0 && fy < fig.height();
                            const Rgba8 p = inRef ? ref.pixel(x, y) : Rgba8::transparent();
                            const Rgba8 q = inFig ? fig.pixel(fx, fy) : Rgba8::transparent();
                            if (p.a == 0 && q.a == 0) continue;
                            ++covered;
                            if ((p.a == 0) != (q.a == 0) || std::abs(int{p.r} - int{q.r}) > 64 || std::abs(int{p.g} - int{q.g}) > 64 ||
                                std::abs(int{p.b} - int{q.b}) > 64)
                                ++changed;
                        }
                    if (covered > 0) least = std::min(least, static_cast<double>(changed) / static_cast<double>(covered));
                }
                return least;
            };
            const double asPlaced = differing(0);
            int best = 0;
            double bestShare = asPlaced;
            for (const int dx : {-1, 1, -2, 2}) {
                const double share = differing(dx);
                if (share < bestShare) {
                    bestShare = share;
                    best = dx;
                }
            }
            if (best != 0 && bestShare <= asPlaced * 0.75 && asPlaced - bestShare >= 0.03) {
                anchor2[static_cast<std::size_t>(i)] -= 2 * best;
                out.frames[static_cast<std::size_t>(i)].steadied = best;
            }
        }
    }

    if (opt.colors > 0) {
        // One palette from all frames together, so a colour is the same colour in every frame.
        // The frames in a square grid: side by side, hundreds of them are wider than an image may be.
        int widest = 0;
        for (const Image& f : scaled) widest = std::max(widest, f.width());
        const int tall = tallestOf(scaled);
        const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
        const int rows = (n + columns - 1) / columns;
        if (std::int64_t{widest} * columns > Image::kMaxDimension || std::int64_t{tall} * rows > Image::kMaxDimension)
            return Error{ErrorCode::InvalidArgument, "buildStrip: the frames are too many or too large for a shared palette"};
        Image all(widest * columns, tall * rows);
        for (int i = 0; i < n; ++i) all.blit(scaled[static_cast<std::size_t>(i)], (i % columns) * widest, (i / columns) * tall);
        const Palette palette = extractPalette(all, static_cast<std::size_t>(opt.colors));
        for (Image& f : scaled) f = mapToPalette(f, palette);
    }

    // The other half of the cycle: every frame again, mirrored about its anchor.
    if (opt.mirrorHalf) {
        for (int i = 0; i < n; ++i) {
            const std::size_t at = static_cast<std::size_t>(i);
            scaled.push_back(flipHorizontal(scaled[at]));
            anchor2.push_back(2 * scaled[at].width() - anchor2[at]);
            StripFrame info = out.frames[at];
            info.mirrorOf = i;
            info.steadied = -info.steadied;
            out.frames.push_back(info);
        }
        n *= 2;
    }

    // The cell: the anchor on its middle column and room for the widest reach either side of it;
    // the feet `margin` pixels above its bottom edge. So every strip of a character has one pivot.
    int reach2 = 0;
    for (int i = 0; i < n; ++i) {
        const int a2 = anchor2[static_cast<std::size_t>(i)], w = scaled[static_cast<std::size_t>(i)].width();
        reach2 = std::max({reach2, a2, 2 * w - a2});
    }
    const int tallest = tallestOf(scaled);
    const int margin = std::max(0, opt.margin);
    out.cellWidth = opt.cellWidth > 0 ? opt.cellWidth : 2 * ((reach2 + 1) / 2) + 2 * margin;
    out.cellHeight = opt.cellHeight > 0 ? opt.cellHeight : tallest + 2 * margin;
    out.anchorColumn = out.cellWidth / 2;
    out.groundRow = out.cellHeight - 1 - margin;

    out.clip.name = opt.name;
    out.clip.loops = opt.loops;
    for (int i = 0; i < n; ++i) {
        StripFrame& info = out.frames[static_cast<std::size_t>(i)];
        info.x = (2 * out.anchorColumn - anchor2[static_cast<std::size_t>(i)] + 1) / 2;
        info.y = out.groundRow + 1 - info.height;
        if (info.x < 0 || info.x + info.width > out.cellWidth || info.y < 0)
            return Error{ErrorCode::InvalidArgument,
                         "buildStrip: " + frameName(i) + " is " + std::to_string(info.width) + " x " + std::to_string(info.height) +
                             " px at this scale and does not fit a " + std::to_string(out.cellWidth) + " x " + std::to_string(out.cellHeight) +
                             " cell (the anchor sits on the cell's middle column, the feet " + std::to_string(margin) +
                             " px above its bottom edge)"};
        Image cell(out.cellWidth, out.cellHeight);
        cell.blit(scaled[static_cast<std::size_t>(i)], info.x, info.y);
        out.clip.frames.push_back(std::move(cell));
        out.clip.durations.push_back(opt.frameMs);
    }
    // What the figure is, so that checkClip judges a walk of a two-legged
    // figure as a walk. From all frames: the first may have a foot in the air
    // and then looks like a body without legs (the first strip made straight
    // from generated pictures did, and no leg of it was checked).
    out.clip.body = motion::analyzeSubject(out.clip.frames.front()).body;
    std::vector<double> alike;
    for (const Image& cell : out.clip.frames) {
        if (motion::analyzeSubject(cell).body == motion::Body::Biped) out.clip.body = motion::Body::Biped;
        alike.push_back(headSymmetry(cell));
    }
    std::sort(alike.begin(), alike.end());
    out.headSymmetry = alike[alike.size() / 2];
    out.view = opt.view != View::Auto ? opt.view
               : out.headSymmetry >= kFrontSymmetry ? View::Front
               : out.headSymmetry <= kSideSymmetry ? View::Side
               : View::Undecided;
    // Told from where a walk is seen, it is a figure with legs: a run towards the viewer never
    // shows two feet apart, and its legs were left unchecked for that.
    const bool namedSteps = opt.name == "walk" || opt.name == "run" || opt.name == "sprint";
    if (namedSteps && opt.view != View::Auto) out.clip.body = motion::Body::Biped;
    out.clip.frontView = out.clip.body == motion::Body::Biped && out.view == View::Front;
    out.clip.redrawn = true;   // every frame is a drawing of its own
    // A walk whose legs cannot be checked says so, instead of passing.
    if (namedSteps) {
        if (out.clip.body != motion::Body::Biped)
            out.notes.push_back("No frame shows two feet apart, so the legs were not checked as a " + opt.name +
                                "'s. Say from where the figure is seen to have them checked (command line: --view front or --view side).");
        else if (out.view == View::Undecided)
            out.notes.push_back("Whether the figure is seen from the front or from the side could not be told (its head is " +
                                std::to_string(static_cast<int>(std::lround(out.headSymmetry * 100))) +
                                "% alike left and right), so the check for one leg stepping twice was left out. Say which "
                                "(command line: --view front or --view side).");
    }
    out.anchor = opt.anchor;
    return out;
}

Result<StripResult> framesToStrip(const std::vector<Image>& pictures, const CutOptions& cut, const StripOptions& strip) {
    if (pictures.empty()) return Error{ErrorCode::InvalidArgument, "framesToStrip: no frames"};
    const CutOptions& c = cut;
    std::vector<Image> figures;
    std::vector<CutResult> cuts;
    for (std::size_t i = 0; i < pictures.size(); ++i) {
        auto res = cutBackground(pictures[i], c);
        if (!res) {
            std::string why = res.error().message;
            if (const std::string prefix = "cutBackground: "; why.rfind(prefix, 0) == 0) why.erase(0, prefix.size());
            return Error{res.error().code, "framesToStrip: frame " + std::to_string(i + 1) + ": " + why};
        }
        figures.push_back(std::move(res.value().image));
        res.value().image = Image();
        cuts.push_back(std::move(res).value());
    }
    auto built = buildStrip(figures, strip);
    if (!built) return built;
    StripResult& out = built.value();
    int withPatches = 0, most = 0;
    std::size_t mostFrame = 0;
    std::string atEdge;   // the frames whose figure touches its picture's edge, as "2, 4"
    int withShadow = 0, mostShadow = 0;
    std::size_t mostShadowFrame = 0;
    for (std::size_t i = 0; i < cuts.size(); ++i) {
        StripFrame& f = out.frames[i];
        f.background = cuts[i].background;
        f.tolerance = cuts[i].tolerance;
        f.specksRemoved = cuts[i].specksRemoved;
        f.enclosedPatches = cuts[i].enclosedPatches;
        f.enclosedPixels = cuts[i].enclosedPixels;
        f.alreadyTransparent = cuts[i].alreadyTransparent;
        f.touchesEdge = cuts[i].touchesEdge;
        f.shadowPixels = cuts[i].shadowPixels;
        if (cuts[i].shadowPixels > 0) {
            ++withShadow;
            if (cuts[i].shadowPixels > mostShadow) {
                mostShadow = cuts[i].shadowPixels;
                mostShadowFrame = i;
            }
        }
        if (cuts[i].touchesEdge) atEdge += (atEdge.empty() ? "" : ", ") + std::to_string(i + 1);
        if (cuts[i].enclosedPatches == 0) continue;
        ++withPatches;
        if (cuts[i].enclosedPixels > most) {
            most = cuts[i].enclosedPixels;
            mostFrame = i;
        }
    }
    // Mirrored frames: what the cut found in the pictures they mirror.
    for (std::size_t i = cuts.size(); i < out.frames.size(); ++i) {
        StripFrame& f = out.frames[i];
        if (f.mirrorOf < 0 || static_cast<std::size_t>(f.mirrorOf) >= cuts.size()) continue;
        const StripFrame& from = out.frames[static_cast<std::size_t>(f.mirrorOf)];
        f.background = from.background;
        f.tolerance = from.tolerance;
        f.specksRemoved = from.specksRemoved;
        f.enclosedPatches = from.enclosedPatches;
        f.enclosedPixels = from.enclosedPixels;
        f.alreadyTransparent = from.alreadyTransparent;
        f.touchesEdge = from.touchesEdge;
        f.shadowPixels = from.shadowPixels;
    }
    // A gap and a drawn part of the background's colour look the same: say that it was left in
    // rather than guess (docs/research/walk-animation-failure-2026-11.md, fix 4).
    if (withPatches > 0 && !c.key)
        out.notes.push_back("In " + std::to_string(withPatches) + " of " + std::to_string(cuts.size()) +
                            " frames the background colour also lies inside the figure and was left in (up to " + std::to_string(most) +
                            " px, in frame " + std::to_string(mostFrame + 1) +
                            "). If the figure does not use that colour, cut the frames with the background as a key colour (command line: --key).");
    if (withShadow > 0 && !c.shadow)
        out.notes.push_back("In " + std::to_string(withShadow) + " of " + std::to_string(cuts.size()) +
                            " frames what looks like a drawn shadow was left in (up to " + std::to_string(mostShadow) + " px, in frame " +
                            std::to_string(mostShadowFrame + 1) +
                            "): a darker shade of the background beside the figure. It can be removed (command line: --shadow).");
    // Feet cut off by the picture's edge stand on the ground line as if they were whole.
    if (!atEdge.empty())
        out.notes.push_back(std::string("In frame") + (atEdge.find(',') == std::string::npos ? " " : "s ") + atEdge +
                            " the figure touches the edge of its picture: it may be cut off there.");
    return built;
}

Result<StripFiles> writeStrip(const StripResult& strip, const std::filesystem::path& folder, const std::string& name,
                              const std::vector<std::string>& sources, bool overwrite) {
    namespace fs = std::filesystem;
    using nlohmann::json;
    const motion::Clip& c = strip.clip;
    if (c.frames.empty()) return Error{ErrorCode::InvalidArgument, "writeStrip: the strip has no frames"};
    if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\:") != std::string::npos)
        return Error{ErrorCode::InvalidArgument, "writeStrip: the name is a file name without a folder"};
    const std::int64_t width = std::int64_t{strip.cellWidth} * static_cast<std::int64_t>(c.frames.size());
    if (width > Image::kMaxDimension)
        return Error{ErrorCode::InvalidArgument, "writeStrip: the strip would be " + std::to_string(width) + " px wide and an image holds " +
                                                     std::to_string(Image::kMaxDimension) + ": use fewer frames, a smaller height or a narrower cell"};
    std::error_code ec;
    fs::create_directories(folder, ec);
    StripFiles out{folder / (name + ".png"), folder / (name + ".gif"), folder / (name + ".json"), {}};
    if (!overwrite)
        for (const fs::path* p : {&out.png, &out.gif, &out.json})
            if (fs::exists(*p, ec)) return Error{ErrorCode::IoError, p->string() + " already exists"};

    Image sheet(static_cast<int>(width), strip.cellHeight);
    std::vector<AnimFrame> anim;
    for (std::size_t i = 0; i < c.frames.size(); ++i) {
        sheet.blit(c.frames[i], static_cast<int>(i) * strip.cellWidth, 0);
        anim.push_back({c.frames[i], c.durations[i]});
    }
    if (auto st = writePng(sheet, out.png); !st) return st.error();
    // A GIF to watch: a strip shows that each frame is clean, only playback shows how it moves.
    auto bytes = encodeGif(anim, c.loops ? 0 : 1);
    if (!bytes) return bytes.error();
    if (auto st = writeFileAtomic(out.gif, bytes.value()); !st) return st.error();

    const motion::ClipCheck chk = motion::checkClip(c);
    json list = json::array();
    for (std::size_t i = 0; i < strip.frames.size(); ++i) {
        const StripFrame& f = strip.frames[i];
        // A mirrored frame names the picture it is the mirror image of.
        const std::size_t from = f.mirrorOf >= 0 ? static_cast<std::size_t>(f.mirrorOf) : i;
        list.push_back({{"file", from < sources.size() ? json(sources[from]) : json(nullptr)},
                        {"mirrorOf", f.mirrorOf >= 0 ? json(f.mirrorOf) : json(nullptr)},
                        {"steadied", f.steadied},
                        {"bounds", {f.source.x, f.source.y, f.source.w, f.source.h}},
                        {"scale", f.scale},
                        {"width", f.width},
                        {"height", f.height},
                        {"x", f.x},
                        {"y", f.y},
                        {"background", f.alreadyTransparent ? json(nullptr) : json(f.background.toHex(false))},
                        {"tolerance", f.tolerance},
                        {"specksRemoved", f.specksRemoved},
                        {"enclosedPatches", f.enclosedPatches},
                        {"enclosedPixels", f.enclosedPixels},
                        {"shadowPixels", f.shadowPixels},
                        {"touchesEdge", f.touchesEdge}});
    }
    const json doc{{"name", name},
                   {"action", motion::actionFromKey(c.name) ? json(c.name) : json(nullptr)},
                   {"body", motion::toString(c.body)},
                   {"frames", c.frames.size()},
                   {"frameWidth", strip.cellWidth},
                   {"frameHeight", strip.cellHeight},
                   {"durations", c.durations},
                   {"loop", c.loops},
                   {"image", out.png.filename().string()},
                   {"preview", out.gif.filename().string()},
                   {"groundRow", strip.groundRow},
                   {"anchorColumn", strip.anchorColumn},
                   {"anchor", strip.anchor == Anchor::Head ? "head" : "centre"},
                   {"sources", list},
                   {"notes", strip.notes},
                   {"view", strip.view == View::Front ? "front" : strip.view == View::Side ? "side" : "undecided"},
                   {"headSymmetry", strip.headSymmetry},
                   {"check",
                    {{"maxAreaChange", chk.maxAreaChange},
                     {"minNeighbourIoU", chk.minNeighbourIoU},
                     {"loopIoU", chk.loopIoU},
                     {"flicker", chk.flicker},
                     {"floatingFrames", chk.floatingFrames},
                     {"legChange", chk.legChange},
                     {"sameLegSteps", chk.sameLegSteps},
                     {"heldFrames", chk.heldFrames},
                     {"issues", chk.issues}}}};
    out.jsonText = doc.dump(2);
    if (auto st = writeFileAtomic(out.json, std::vector<std::uint8_t>(out.jsonText.begin(), out.jsonText.end())); !st) return st.error();
    return out;
}

Result<Document> stripOnDocument(const StripResult& strip, const std::string& tag, const Document* onto) {
    const motion::Clip& c = strip.clip;
    if (c.frames.empty()) return Error{ErrorCode::InvalidArgument, "stripOnDocument: the strip has no frames"};
    if (tag.empty()) return Error{ErrorCode::InvalidArgument, "stripOnDocument: the strip needs a tag name"};
    const char* const kLayerName = "Frames";
    LayerId layer = kNoLayer;
    int first = 0;
    auto made = onto ? Result<Document>(*onto) : Document::create(strip.cellWidth, strip.cellHeight);
    if (!made) return made.error();
    Document doc = std::move(made).value();
    if (onto) {
        if (doc.width() != strip.cellWidth || doc.height() != strip.cellHeight)
            return Error{ErrorCode::InvalidArgument,
                         "stripOnDocument: the document is " + std::to_string(doc.width()) + " x " + std::to_string(doc.height()) +
                             " and the strip's cell is " + std::to_string(strip.cellWidth) + " x " + std::to_string(strip.cellHeight) +
                             ": build the strip with the document's cell"};
        for (const AnimationTag& t : doc.tags())
            if (t.name == tag) return Error{ErrorCode::InvalidArgument, "stripOnDocument: the document already has a tag '" + tag + "'"};
        if (doc.frameCount() + static_cast<int>(c.frames.size()) > Document::kMaxFrames)
            return Error{ErrorCode::InvalidArgument, "stripOnDocument: the document would have more frames than it holds"};
        first = doc.frameCount();
        for (const Layer& l : doc.layers())
            if (l.kind == LayerKind::Raster && l.name == kLayerName) layer = l.id;
    }
    if (layer == kNoLayer) {
        auto added = doc.addLayer(kLayerName);
        if (!added) return added.error();
        layer = added.value();
    }
    for (std::size_t i = 0; i < c.frames.size(); ++i) {
        const int frame = first + static_cast<int>(i);
        const int ms = i < c.durations.size() ? c.durations[i] : 100;
        if (frame == 0) {   // a new document has its first frame already
            if (auto st = doc.setFrameDuration(0, ms); !st) return st.error();
        } else if (auto f = doc.insertFrame(frame, ms); !f) {
            return f.error();
        }
        const IntRect b = c.frames[i].opaqueBounds();
        if (b.empty()) continue;
        if (auto st = doc.setCel(layer, frame, Cel{c.frames[i].copy(b), b.x, b.y}); !st) return st.error();
    }
    AnimationTag t;
    t.name = tag;
    t.fromFrame = first;
    t.toFrame = first + static_cast<int>(c.frames.size()) - 1;
    t.repeat = c.loops ? 0 : 1;
    if (auto st = doc.addTag(std::move(t)); !st) return st.error();
    return doc;
}

Result<CutOut> cutOut(const Image& picture, const CutOptions& cut, int height) {
    if (height < 0) return Error{ErrorCode::InvalidArgument, "cutOut: the height cannot be negative"};
    const CutOptions& c = cut;
    auto res = cutBackground(picture, c);
    if (!res) {
        std::string why = res.error().message;
        if (const std::string prefix = "cutBackground: "; why.rfind(prefix, 0) == 0) why.erase(0, prefix.size());
        return Error{res.error().code, "cutOut: " + why};
    }
    CutOut out;
    out.cut = std::move(res).value();
    const IntRect b = out.cut.bounds;
    out.image = out.cut.image.copy(b);
    if (height > 0) {
        if (b.h < height)
            return Error{ErrorCode::InvalidArgument, "cutOut: the subject is " + std::to_string(b.h) + " px tall and would have to be enlarged to reach " +
                                                         std::to_string(height) + " px; pictures are only reduced"};
        out.scale = static_cast<double>(height) / static_cast<double>(b.h);
        auto small = reduceArea(out.image, std::max(1, static_cast<int>(std::lround(b.w * out.scale))), height);
        if (!small) return small.error();
        const IntRect left = small.value().opaqueBounds();
        if (left.empty()) return Error{ErrorCode::InvalidArgument, "cutOut: nothing is left of the subject at this size"};
        out.image = small.value().copy(left);
    }
    if (out.cut.touchesEdge) out.notes.push_back("The subject touches the edge of the picture: it may be cut off there.");
    if (out.cut.shadowPixels > 0 && !c.shadow)
        out.notes.push_back("What looks like a drawn shadow was left in (" + std::to_string(out.cut.shadowPixels) +
                            " px): a darker shade of the background beside the subject. It can be removed (command line: --shadow).");
    if (out.cut.enclosedPatches > 0 && !c.key)
        out.notes.push_back("The background colour also lies inside the subject and was left in (" + std::to_string(out.cut.enclosedPatches) +
                            (out.cut.enclosedPatches == 1 ? " area, " : " areas, ") + std::to_string(out.cut.enclosedPixels) +
                            " px). If the subject does not use that colour, cut it with the background as a key colour (command line: --key).");
    return out;
}

} // namespace acestudio::frames
