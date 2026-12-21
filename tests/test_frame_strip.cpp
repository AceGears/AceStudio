// Generated frames to a sprite strip (FrameStrip.h): the flat-background
// cut-out, the area reduction and the alignment of frames into one strip.
// The pictures here are drawn by the tests; the rules were worked out on
// real generated pictures (docs/research/frames-to-strip-2026-12.md).

#include "acestudio/core/FrameStrip.h"

#include "TestSupport.h"
#include "acestudio/core/AnimCodec.h"
#include "acestudio/core/FileUtil.h"
#include "acestudio/core/PngCodec.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <set>
#include <vector>

using namespace acestudio;
using namespace acestudio::frames;

namespace {

const Rgba8 kGrey{175, 176, 179, 255};    // a studio-grey background, as generated props have
const Rgba8 kBlack{1, 1, 1, 255};         // a black background, as generated characters have
const Rgba8 kOutline{30, 20, 20, 255};
const Rgba8 kRed{200, 40, 40, 255};

std::uint8_t channel(int v) { return static_cast<std::uint8_t>(std::clamp(v, 0, 255)); }

// A background that is flat but not perfectly so: every channel wanders by up
// to `noise` around `bg` in a fixed pattern, as a generated background does.
Image backdrop(int w, int h, Rgba8 bg, int noise) {
    Image img(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int d = noise > 0 ? (x * 7 + y * 13) % (2 * noise + 1) - noise : 0;
            img.setPixel(x, y, Rgba8{channel(bg.r + d), channel(bg.g + d), channel(bg.b + d), 255});
        }
    return img;
}

// Pixels of `cut` that are not what they should be: transparent outside
// `subject`, exactly the source's pixel inside it.
int wrongPixels(const Image& cut, const Image& source, const IntRect& subject) {
    int wrong = 0;
    for (int y = 0; y < source.height(); ++y)
        for (int x = 0; x < source.width(); ++x) {
            const bool inside = x >= subject.x && x < subject.x + subject.w && y >= subject.y && y < subject.y + subject.h;
            const Rgba8 p = cut.pixel(x, y);
            if (inside ? p != source.pixel(x, y) : p.a != 0) ++wrong;
        }
    return wrong;
}

} // namespace

TEST_CASE("A flat background is cut away and the subject keeps its pixels", "[framestrip][cut]") {
    Image img = backdrop(64, 64, kGrey, 1);
    img.fillRect({20, 16, 24, 32}, kOutline);
    img.fillRect({22, 18, 20, 28}, kRed);
    auto res = cutBackground(img);
    REQUIRE(res);
    const CutResult& r = res.value();
    CHECK_FALSE(r.alreadyTransparent);
    CHECK(r.background == kGrey);
    CHECK(r.image.width() == 64);
    CHECK(r.image.height() == 64);
    CHECK(wrongPixels(r.image, img, {20, 16, 24, 32}) == 0);
    CHECK(r.bounds == IntRect{20, 16, 24, 32});
    CHECK(r.pieces == 1);
    CHECK(r.specksRemoved == 0);
    CHECK(r.enclosedPatches == 0);
}

// docs/research/walk-animation-failure-2026-11.md, finding 6: on a black
// background the outlines are nearly the background colour, and a cutter
// with a fixed tolerance eats them.
TEST_CASE("An outline close to the background colour is kept", "[framestrip][cut]") {
    const Rgba8 darkOutline{14, 13, 15, 255};
    Image img = backdrop(64, 64, kBlack, 1);
    img.fillRect({20, 16, 24, 32}, darkOutline);
    img.fillRect({23, 19, 18, 26}, kRed);
    auto res = cutBackground(img);
    REQUIRE(res);
    const CutResult& r = res.value();
    CHECK(r.background == kBlack);
    // The background wanders by 1 around its colour: the tolerance follows that, not a fixed 24.
    CHECK(r.tolerance == 3);
    CHECK(r.image.pixel(20, 16) == darkOutline);
    CHECK(r.image.pixel(43, 47) == darkOutline);
    CHECK(wrongPixels(r.image, img, {20, 16, 24, 32}) == 0);
    CHECK(r.bounds == IntRect{20, 16, 24, 32});
}

// Found on generated characters: a black shirt behind a hairline gap in the
// outline drained away, because the border flood found the gap.
TEST_CASE("A hairline gap in the outline does not drain a part of the figure", "[framestrip][cut]") {
    const Rgba8 darkOutline{14, 13, 15, 255};
    const Image black = backdrop(96, 96, kBlack, 1);
    Image img = black;
    img.fillRect({24, 16, 48, 64}, darkOutline);
    img.fillRect({27, 19, 42, 58}, kRed);
    // The shirt: 20 x 20 of the background's own colour and noise...
    for (int y = 40; y < 60; ++y)
        for (int x = 38; x < 58; ++x) img.setPixel(x, y, black.pixel(x, y));
    // ...and a gap one pixel wide from the figure's left edge to the shirt.
    for (int x = 24; x < 38; ++x) img.setPixel(x, 50, black.pixel(x, 50));
    auto res = cutBackground(img);
    REQUIRE(res);
    CHECK(wrongPixels(res.value().image, img, {24, 16, 48, 64}) == 0);
    CHECK(res.value().image.pixel(48, 50) == black.pixel(48, 50));   // the shirt, as drawn
    CHECK(res.value().bounds == IntRect{24, 16, 48, 64});
}

namespace {

const Rgba8 kWood{120, 80, 50, 255};

// A fence on studio grey: two posts and two rails that enclose 48 x 12 = 576
// pixels of the background.
Image fenceOn(const Image& grey) {
    Image img = grey;
    img.fillRect({16, 12, 8, 40}, kWood);
    img.fillRect({72, 12, 8, 40}, kWood);
    img.fillRect({16, 20, 64, 6}, kWood);
    img.fillRect({16, 38, 64, 6}, kWood);
    return img;
}

} // namespace

// Found on generated props: grey trapped between fence rails and under a
// well's roof. It is the same colour as a black shirt on black, so it is not
// cut out unasked; it is counted, so that the caller can say so.
TEST_CASE("Patches of the background colour inside the subject stay and are counted", "[framestrip][cut]") {
    const Image grey = backdrop(96, 64, kGrey, 1);
    const Image img = fenceOn(grey);
    auto res = cutBackground(img);
    REQUIRE(res);
    const CutResult& r = res.value();
    CHECK(r.image.pixel(48, 30) == grey.pixel(48, 30));   // between the rails: stays
    CHECK(r.image.pixel(48, 15).a == 0);                  // above the upper rail: open to the border
    CHECK(r.image.pixel(48, 48).a == 0);                  // below the lower rail
    CHECK(r.enclosedPatches == 1);
    CHECK(r.enclosedPixels == 576);
    CHECK(r.bounds == IntRect{16, 12, 64, 40});
}

TEST_CASE("A key-colour background is cut out wherever it shows", "[framestrip][cut]") {
    const Image grey = backdrop(96, 64, kGrey, 1);
    Image img = fenceOn(grey);
    // A knot hole of three pixels in the left post: the background's colour, too small to be a gap.
    for (int y = 30; y < 33; ++y) img.setPixel(19, y, grey.pixel(19, y));
    // A slit one pixel wide down the right post, open at the top.
    for (int y = 12; y < 30; ++y) img.setPixel(76, y, grey.pixel(76, y));
    CutOptions o;
    o.key = true;
    auto res = cutBackground(img, o);
    REQUIRE(res);
    const CutResult& r = res.value();
    CHECK(r.image.pixel(48, 30).a == 0);                  // between the rails: cut out
    CHECK(r.image.pixel(24, 26).a == 0);                  // its corners too
    CHECK(r.image.pixel(71, 37).a == 0);
    CHECK(r.enclosedPatches == 1);
    CHECK(r.enclosedPixels == 576);
    CHECK(r.image.pixel(19, 31) == grey.pixel(19, 31));   // the knot hole stays
    CHECK(r.image.pixel(76, 20).a == 0);                  // the slit is background
    CHECK(r.image.pixel(75, 20) == kWood);
    CHECK(r.bounds == IntRect{16, 12, 64, 40});
}

// A generated well on grey: a drawn shadow beside it, a gap under its roof,
// and light stone that is close to the background's grey but is not it.
TEST_CASE("A larger tolerance removes a drawn shadow, and a patch that only resembles the background stays",
          "[framestrip][cut]") {
    const Image grey = backdrop(96, 96, kGrey, 1);
    const Rgba8 shadow{158, 159, 162, 255}, stone{160, 161, 164, 255};
    Image img = grey;
    img.fillRect({24, 16, 48, 60}, kOutline);
    img.fillRect({28, 20, 16, 16}, stone);                      // light stone, enclosed
    for (int y = 44; y < 60; ++y)                               // the gap under the roof, enclosed
        for (int x = 32; x < 64; ++x) img.setPixel(x, y, grey.pixel(x, y));
    img.fillRect({72, 66, 16, 10}, shadow);                     // the shadow, beside the well
    SECTION("the measured tolerance leaves the shadow") {
        auto res = cutBackground(img);
        REQUIRE(res);
        CHECK(res.value().image.pixel(80, 70) == shadow);
        CHECK(res.value().enclosedPatches == 1);                // the gap; the stone is not background
        CHECK(res.value().enclosedPixels == 512);
    }
    SECTION("tolerance 24 with a key colour") {
        CutOptions o;
        o.tolerance = 24;
        o.key = true;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        const CutResult& r = res.value();
        CHECK(r.tolerance == 24);
        CHECK(r.image.pixel(80, 70).a == 0);                    // the shadow goes
        CHECK(r.image.pixel(48, 50).a == 0);                    // the gap goes
        CHECK(r.image.pixel(36, 28) == stone);                  // the stone stays
        CHECK(r.enclosedPatches == 1);
        CHECK(r.enclosedPixels == 512);
        CHECK(r.bounds == IntRect{24, 16, 48, 60});
    }
}

// Measured on 142 generated pictures: real detached parts (petals around a
// creature) were 0.39% of the main piece and more, stray specks 0.18% and less.
TEST_CASE("Specks are dropped and a detached part stays", "[framestrip][cut]") {
    Image img = backdrop(128, 96, kGrey, 1);
    img.fillRect({20, 20, 40, 40}, kRed);       // the body, 1600 px
    img.fillRect({80, 30, 4, 4}, kRed);         // a detached part, 1% of the body
    img.fillRect({100, 70, 1, 3}, kOutline);    // a speck, under 1/400 of the body
    SECTION("by default") {
        auto res = cutBackground(img);
        REQUIRE(res);
        const CutResult& r = res.value();
        CHECK(r.image.pixel(81, 31) == kRed);
        CHECK(r.image.pixel(100, 71).a == 0);
        CHECK(r.pieces == 2);
        CHECK(r.specksRemoved == 1);
        CHECK(r.bounds == IntRect{20, 20, 64, 40});
    }
    SECTION("only the largest piece") {
        CutOptions o;
        o.largestOnly = true;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        const CutResult& r = res.value();
        CHECK(r.image.pixel(81, 31).a == 0);
        CHECK(r.image.pixel(100, 71).a == 0);
        CHECK(r.image.pixel(40, 40) == kRed);
        CHECK(r.pieces == 1);
        CHECK(r.specksRemoved == 2);
        CHECK(r.bounds == IntRect{20, 20, 40, 40});
    }
}

TEST_CASE("A picture whose background is already transparent is returned as it is", "[framestrip][cut]") {
    // A black outline on a transparent canvas: black is also what the transparent pixels hold.
    Image img(48, 48);
    img.fillRect({12, 10, 24, 28}, Rgba8{0, 0, 0, 255});
    img.fillRect({14, 12, 20, 24}, kRed);
    auto res = cutBackground(img);
    REQUIRE(res);
    CHECK(res.value().alreadyTransparent);
    CHECK(res.value().image == img);
    CHECK(res.value().bounds == IntRect{12, 10, 24, 28});
    CHECK(res.value().pieces == 1);
}

TEST_CASE("A picture without a flat background around it is refused", "[framestrip][cut]") {
    // A painted scene to the border: four unlike colours in turn.
    const Rgba8 colours[4] = {{40, 120, 60, 255}, {150, 110, 70, 255}, {90, 140, 200, 255}, {220, 210, 160, 255}};
    Image img(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) img.setPixel(x, y, colours[(x / 3 + y / 5) % 4]);
    auto res = cutBackground(img);
    REQUIRE_FALSE(res);
    CHECK(res.error().code == ErrorCode::InvalidArgument);
    CHECK(res.error().message.find("no flat background") != std::string::npos);
}

TEST_CASE("A picture that is all background is refused", "[framestrip][cut]") {
    auto res = cutBackground(backdrop(64, 64, kGrey, 1));
    REQUIRE_FALSE(res);
    CHECK(res.error().code == ErrorCode::InvalidArgument);
    CHECK(res.error().message.find("nothing but background") != std::string::npos);
}

// A generator blends the subject's edge into the background over a pixel or
// two. Left in, that rim shows as a halo once the picture is reduced (seen on
// generated props on grey).
TEST_CASE("The soft edge is trimmed to the asked depth", "[framestrip][cut]") {
    const Rgba8 outerRim{165, 166, 169, 255};   // 10 from the background
    const Rgba8 innerRim{150, 151, 154, 255};   // 25 from it: not close, but a mix of it and the outline behind
    Image img = backdrop(64, 64, kGrey, 1);
    img.fillRect({16, 16, 32, 32}, outerRim);
    img.fillRect({17, 17, 30, 30}, innerRim);
    img.fillRect({18, 18, 28, 28}, kOutline);
    img.fillRect({20, 20, 24, 24}, kRed);
    SECTION("with the trim turned off, the rim belongs to the cut-out") {
        CutOptions o;
        o.edge = 0;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        CHECK(res.value().image.pixel(16, 30) == outerRim);
        CHECK(res.value().bounds == IntRect{16, 16, 32, 32});
    }
    // A rim all around the subject is what a generator leaves: trimmed without being asked,
    // whether or not the picture is reduced afterwards (unreduced props kept a pale rim).
    SECTION("unasked, a rim that runs around the subject is trimmed two pixels deep") {
        auto res = cutBackground(img);
        REQUIRE(res);
        CHECK(res.value().image.pixel(16, 30).a == 0);
        CHECK(res.value().image.pixel(17, 30).a == 0);
        CHECK(res.value().image.pixel(18, 30) == kOutline);
        CHECK(res.value().bounds == IntRect{18, 18, 28, 28});
    }
    SECTION("trimmed one deep, the second ring stays; the outline stays at any depth") {
        CutOptions o;
        o.edge = 1;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        CHECK(res.value().image.pixel(16, 30).a == 0);
        CHECK(res.value().image.pixel(17, 30) == innerRim);
        CHECK(res.value().bounds == IntRect{17, 17, 30, 30});
        o.edge = 6;
        auto deep = cutBackground(img, o);
        REQUIRE(deep);
        CHECK(deep.value().image.pixel(18, 30) == kOutline);
        CHECK(deep.value().bounds == IntRect{18, 18, 28, 28});
    }
}

TEST_CASE("Hard-edged art is not trimmed unasked", "[framestrip][cut]") {
    // Pixel art on grey: one pale edge (its top, a fifth of its outline) is close to the
    // background colour. That is the art's colour, not a blended rim.
    const Rgba8 pale{165, 166, 169, 255};
    Image img = backdrop(64, 64, kGrey, 1);
    img.fillRect({16, 16, 24, 32}, kRed);
    img.fillRect({16, 16, 24, 2}, pale);
    auto res = cutBackground(img);
    REQUIRE(res);
    CHECK(res.value().image.pixel(20, 16) == pale);
    CHECK(res.value().bounds == IntRect{16, 16, 24, 32});
}

// The first pictures on white and on a key colour (2026-12-20, a knight with a
// black outline) kept a hairline around the figure: one pixel that is neither
// the background's colour nor the outline's but a mix of the two (on white 34%
// of the boundary was within 24 of the background, 69% within 96; on magenta 4%
// and 51%). Close to the background's colour it is not, so it stayed.
TEST_CASE("A rim that is a mix of the background and the outline behind it is trimmed", "[framestrip][cut]") {
    const Rgba8 ink{12, 12, 14, 255}, fill{60, 150, 70, 255};
    const auto mix = [](Rgba8 a, Rgba8 b, int ofB) {   // ofB in percent
        const auto ch = [&](int x, int y) { return static_cast<std::uint8_t>((x * (100 - ofB) + y * ofB) / 100); };
        return Rgba8{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), 255};
    };
    const auto drawn = [&](Rgba8 bg) {
        Image img = backdrop(96, 96, bg, 1);
        img.fillRect({23, 23, 50, 50}, mix(bg, ink, 45));    // the mixed ring, one pixel wide
        img.fillRect({24, 24, 48, 48}, ink);                 // the outline, two pixels
        img.fillRect({26, 26, 44, 44}, fill);
        return img;
    };
    for (const Rgba8 bg : {Rgba8{253, 255, 254, 255}, Rgba8{199, 4, 126, 255}}) {
        CAPTURE(int{bg.r}, int{bg.g}, int{bg.b});
        auto res = cutBackground(drawn(bg));
        REQUIRE(res);
        CHECK(res.value().bounds == IntRect{24, 24, 48, 48});      // the ring is gone, the outline whole
        CHECK(res.value().image.pixel(24, 40) == ink);
        CHECK(res.value().image.pixel(25, 40) == ink);
        CHECK(res.value().image.pixel(23, 40).a == 0);
        // With the trim turned off it stays.
        CutOptions off;
        off.edge = 0;
        auto kept = cutBackground(drawn(bg), off);
        REQUIRE(kept);
        CHECK(kept.value().bounds == IntRect{23, 23, 50, 50});
    }
}

TEST_CASE("A figure's own edge colours are not taken for a mix", "[framestrip][cut]") {
    // No outline: the fill meets the white directly, and a darker band lies inside it. The
    // fill is not between the white and the band (it is the lighter of the two by far).
    const Rgba8 white{253, 255, 254, 255}, fill{60, 150, 70, 255}, band{30, 60, 35, 255};
    Image img = backdrop(96, 96, white, 1);
    img.fillRect({24, 24, 48, 48}, fill);
    img.fillRect({25, 25, 46, 46}, band);
    img.fillRect({30, 30, 36, 36}, fill);
    auto res = cutBackground(img);
    REQUIRE(res);
    CHECK(res.value().bounds == IntRect{24, 24, 48, 48});
    CHECK(res.value().image.pixel(24, 40) == fill);
}

TEST_CASE("The soft-edge trim takes no more than its depth from a part that is close to the background colour",
          "[framestrip][cut]") {
    const Rgba8 stone{163, 164, 167, 255};      // 12 from the background, ten pixels thick
    Image img = backdrop(64, 64, kGrey, 1);
    img.fillRect({16, 16, 32, 32}, stone);
    img.fillRect({26, 26, 12, 12}, kRed);
    CutOptions o;
    o.edge = 2;
    auto res = cutBackground(img, o);
    REQUIRE(res);
    CHECK(res.value().image.pixel(17, 30).a == 0);
    CHECK(res.value().image.pixel(18, 30) == stone);
    CHECK(res.value().image.pixel(18, 18) == stone);
    CHECK(res.value().bounds == IntRect{18, 18, 28, 28});
}

TEST_CASE("Transparent pixels of an opaque picture are background", "[framestrip][cut]") {
    Image img = backdrop(64, 64, kGrey, 1);
    img.fillRect({20, 20, 24, 24}, kRed);
    // An erased stripe: transparent, but still holding a colour unlike the background.
    for (int y = 50; y < 54; ++y)
        for (int x = 0; x < 64; ++x) img.setPixel(x, y, Rgba8{255, 0, 255, 0});
    CutOptions o;
    o.largestOnly = true;
    auto res = cutBackground(img, o);
    REQUIRE(res);
    CHECK(res.value().pieces == 1);
    CHECK(res.value().specksRemoved == 0);
    CHECK(res.value().image.pixel(30, 30) == kRed);
    CHECK(res.value().bounds == IntRect{20, 20, 24, 24});
}

TEST_CASE("Reducing averages the opaque pixels of each block and ignores the transparent ones", "[framestrip][reduce]") {
    Image img(4, 4);
    img.setPixel(0, 0, Rgba8{10, 20, 30, 255});
    img.setPixel(1, 0, Rgba8{30, 40, 50, 255});
    img.setPixel(0, 1, Rgba8{50, 60, 70, 255});
    img.setPixel(1, 1, Rgba8{70, 80, 90, 255});
    // Half covered: two red pixels beside two transparent ones that still hold white.
    img.setPixel(2, 0, kRed);
    img.setPixel(3, 0, Rgba8{255, 255, 255, 0});
    img.setPixel(2, 1, kRed);
    img.setPixel(3, 1, Rgba8{255, 255, 255, 0});
    // A quarter covered.
    img.setPixel(0, 2, kRed);
    auto res = reduceArea(img, 2, 2);
    REQUIRE(res);
    const Image& out = res.value();
    REQUIRE(out.width() == 2);
    REQUIRE(out.height() == 2);
    CHECK(out.pixel(0, 0) == Rgba8{40, 50, 60, 255});
    CHECK(out.pixel(1, 0) == kRed);                       // not washed out by the white underneath
    CHECK(out.pixel(0, 1) == Rgba8::transparent());       // under half: gone
    CHECK(out.pixel(1, 1) == Rgba8::transparent());
}

TEST_CASE("Reducing to a size that does not divide evenly weighs each pixel by its share", "[framestrip][reduce]") {
    Image img(3, 1);
    img.setPixel(0, 0, Rgba8{0, 0, 0, 255});
    img.setPixel(1, 0, Rgba8{90, 90, 90, 255});
    img.setPixel(2, 0, Rgba8{180, 180, 180, 255});
    auto res = reduceArea(img, 2, 1);
    REQUIRE(res);
    // Each result pixel covers one and a half source pixels: (0 + 90/2) / 1.5 and (90/2 + 180) / 1.5.
    CHECK(res.value().pixel(0, 0) == Rgba8{30, 30, 30, 255});
    CHECK(res.value().pixel(1, 0) == Rgba8{150, 150, 150, 255});
}

TEST_CASE("Reducing refuses to enlarge", "[framestrip][reduce]") {
    const Image img(8, 8, kRed);
    CHECK_FALSE(reduceArea(img, 9, 8));
    CHECK_FALSE(reduceArea(img, 8, 0));
    auto same = reduceArea(img, 8, 8);
    REQUIRE(same);
    CHECK(same.value() == img);
}

namespace {

const Rgba8 kSkin{230, 180, 140, 255}, kCloth{90, 60, 140, 255}, kLeg{40, 60, 200, 255};

// A figure on a transparent canvas, in units of `u` pixels: a head 4 x 7 (the
// top 42% of the figure and more), a body 8 x 4 and two legs 3 x `legs`; 8
// wide and 11 + legs tall. `reach` adds an arm that many units long on the
// right, below the head.
Image figure(int canvasW, int canvasH, int x, int y, int u, int reach = 0, int legs = 5) {
    Image img(canvasW, canvasH);
    img.fillRect({x + 2 * u, y, 4 * u, 7 * u}, kSkin);
    img.fillRect({x, y + 7 * u, 8 * u, 4 * u}, kCloth);
    img.fillRect({x, y + 11 * u, 3 * u, legs * u}, kLeg);
    img.fillRect({x + 5 * u, y + 11 * u, 3 * u, legs * u}, kLeg);
    if (reach > 0) img.fillRect({x + 8 * u, y + 8 * u, reach * u, u}, kCloth);
    return img;
}

// The first and the last column that hold `c`.
std::pair<int, int> columnsOf(const Image& img, Rgba8 c) {
    int first = -1, last = -1;
    for (int x = 0; x < img.width(); ++x)
        for (int y = 0; y < img.height(); ++y)
            if (img.pixel(x, y) == c) {
                if (first < 0) first = x;
                last = x;
                break;
            }
    return {first, last};
}

} // namespace

TEST_CASE("Frames drawn at different places come out at one size on one ground line", "[framestrip][strip]") {
    // The same figure, 96 x 192, on two canvases of different sizes.
    const std::vector<Image> frames{figure(256, 256, 40, 30, 12), figure(300, 240, 150, 20, 12)};
    StripOptions o;
    o.height = 48;
    auto res = buildStrip(frames, o);
    REQUIRE(res);
    const StripResult& r = res.value();
    REQUIRE(r.clip.frames.size() == 2);
    CHECK(r.cellWidth == 26);     // 24 x 48 and a pixel around it
    CHECK(r.cellHeight == 50);
    CHECK(r.groundRow == 48);
    CHECK(r.anchorColumn == 13);
    for (const Image& f : r.clip.frames) {
        CHECK(f.width() == 26);
        CHECK(f.height() == 50);
        CHECK(f.opaqueBounds() == IntRect{1, 1, 24, 48});
    }
    CHECK(r.clip.frames[0] == r.clip.frames[1]);
    REQUIRE(r.frames.size() == 2);
    CHECK(r.frames[0].source == IntRect{40, 30, 96, 192});
    CHECK(r.frames[1].source == IntRect{150, 20, 96, 192});
    CHECK(r.frames[0].scale == 0.25);
    CHECK(r.frames[0].width == 24);
    CHECK(r.frames[0].height == 48);
    CHECK(r.frames[0].x == 1);
    CHECK(r.frames[0].y == 1);
    CHECK(r.clip.frames[0].pixel(13, 10) == kSkin);
    CHECK(r.clip.frames[0].pixel(2, 40) == kLeg);
}

// The generated hero's walk: the head must not jump when a leg or an arm
// reaches out. A run leans, so there the whole figure is centred instead.
// Measured on the hero's eight strips (2026-12-21): the head was placed by the
// middle of its outline, and a redrawn outline is not the same from picture to
// picture (a spike of hair more on one side). In the walk south the head sat one
// pixel aside in three of seven frames (26% of it differed from the first
// frame's; 4% one pixel over).
TEST_CASE("The head is held steady by what it shows, not by its outline alone", "[framestrip][strip]") {
    const Rgba8 hair{70, 40, 20, 255};
    const auto spiky = [&](int spikeLeft) {       // the figure, with a tuft of hair that many pixels out to the left
        Image img = figure(96, 96, 30, 10, 3);
        img.fillRect({36, 10, 12, 6}, hair);     // hair across the top of the head, so that the head is no plain block
        if (spikeLeft > 0) img.fillRect({36 - spikeLeft, 12, spikeLeft, 2}, hair);
        return img;
    };
    StripOptions o;
    SECTION("a tuft that sticks out in one frame does not push the head aside") {
        auto res = buildStrip({spiky(0), spiky(2), spiky(0), spiky(4)}, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        const auto face0 = columnsOf(r.clip.frames[0], kSkin);
        for (std::size_t i = 1; i < 4; ++i) {
            CAPTURE(i);
            CHECK(columnsOf(r.clip.frames[i], kSkin) == face0);
        }
        CHECK(r.frames[1].steadied == -1);    // moved one pixel to the left of where the outline's middle put it
        CHECK(r.frames[2].steadied == 0);
        CHECK(r.frames[3].steadied == -2);
    }
    SECTION("turned off, the outline's middle decides") {
        o.steadyHead = false;
        auto res = buildStrip({spiky(0), spiky(2)}, o);
        REQUIRE(res);
        CHECK(columnsOf(res.value().clip.frames[1], kSkin).first == columnsOf(res.value().clip.frames[0], kSkin).first + 1);
        CHECK(res.value().frames[1].steadied == 0);
    }
    SECTION("a run, held by the middle of the figure, is left as placed") {
        o.anchor = Anchor::Centre;
        auto res = buildStrip({spiky(0), spiky(2)}, o);
        REQUIRE(res);
        CHECK(res.value().frames[1].steadied == 0);
    }
    SECTION("a head that looks different in every frame is left where its outline puts it") {
        Image other = spiky(2);
        other.fillRect({36, 16, 12, 15}, Rgba8{20, 200, 220, 255});     // another face altogether
        auto res = buildStrip({spiky(0), other}, o);
        REQUIRE(res);
        CHECK(res.value().frames[1].steadied == 0);
    }
}

TEST_CASE("The head stays in one column when an arm reaches out", "[framestrip][strip]") {
    // Frame 2 reaches 48 px further to the right: 144 wide instead of 96.
    const std::vector<Image> frames{figure(256, 256, 40, 30, 12), figure(256, 256, 40, 30, 12, 4)};
    StripOptions o;
    o.height = 48;
    SECTION("anchored on the head") {
        auto res = buildStrip(frames, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        CHECK(r.cellWidth == 50);     // 24 either side of the head's middle, and a pixel around
        CHECK(r.anchorColumn == 25);
        CHECK(columnsOf(r.clip.frames[0], kSkin) == std::pair<int, int>{19, 30});
        CHECK(columnsOf(r.clip.frames[1], kSkin) == std::pair<int, int>{19, 30});
        CHECK(r.clip.frames[1].opaqueBounds() == IntRect{13, 1, 36, 48});
    }
    SECTION("anchored on the middle of the figure") {
        o.anchor = Anchor::Centre;
        auto res = buildStrip(frames, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        CHECK(r.cellWidth == 38);
        CHECK(r.anchorColumn == 19);
        CHECK(columnsOf(r.clip.frames[0], kSkin) == std::pair<int, int>{13, 24});
        CHECK(columnsOf(r.clip.frames[1], kSkin) == std::pair<int, int>{7, 18});
        CHECK(r.clip.frames[1].opaqueBounds() == IntRect{1, 1, 36, 48});
    }
}

TEST_CASE("One scale for all frames keeps a crouch shorter; other frames can set the scale", "[framestrip][strip]") {
    // Standing (192 px), standing, and a crouch with short legs (156 px).
    const std::vector<Image> frames{figure(256, 256, 40, 30, 12), figure(256, 256, 60, 40, 12), figure(256, 256, 40, 30, 12, 0, 2)};
    StripOptions o;
    o.height = 48;
    const auto heights = [](const StripResult& r) {
        std::vector<int> h;
        for (const Image& f : r.clip.frames) h.push_back(f.opaqueBounds().h);
        return h;
    };
    const auto bottoms = [](const StripResult& r) {
        std::set<int> rows;
        for (const Image& f : r.clip.frames) rows.insert(f.opaqueBounds().y + f.opaqueBounds().h - 1);
        return rows;
    };
    SECTION("the median height sets the scale") {
        auto res = buildStrip(frames, o);
        REQUIRE(res);
        CHECK(heights(res.value()) == std::vector<int>{48, 48, 39});
        CHECK(bottoms(res.value()) == std::set<int>{48});
        CHECK(res.value().cellHeight == 50);
    }
    SECTION("a named frame sets the scale") {
        o.scaleFrom = 2;      // the crouch becomes 48: the others 192 * 48 / 156 = 59
        auto res = buildStrip(frames, o);
        REQUIRE(res);
        CHECK(heights(res.value()) == std::vector<int>{59, 59, 48});
        CHECK(bottoms(res.value()) == std::set<int>{59});
    }
    SECTION("every frame fitted on its own") {
        o.fitEach = true;
        auto res = buildStrip(frames, o);
        REQUIRE(res);
        CHECK(heights(res.value()) == std::vector<int>{48, 48, 48});
        CHECK(res.value().frames[2].scale == 48.0 / 156.0);
    }
}

TEST_CASE("The strip builder says which frame it cannot use", "[framestrip][strip]") {
    const Image stand = figure(256, 256, 40, 30, 12);   // 96 x 192
    StripOptions o;
    const auto message = [&](const std::vector<Image>& frames) {
        auto res = buildStrip(frames, o);
        REQUIRE_FALSE(res);
        CHECK(res.error().code == ErrorCode::InvalidArgument);
        return res.error().message;
    };
    SECTION("no frames") { CHECK(message({}).find("no frames") != std::string::npos); }
    SECTION("an empty frame") { CHECK(message({stand, Image(64, 64)}).find("frame 2 is empty") != std::string::npos); }
    SECTION("a scale frame that does not exist") {
        o.height = 48;
        o.scaleFrom = 2;
        CHECK(message({stand, stand}).find("there is no frame 3") != std::string::npos);
    }
    SECTION("a figure that would have to be enlarged") {
        o.height = 400;
        const std::string m = message({stand});
        CHECK(m.find("frame 1 is 192 px tall") != std::string::npos);
        CHECK(m.find("enlarge") != std::string::npos);
    }
    SECTION("a cell that is too small") {
        o.height = 48;
        o.cellWidth = 20;
        o.cellHeight = 50;
        const std::string m = message({stand});
        CHECK(m.find("frame 1 is 24 x 48") != std::string::npos);
        CHECK(m.find("20 x 50") != std::string::npos);
    }
    SECTION("a cell that is too low") {
        o.height = 48;
        o.cellWidth = 40;
        o.cellHeight = 48;    // 48 px of figure and a pixel of margin under the feet need 49
        CHECK(message({stand}).find("40 x 48") != std::string::npos);
    }
}

// A sheet of several rows (one per direction) is built strip by strip: with
// one cell size the pivot is the same in all of them.
TEST_CASE("A given cell holds every frame on its middle column, the feet a margin above its bottom", "[framestrip][strip]") {
    const std::vector<Image> frames{figure(256, 256, 40, 30, 12), figure(256, 256, 40, 30, 12, 4)};
    StripOptions o;
    o.height = 48;
    o.cellWidth = 80;
    o.cellHeight = 84;
    o.margin = 4;
    auto res = buildStrip(frames, o);
    REQUIRE(res);
    const StripResult& r = res.value();
    CHECK(r.cellWidth == 80);
    CHECK(r.cellHeight == 84);
    CHECK(r.anchorColumn == 40);
    CHECK(r.groundRow == 79);
    CHECK(r.clip.frames[0].width() == 80);
    CHECK(r.clip.frames[0].height() == 84);
    CHECK(r.clip.frames[0].opaqueBounds() == IntRect{28, 32, 24, 48});
    CHECK(r.clip.frames[1].opaqueBounds() == IntRect{28, 32, 36, 48});
}

TEST_CASE("A strip can be mirrored, timed and named", "[framestrip][strip]") {
    const std::vector<Image> frames{figure(256, 256, 40, 30, 12, 4), figure(256, 256, 40, 30, 12, 4)};
    StripOptions o;
    o.height = 48;
    o.mirror = true;
    o.frameMs = 140;
    o.name = "walk_west";
    o.loops = false;
    auto res = buildStrip(frames, o);
    REQUIRE(res);
    const StripResult& r = res.value();
    // The arm reached right; mirrored it reaches left and the head is still on the anchor column.
    CHECK(r.clip.frames[0].opaqueBounds() == IntRect{1, 1, 36, 48});
    CHECK(columnsOf(r.clip.frames[0], kSkin) == std::pair<int, int>{19, 30});
    CHECK(r.clip.frames[0].pixel(2, 26) == kCloth);      // the arm, now on the left
    CHECK(r.clip.frames[0].pixel(47, 26).a == 0);
    CHECK(r.clip.name == "walk_west");
    CHECK_FALSE(r.clip.loops);
    CHECK(r.clip.durations == std::vector<int>{140, 140});
    CHECK(r.notes.empty());
}

TEST_CASE("Without a height the figures keep their size and are only aligned", "[framestrip][strip]") {
    const std::vector<Image> frames{figure(40, 40, 3, 2, 2), figure(64, 48, 20, 9, 2, 3)};
    auto res = buildStrip(frames);
    REQUIRE(res);
    const StripResult& r = res.value();
    CHECK(r.frames[0].scale == 1.0);
    CHECK(r.clip.frames[0].opaqueBounds() == IntRect{7, 1, 16, 32});    // 16 x 32 as drawn
    CHECK(r.clip.frames[1].opaqueBounds() == IntRect{7, 1, 22, 32});
    CHECK(r.cellWidth == 30);     // 14 either side of the head's middle, and a pixel around
    CHECK(r.cellHeight == 34);
    CHECK(r.clip.frames[0].pixel(11, 1) == kSkin);
}

namespace {

std::set<std::uint32_t> coloursOf(const std::vector<Image>& frames) {
    std::set<std::uint32_t> seen;
    for (const Image& f : frames)
        for (const Rgba8& p : f.pixels())
            if (p.a > 0) seen.insert((std::uint32_t{p.r} << 16) | (std::uint32_t{p.g} << 8) | p.b);
    return seen;
}

// The figure with its body shaded differently in every pixel, as a generated
// frame is; `seed` shifts the shading, as it differs from frame to frame.
Image shadedFigure(int seed) {
    Image img = figure(256, 256, 40, 30, 12);
    for (int y = 30 + 84; y < 30 + 132; ++y)
        for (int x = 40; x < 136; ++x)
            img.setPixel(x, y, Rgba8{channel(70 + (x * 5 + y * 3 + seed) % 60), 60, channel(120 + (x + y * 7 + seed) % 50), 255});
    return img;
}

} // namespace

TEST_CASE("All frames can share one small palette", "[framestrip][strip]") {
    const std::vector<Image> frames{shadedFigure(0), shadedFigure(17)};
    StripOptions o;
    o.height = 48;
    SECTION("as generated, the frames hold many colours") {
        auto res = buildStrip(frames, o);
        REQUIRE(res);
        CHECK(coloursOf(res.value().clip.frames).size() > 40);
    }
    SECTION("reduced to four") {
        o.colors = 4;
        auto res = buildStrip(frames, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        CHECK(coloursOf(r.clip.frames).size() <= 4);
        CHECK(coloursOf({r.clip.frames[0]}) == coloursOf({r.clip.frames[1]}));
        CHECK(r.clip.frames[0].opaqueBounds() == IntRect{1, 1, 24, 48});   // the shape is untouched
        CHECK(r.clip.frames[0].pixel(13, 5) == r.clip.frames[1].pixel(13, 5));
    }
    SECTION("more colours than a palette holds are refused") {
        o.colors = 300;
        CHECK_FALSE(buildStrip(frames, o));
    }
}

namespace {

// A generated picture: the figure drawn on a studio-grey background.
Image pictureOf(const Image& figureOnTransparent) {
    Image img = backdrop(figureOnTransparent.width(), figureOnTransparent.height(), kGrey, 1);
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (figureOnTransparent.pixel(x, y).a > 0) img.setPixel(x, y, figureOnTransparent.pixel(x, y));
    return img;
}

} // namespace

TEST_CASE("Generated pictures become a strip: cut, reduced and aligned", "[framestrip][pipeline]") {
    const std::vector<Image> pictures{pictureOf(figure(256, 256, 40, 30, 12)), pictureOf(figure(256, 256, 90, 50, 12, 4))};
    StripOptions o;
    o.height = 48;
    auto res = framesToStrip(pictures, {}, o);
    REQUIRE(res);
    const StripResult& r = res.value();
    REQUIRE(r.clip.frames.size() == 2);
    CHECK(r.cellWidth == 50);
    CHECK(r.cellHeight == 50);
    CHECK(r.clip.frames[0].opaqueBounds() == IntRect{13, 1, 24, 48});
    CHECK(r.clip.frames[1].opaqueBounds() == IntRect{13, 1, 36, 48});
    CHECK(r.frames[0].source == IntRect{40, 30, 96, 192});
    CHECK(r.frames[1].source == IntRect{90, 50, 144, 192});
    CHECK(r.clip.frames[0].pixel(25, 5) == kSkin);
    CHECK(r.clip.frames[0].pixel(0, 0).a == 0);
    CHECK(r.notes.empty());
}

// Seen on generated props reduced four times: the blended rim around the
// subject came out as a light halo. Reducing trims it first.
TEST_CASE("Frames lose their blended rim, unless told otherwise", "[framestrip][pipeline]") {
    // A red block 96 x 192 with a rim two pixels wide that is close to the background's grey.
    Image picture = backdrop(256, 256, kGrey, 1);
    picture.fillRect({38, 28, 100, 196}, Rgba8{165, 166, 169, 255});
    picture.fillRect({40, 30, 96, 192}, kRed);
    StripOptions o;
    SECTION("reduced: the rim is gone and the edge is the subject's own colour") {
        o.height = 48;
        auto res = framesToStrip({picture}, {}, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        CHECK(r.frames[0].source == IntRect{40, 30, 96, 192});
        CHECK(coloursOf(r.clip.frames) == std::set<std::uint32_t>{0xC82828});
        CHECK(r.clip.frames[0].opaqueBounds() == IntRect{1, 1, 24, 48});
    }
    SECTION("reduced with the trim turned off: the rim stays") {
        o.height = 49;      // 196 px with its rim: a quarter is 49
        CutOptions c;
        c.edge = 0;
        auto res = framesToStrip({picture}, c, o);
        REQUIRE(res);
        CHECK(res.value().frames[0].source == IntRect{38, 28, 100, 196});
        CHECK(res.value().clip.frames[0].pixel(1, 20) != kRed);
    }
    SECTION("kept at their size: the rim is trimmed all the same") {
        auto res = framesToStrip({picture}, {}, o);
        REQUIRE(res);
        CHECK(res.value().frames[0].source == IntRect{40, 30, 96, 192});
    }
}

// The research note's fix 4: say so when the background colour also lies
// inside the subject, instead of guessing whether it is a gap or a drawn part.
TEST_CASE("The strip says when the background colour was left inside the frames", "[framestrip][pipeline]") {
    const Image grey = backdrop(96, 64, kGrey, 1);
    const std::vector<Image> pictures{fenceOn(grey), fenceOn(grey), pictureOf(figure(96, 64, 30, 10, 3))};
    SECTION("left in: one note that counts the frames and names the largest patch") {
        auto res = framesToStrip(pictures);
        REQUIRE(res);
        const StripResult& r = res.value();
        REQUIRE(r.notes.size() == 1);
        CHECK(r.notes[0].find("2 of 3 frames") != std::string::npos);
        CHECK(r.notes[0].find("up to 576 px, in frame 1") != std::string::npos);
        CHECK(r.notes[0].find("key colour") != std::string::npos);
        // What the cut found is kept per frame.
        CHECK(r.frames[0].background == kGrey);
        CHECK(r.frames[0].tolerance == 3);
        CHECK(r.frames[0].enclosedPatches == 1);
        CHECK(r.frames[0].enclosedPixels == 576);
        CHECK(r.frames[2].enclosedPixels == 0);
        CHECK(r.frames[2].specksRemoved == 0);
        CHECK(r.clip.frames[0].pixel(r.frames[0].x + 32, r.frames[0].y + 18) == grey.pixel(48, 30));
    }
    SECTION("cut out as a key colour: nothing to say") {
        CutOptions c;
        c.key = true;
        auto res = framesToStrip(pictures, c);
        REQUIRE(res);
        CHECK(res.value().notes.empty());
        CHECK(res.value().clip.frames[0].pixel(res.value().frames[0].x + 32, res.value().frames[0].y + 18).a == 0);
    }
}

TEST_CASE("A picture that cannot be cut is named", "[framestrip][pipeline]") {
    const Rgba8 colours[4] = {{40, 120, 60, 255}, {150, 110, 70, 255}, {90, 140, 200, 255}, {220, 210, 160, 255}};
    Image scene(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) scene.setPixel(x, y, colours[(x / 3 + y / 5) % 4]);
    auto res = framesToStrip({pictureOf(figure(96, 64, 30, 10, 3)), scene});
    REQUIRE_FALSE(res);
    CHECK(res.error().code == ErrorCode::InvalidArgument);
    CHECK(res.error().message.find("frame 2: no flat background") != std::string::npos);
    CHECK_FALSE(framesToStrip({}));
}

// checkClip looks for steps only in a walk of a body with two legs: the strip
// says what its figure is, so a walk made of generated frames is checked.
TEST_CASE("A strip of a two-legged figure is checked as a walk when it is named one", "[framestrip][strip]") {
    const Image stand = figure(256, 256, 40, 30, 12);
    StripOptions o;
    o.height = 48;
    o.name = "walk";
    auto res = buildStrip({stand, stand, stand, stand}, o);
    REQUIRE(res);
    CHECK(res.value().clip.body == motion::Body::Biped);
    CHECK(res.value().clip.frontView);  // its head is the same left and right (see the next test)
    CHECK(res.value().clip.redrawn);    // separate drawings: checked by shape (see checkClip)
    const motion::ClipCheck chk = motion::checkClip(res.value().clip);
    CHECK(chk.legsBarelyMove);      // four times the same drawing is not a walk

    // Seen from the front the legs touch: the walk checks then compare the two steps.
    Image front(256, 256);
    front.fillRect({40 + 24, 30, 48, 84}, kSkin);
    front.fillRect({40, 30 + 84, 96, 48}, kCloth);
    front.fillRect({40 + 24, 30 + 132, 48, 60}, kLeg);
    auto fromFront = buildStrip({front, front}, o);
    REQUIRE(fromFront);
    CHECK(fromFront.value().clip.body == motion::Body::Biped);
    CHECK(fromFront.value().clip.frontView);
}

namespace {

// Poses of the figure above, seen from the front (12 px to the unit): the
// left or the right leg lifted by `lift` units. With a leg lifted one foot
// stands on the ground.
Image step(int liftLeft, int liftRight) {
    Image img(256, 256);
    const int u = 12, x = 40, y = 30;
    img.fillRect({x + 2 * u, y, 4 * u, 7 * u}, kSkin);
    img.fillRect({x, y + 7 * u, 8 * u, 4 * u}, kCloth);
    img.fillRect({x, y + 11 * u, 3 * u, (5 - liftLeft) * u}, kLeg);
    img.fillRect({x + 5 * u, y + 11 * u, 3 * u, (5 - liftRight) * u}, kLeg);
    return img;
}

// The same figure seen from the side: the face fills the left of the head
// and hair the right of it.
Image sideways(const Image& front, int hairFromUnit = 2, int hairRows = 7) {
    Image img = front;
    const int u = 12, x = 40, y = 30;
    img.fillRect({x + (2 + hairFromUnit) * u, y, (4 - hairFromUnit) * u, hairRows * u}, Rgba8{70, 40, 20, 255});
    return img;
}

// Hair over the right half of the head's lower rows only: a little over half of the head is alike.
Image hairy(const Image& front) {
    Image img = front;
    img.fillRect({40 + 4 * 12, 30 + 43, 2 * 12, 41}, Rgba8{70, 40, 20, 255});
    return img;
}

bool noted(const StripResult& strip, const std::string& text) {
    for (const std::string& note : strip.notes)
        if (note.find(text) != std::string::npos) return true;
    return false;
}

} // namespace

// The first run of generated pictures straight into a strip (2026-12-20, a
// knight walking towards the viewer) passed every check although the same leg
// was lifted in all four pictures. The strip took what the figure is from its
// first frame alone, where one foot was in the air: not a two-legged body, so
// no leg was looked at. And a front view was only known by legs that touch.
TEST_CASE("What a strip's figure is, is taken from all its frames", "[framestrip][strip]") {
    StripOptions o;
    o.height = 48;
    o.name = "walk";
    SECTION("two feet in any frame make it a two-legged figure") {
        auto res = buildStrip({step(0, 3), step(0, 0), step(3, 0), step(0, 0)}, o);
        REQUIRE(res);
        CHECK(res.value().clip.body == motion::Body::Biped);
        CHECK(res.value().view == View::Front);
        CHECK(res.value().clip.frontView);
        CHECK(motion::checkClip(res.value().clip).sameLegSteps == 0);   // left, then right
    }
    SECTION("the same leg lifted in both steps is reported") {
        auto res = buildStrip({step(0, 3), step(0, 0), step(0, 3), step(0, 0)}, o);
        REQUIRE(res);
        const motion::ClipCheck chk = motion::checkClip(res.value().clip);
        CHECK(chk.sameLegSteps == 1);
        bool said = false;
        for (const std::string& issue : chk.issues)
            said = said || issue.find("The same leg steps in frames half a cycle apart (1 pair of frames)") != std::string::npos;
        CHECK(said);
    }
    SECTION("a head that differs left and right is a side view, where legs are not compared as mirror images") {
        auto res = buildStrip({sideways(step(0, 3)), sideways(step(0, 0)), sideways(step(0, 3)), sideways(step(0, 0))}, o);
        REQUIRE(res);
        CHECK(res.value().view == View::Side);
        CHECK_FALSE(res.value().clip.frontView);
        CHECK(res.value().headSymmetry < 0.48);
        CHECK(motion::checkClip(res.value().clip).sameLegSteps == 0);
        CHECK_FALSE(noted(res.value(), "front or from the side"));
    }
    SECTION("a head that is neither is left undecided, and the strip says what was not checked") {
        auto res = buildStrip({hairy(step(0, 3)), hairy(step(0, 0)), hairy(step(0, 3)), hairy(step(0, 0))}, o);
        REQUIRE(res);
        CHECK(res.value().headSymmetry > 0.48);
        CHECK(res.value().headSymmetry < 0.60);
        CHECK(res.value().view == View::Undecided);
        CHECK_FALSE(res.value().clip.frontView);
        CHECK(noted(res.value(), "front or from the side"));
        CHECK(noted(res.value(), "--view"));
        // Told, it is checked.
        o.view = View::Front;
        auto told = buildStrip({hairy(step(0, 3)), hairy(step(0, 0)), hairy(step(0, 3)), hairy(step(0, 0))}, o);
        REQUIRE(told);
        CHECK(told.value().view == View::Front);
        CHECK(motion::checkClip(told.value().clip).sameLegSteps == 1);
        CHECK_FALSE(noted(told.value(), "front or from the side"));
    }
    SECTION("what is not named a walk gets no note about its view") {
        o.name = "idle";
        auto res = buildStrip({hairy(step(0, 0)), hairy(step(0, 0))}, o);
        REQUIRE(res);
        CHECK(res.value().notes.empty());
    }
    SECTION("a walk in which no frame shows two feet says that its legs were not checked") {
        auto res = buildStrip({step(0, 3), step(0, 2), step(0, 3), step(0, 2)}, o);
        REQUIRE(res);
        CHECK(res.value().clip.body != motion::Body::Biped);
        CHECK(noted(res.value(), "No frame shows two feet"));
        CHECK(noted(res.value(), "--view"));
        // Told from where it is seen, it is a figure with legs, and they are checked: a run
        // towards the viewer never shows two feet apart (the hero's did not, and ran on one leg).
        o.view = View::Front;
        auto told = buildStrip({step(0, 3), step(0, 2), step(0, 3), step(0, 2)}, o);
        REQUIRE(told);
        CHECK(told.value().clip.body == motion::Body::Biped);
        CHECK(told.value().clip.frontView);
        CHECK(motion::checkClip(told.value().clip).sameLegSteps >= 1);
        CHECK_FALSE(noted(told.value(), "No frame shows two feet"));
    }
}

// An image model mixes up left and right: asked for the two steps of a walk
// towards the viewer, it drew the same leg forward in both (the knight of
// 2026-12-20, and six of eight pictures of the hero's walk south). Seen from
// the front or the back the other step is the mirror image of the first.
TEST_CASE("Half a cycle of pictures becomes a whole one, the other half mirrored", "[framestrip][strip]") {
    StripOptions o;
    o.height = 48;
    o.name = "walk";
    o.mirrorHalf = true;
    SECTION("the second half mirrors the first about the anchor column") {
        auto res = buildStrip({step(0, 3), step(0, 0)}, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        REQUIRE(r.clip.frames.size() == 4);
        REQUIRE(r.frames.size() == 4);
        CHECK(r.clip.durations.size() == 4);
        CHECK(r.frames[0].mirrorOf == -1);
        CHECK(r.frames[2].mirrorOf == 0);
        CHECK(r.frames[3].mirrorOf == 1);
        // About the anchor, which is the middle of the anchor column or its left edge
        // (a head an even number of pixels wide has its middle between two pixels).
        const auto differing = [&](int twiceAxis) {
            int count = 0;
            for (int y = 0; y < r.cellHeight; ++y)
                for (int x = 0; x < r.cellWidth; ++x) {
                    const int mx = twiceAxis - x;
                    const Rgba8 want = mx >= 0 && mx < r.cellWidth ? r.clip.frames[0].pixel(mx, y) : Rgba8::transparent();
                    count += r.clip.frames[2].pixel(x, y) == want ? 0 : 1;
                }
            return count;
        };
        CHECK(std::min(differing(2 * r.anchorColumn), differing(2 * r.anchorColumn - 1)) == 0);
        // Left, then right: nothing steps twice, where the same picture four times over did (see above).
        const motion::ClipCheck chk = motion::checkClip(r.clip);
        CHECK(r.clip.frontView);
        CHECK(chk.sameLegSteps == 0);
        CHECK(chk.heldFrames.empty());
    }
    SECTION("a figure that reaches to one side fits, and reaches to the other in the second half") {
        o.name = "frames";
        auto res = buildStrip({figure(256, 256, 40, 30, 12, 4), figure(256, 256, 40, 30, 12, 0)}, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        REQUIRE(r.clip.frames.size() == 4);
        const auto [first0, last0] = columnsOf(r.clip.frames[0], kCloth);
        const auto [first2, last2] = columnsOf(r.clip.frames[2], kCloth);
        CHECK(last0 - r.anchorColumn > r.anchorColumn - first0);     // the arm on the right
        CHECK(r.anchorColumn - first2 > last2 - r.anchorColumn);     // and on the left
        CHECK(std::abs(first2 - (2 * r.anchorColumn - last0)) <= 1);
    }
    SECTION("mirrored about the figure's middle, as a run is held, the steps are still seen to alternate") {
        // The head is not over the figure's middle, which is what a run leaning into its step
        // looks like, and the legs overlap. The hero's run south, mirrored, was reported as
        // stepping with one leg: the check mirrored about the head, the strip about the middle.
        const auto runner = [](int footUp) {
            Image img(256, 256);
            const int u = 12, x = 40, y = 30;
            img.fillRect({x + 4 * u, y, 4 * u, 7 * u}, kSkin);            // the head, right of the middle
            img.fillRect({x, y + 7 * u, 8 * u, 4 * u}, kCloth);
            img.fillRect({x + 2 * u, y + 11 * u, 4 * u, 5 * u}, kLeg);    // the legs, one behind the other
            img.fillRect({x, y + (15 - footUp) * u, 2 * u, u}, kLeg);     // and one foot out to the left
            return img;
        };
        o.name = "run";
        o.anchor = Anchor::Centre;
        o.view = View::Front;
        auto res = buildStrip({runner(0), runner(1)}, o);
        REQUIRE(res);
        const motion::ClipCheck chk = motion::checkClip(res.value().clip);
        CHECK(res.value().clip.frontView);
        CHECK(chk.sameLegSteps == 0);
        // The same pictures twice over are still one leg stepping twice.
        o.mirrorHalf = false;
        auto twice = buildStrip({runner(0), runner(1), runner(0), runner(1)}, o);
        REQUIRE(twice);
        CHECK(motion::checkClip(twice.value().clip).sameLegSteps == 2);
    }
    SECTION("cut pictures: the mirrored frames carry what the cut found in their pictures") {
        auto res = framesToStrip({pictureOf(step(0, 3)), pictureOf(step(0, 0))}, {}, o);
        REQUIRE(res);
        const StripResult& r = res.value();
        REQUIRE(r.frames.size() == 4);
        CHECK(r.frames[2].background == r.frames[0].background);
        CHECK(r.frames[2].tolerance == r.frames[0].tolerance);
        CHECK(r.frames[2].source == r.frames[0].source);
        CHECK(r.frames[3].mirrorOf == 1);
    }
}

TEST_CASE("One picture is cut out, trimmed to its subject and reduced", "[framestrip][cutout]") {
    const Image grey = backdrop(96, 64, kGrey, 1);
    const Image fence = fenceOn(grey);      // 64 x 40 at 16, 12
    SECTION("as it is") {
        auto res = cutOut(fence);
        REQUIRE(res);
        const CutOut& c = res.value();
        CHECK(c.image.width() == 64);
        CHECK(c.image.height() == 40);
        CHECK(c.image.pixel(0, 0) == kWood);
        CHECK(c.image.pixel(10, 2).a == 0);                         // above the upper rail
        CHECK(c.image.pixel(32, 18) == grey.pixel(48, 30));         // between the rails: left in
        CHECK(c.scale == 1.0);
        CHECK(c.cut.bounds == IntRect{16, 12, 64, 40});
        REQUIRE(c.notes.size() == 1);
        CHECK(c.notes[0].find("576 px") != std::string::npos);
        CHECK(c.notes[0].find("key colour") != std::string::npos);
    }
    SECTION("with a key colour, reduced to half") {
        CutOptions o;
        o.key = true;
        auto res = cutOut(fence, o, 20);
        REQUIRE(res);
        const CutOut& c = res.value();
        CHECK(c.image.width() == 32);
        CHECK(c.image.height() == 20);
        CHECK(c.image.pixel(0, 0) == kWood);
        CHECK(c.image.pixel(16, 9).a == 0);                         // between the rails: cut out
        CHECK(c.scale == 0.5);
        CHECK(c.notes.empty());
    }
    SECTION("never enlarged") {
        auto res = cutOut(fence, {}, 80);
        REQUIRE_FALSE(res);
        CHECK(res.error().code == ErrorCode::InvalidArgument);
        CHECK(res.error().message.find("40 px tall") != std::string::npos);
    }
}

TEST_CASE("A picture too large to cut in memory is refused", "[framestrip][cut]") {
    // 16384 x 2049 is just over the limit of 8192 x 4096 pixels.
    auto res = cutBackground(Image(16384, 2049, kGrey));
    REQUIRE_FALSE(res);
    CHECK(res.error().code == ErrorCode::InvalidArgument);
    CHECK(res.error().message.find("too large") != std::string::npos);
    CHECK(res.error().message.find("16384 x 2049") != std::string::npos);
}

TEST_CASE("A shared palette works for hundreds of frames", "[framestrip][strip]") {
    // 700 frames of 24 px side by side would be wider than an image may be.
    Image small(24, 48);
    small.fillRect({6, 0, 12, 21}, kSkin);
    small.fillRect({0, 21, 24, 12}, kCloth);
    small.fillRect({0, 33, 9, 15}, kLeg);
    small.fillRect({15, 33, 9, 15}, kLeg);
    small.setPixel(12, 25, Rgba8{92, 61, 141, 255});      // a second shade of the cloth
    const std::vector<Image> frames(700, small);
    StripOptions o;
    o.colors = 3;
    auto res = buildStrip(frames, o);
    REQUIRE(res);
    CHECK(res.value().clip.frames.size() == 700);
    CHECK(coloursOf({res.value().clip.frames[0], res.value().clip.frames[699]}).size() == 3);
    CHECK(res.value().clip.frames[699].opaqueBounds() == IntRect{1, 1, 24, 48});
}

// A generator sometimes draws the figure off the canvas: feet cut off at the
// bottom edge then stand on the ground line as if they were whole.
TEST_CASE("A subject that touches the edge of its picture is reported", "[framestrip][cut]") {
    Image standing = backdrop(64, 64, kGrey, 1);
    standing.fillRect({20, 40, 24, 24}, kRed);          // down to the bottom edge
    Image inside = backdrop(64, 64, kGrey, 1);
    inside.fillRect({20, 20, 24, 24}, kRed);
    auto cut = cutBackground(standing);
    REQUIRE(cut);
    CHECK(cut.value().touchesEdge);
    CHECK_FALSE(cutBackground(inside).value().touchesEdge);

    auto strip = framesToStrip({inside, standing, inside, standing});
    REQUIRE(strip);
    REQUIRE(strip.value().notes.size() == 1);
    CHECK(strip.value().notes[0].find("In frames 2, 4 the figure touches the edge of its picture") != std::string::npos);

    auto one = cutOut(standing);
    REQUIRE(one);
    REQUIRE(one.value().notes.size() == 1);
    CHECK(one.value().notes[0].find("touches the edge of the picture") != std::string::npos);
    CHECK(cutOut(inside).value().notes.empty());

    // A sprite that was cut out and trimmed before fills its picture: nothing to report.
    Image trimmed(24, 24, kRed);
    trimmed.fillRect({0, 0, 24, 4}, Rgba8::transparent());
    trimmed.fillRect({0, 0, 4, 24}, Rgba8::transparent());
    trimmed.fillRect({20, 0, 4, 24}, Rgba8::transparent());
    auto passed = cutBackground(trimmed);
    REQUIRE(passed);
    CHECK(passed.value().alreadyTransparent);
    CHECK_FALSE(passed.value().touchesEdge);
}

// Found through the Lua binding: a cut-out trimmed to its subject has the
// subject on its border. Half of the trimmed fence's border is wood of one
// colour, and it was taken for a wooden background and cut away.
TEST_CASE("A cut-out trimmed to its subject passes through, whatever lies on its border", "[framestrip][cut]") {
    auto first = cutOut(fenceOn(backdrop(96, 64, kGrey, 1)));
    REQUIRE(first);
    const Image trimmed = first.value().image;       // 64 x 40: posts on both side edges
    auto again = cutBackground(trimmed);
    REQUIRE(again);
    CHECK(again.value().alreadyTransparent);
    CHECK(again.value().image == trimmed);
    CHECK(again.value().pieces == 1);
    CHECK(again.value().bounds == IntRect{0, 0, 64, 40});
}

TEST_CASE("A strip is written as a PNG, a GIF and JSON, and replaces nothing unasked", "[framestrip][files]") {
    TempDir dir;
    StripOptions o;
    o.height = 48;
    o.name = "walk";
    o.frameMs = 120;
    auto built = framesToStrip({pictureOf(figure(256, 256, 40, 30, 12)), pictureOf(figure(256, 256, 90, 50, 12, 4))}, {}, o);
    REQUIRE(built);
    const StripResult& strip = built.value();
    auto res = writeStrip(strip, dir.path(), "hero_walk", {"a.png", "b.png"});
    REQUIRE(res);
    const StripFiles& files = res.value();
    CHECK(files.png == dir / "hero_walk.png");
    CHECK(files.gif == dir / "hero_walk.gif");
    CHECK(files.json == dir / "hero_walk.json");

    auto sheet = readPng(files.png);
    REQUIRE(sheet);
    CHECK(sheet.value().width() == 100);      // two cells of 50
    CHECK(sheet.value().height() == 50);
    CHECK(sheet.value().copy({50, 0, 50, 50}) == strip.clip.frames[1]);

    auto gifBytes = readFileBytes(files.gif);
    REQUIRE(gifBytes);
    auto gif = decodeGif(gifBytes.value());
    REQUIRE(gif);
    REQUIRE(gif.value().frames.size() == 2);
    CHECK(gif.value().frames[1].durationMs == 120);

    auto jsonBytes = readFileBytes(files.json);
    REQUIRE(jsonBytes);
    const auto j = nlohmann::json::parse(jsonBytes.value().begin(), jsonBytes.value().end());
    CHECK(j == nlohmann::json::parse(files.jsonText));
    CHECK(j["name"] == "hero_walk");
    CHECK(j["action"] == "walk");
    CHECK(j["body"] == "biped");
    CHECK(j["frames"] == 2);
    CHECK(j["frameWidth"] == 50);
    CHECK(j["frameHeight"] == 50);
    CHECK(j["durations"] == nlohmann::json::array({120, 120}));
    CHECK(j["loop"] == true);
    CHECK(j["image"] == "hero_walk.png");
    CHECK(j["preview"] == "hero_walk.gif");
    CHECK(j["groundRow"] == 48);
    CHECK(j["anchorColumn"] == 25);
    CHECK(j["anchor"] == "head");
    CHECK(j["sources"][1]["file"] == "b.png");
    CHECK(j["sources"][1]["bounds"] == nlohmann::json::array({90, 50, 144, 192}));
    CHECK(j["sources"][0]["background"] == "#AFB0B3");
    CHECK(j["notes"].is_array());
    CHECK(j["check"]["issues"].is_array());
    CHECK(j["check"].contains("legChange"));
    CHECK(j["check"]["heldFrames"].is_array());   // frames that repeat the one before, counted from 0

    // Nothing is replaced unasked, and a name is not a path.
    auto again = writeStrip(strip, dir.path(), "hero_walk");
    REQUIRE_FALSE(again);
    CHECK(again.error().code == ErrorCode::IoError);
    CHECK(again.error().message.find("already exists") != std::string::npos);
    CHECK(writeStrip(strip, dir.path(), "hero_walk", {}, true));
    CHECK_FALSE(writeStrip(strip, dir.path(), "../outside"));
    CHECK_FALSE(std::filesystem::exists(dir.path().parent_path() / "outside.png"));

    // A strip that is not named after a motion has no action, and says how it was anchored.
    o.name = "banner";
    o.anchor = Anchor::Centre;
    auto other = framesToStrip({pictureOf(figure(256, 256, 40, 30, 12))}, {}, o);
    REQUIRE(other);
    auto otherFiles = writeStrip(other.value(), dir.path(), "banner");
    REQUIRE(otherFiles);
    const auto k = nlohmann::json::parse(otherFiles.value().jsonText);
    CHECK(k["action"].is_null());
    CHECK(k["anchor"] == "centre");
    CHECK(k["sources"][0]["file"].is_null());
}

// A character has a strip per direction and motion. Cut with one cell, they
// go onto one document, a tag each, which the existing export turns into a
// sheet and engine files.
TEST_CASE("Strips with one cell go onto one document, a tag each", "[framestrip][document]") {
    StripOptions o;
    o.height = 48;
    o.cellWidth = 80;
    o.cellHeight = 84;
    o.margin = 0;
    o.frameMs = 120;
    auto south = buildStrip({figure(256, 256, 40, 30, 12), figure(256, 256, 40, 30, 12, 4)}, o);
    o.frameMs = 90;
    o.loops = false;
    auto east = buildStrip({figure(256, 256, 40, 30, 12, 2), figure(256, 256, 40, 30, 12), figure(256, 256, 40, 30, 12, 3)}, o);
    REQUIRE(south);
    REQUIRE(east);

    auto first = stripOnDocument(south.value(), "walk_s");
    REQUIRE(first);
    const Document& one = first.value();
    CHECK(one.width() == 80);
    CHECK(one.height() == 84);
    CHECK(one.frameCount() == 2);
    REQUIRE(one.tags().size() == 1);
    CHECK(one.tags()[0].name == "walk_s");
    CHECK(one.tags()[0].fromFrame == 0);
    CHECK(one.tags()[0].toFrame == 1);
    CHECK(one.tags()[0].repeat == 0);
    CHECK(one.frames()[1].durationMs == 120);
    CHECK(one.composite(1) == south.value().clip.frames[1]);

    auto both = stripOnDocument(east.value(), "attack_e", &one);
    REQUIRE(both);
    const Document& two = both.value();
    CHECK(two.frameCount() == 5);
    REQUIRE(two.tags().size() == 2);
    CHECK(two.tags()[1].name == "attack_e");
    CHECK(two.tags()[1].fromFrame == 2);
    CHECK(two.tags()[1].toFrame == 4);
    CHECK(two.tags()[1].repeat == 1);                 // plays once
    CHECK(two.frames()[4].durationMs == 90);
    CHECK(two.composite(0) == south.value().clip.frames[0]);   // what was there is untouched
    CHECK(two.composite(4) == east.value().clip.frames[2]);
    CHECK(one.frameCount() == 2);                     // the document given is not changed

    // What cannot go on is refused with the reason.
    const auto refusal = [&](const StripResult& s, const std::string& tag, const Document* onto) {
        auto res = stripOnDocument(s, tag, onto);
        REQUIRE_FALSE(res);
        CHECK(res.error().code == ErrorCode::InvalidArgument);
        return res.error().message;
    };
    CHECK(refusal(east.value(), "walk_s", &one).find("already has a tag 'walk_s'") != std::string::npos);
    CHECK(refusal(east.value(), "", nullptr).find("tag") != std::string::npos);
    StripOptions other;
    other.height = 48;
    auto loose = buildStrip({figure(256, 256, 40, 30, 12)}, other);    // its own cell, 26 x 50
    REQUIRE(loose);
    const std::string m = refusal(loose.value(), "idle_s", &one);
    CHECK(m.find("80 x 84") != std::string::npos);
    CHECK(m.find("26 x 50") != std::string::npos);
}

// Many made-up pictures, sizes and options: whatever the input, a cut only
// ever makes pixels transparent, and a strip keeps its promises.
TEST_CASE("Random pictures: the cut only removes, and every strip frame stands on the ground row", "[framestrip][random]") {
    unsigned seed = 20261211u;
    const auto next = [&seed](int below) {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<int>((seed >> 8) % static_cast<unsigned>(below));
    };
    int cutsMade = 0, stripsMade = 0;
    for (int round = 0; round < 60; ++round) {
        const int w = 24 + next(120), h = 24 + next(120);
        const Rgba8 bg{channel(next(256)), channel(next(256)), channel(next(256)), 255};
        std::vector<Image> pictures;
        for (int k = 0; k < 1 + next(3); ++k) {
            Image img = backdrop(w, h, bg, next(4));
            for (int r = 0; r < 1 + next(6); ++r) {
                const Rgba8 c{channel(next(256)), channel(next(256)), channel(next(256)), 255};
                const int x = next(w), y = next(h);
                img.fillRect({x, y, 1 + next(w - x), 1 + next(h - y)}, c);
            }
            if (next(4) == 0) img.fillRect({next(w), next(h), 3, 3}, Rgba8::transparent());
            pictures.push_back(std::move(img));
        }
        CutOptions cut;
        cut.key = next(2) == 1;
        cut.largestOnly = next(3) == 0;
        cut.tolerance = next(3) == 0 ? 1 + next(40) : 0;
        cut.edge = next(3) == 0 ? next(4) : CutOptions::kAutoEdge;
        cut.gap = next(4);
        for (const Image& img : pictures) {
            auto res = cutBackground(img, cut);
            if (!res) {
                CHECK(res.error().code == ErrorCode::InvalidArgument);   // refused with a reason, never broken
                continue;
            }
            ++cutsMade;
            const CutResult& r = res.value();
            REQUIRE(r.image.width() == w);
            REQUIRE(r.image.height() == h);
            CHECK(r.pieces >= 1);
            CHECK(r.bounds == r.image.opaqueBounds());
            CHECK_FALSE(r.bounds.empty());
            int changed = 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    const Rgba8 p = r.image.pixel(x, y);
                    if (p != img.pixel(x, y) && p != Rgba8::transparent()) ++changed;
                }
            CHECK(changed == 0);
        }
        StripOptions o;
        o.height = next(3) == 0 ? 0 : 8 + next(40);
        o.anchor = next(2) == 1 ? Anchor::Centre : Anchor::Head;
        o.margin = next(4);
        o.mirror = next(2) == 1;
        o.fitEach = next(4) == 0;
        o.colors = next(4) == 0 ? 2 + next(14) : 0;
        auto strip = framesToStrip(pictures, cut, o);
        if (!strip) {
            CHECK(strip.error().code == ErrorCode::InvalidArgument);
            continue;
        }
        ++stripsMade;
        const StripResult& s = strip.value();
        REQUIRE(s.clip.frames.size() == pictures.size());
        CHECK(s.groundRow == s.cellHeight - 1 - o.margin);
        CHECK(s.anchorColumn == s.cellWidth / 2);
        for (std::size_t i = 0; i < s.clip.frames.size(); ++i) {
            const Image& f = s.clip.frames[i];
            CHECK(f.width() == s.cellWidth);
            CHECK(f.height() == s.cellHeight);
            const IntRect b = f.opaqueBounds();
            REQUIRE_FALSE(b.empty());
            CHECK(b.y + b.h - 1 == s.groundRow);              // the feet stand on the ground row
            CHECK(b.w == s.frames[i].width);
            CHECK(b.h == s.frames[i].height);
            CHECK(b.x == s.frames[i].x);
            if (o.height > 0) CHECK(s.frames[i].scale <= 1.0);   // never enlarged
        }
    }
    // The rounds must not all end in refusals, or nothing was checked.
    CHECK(cutsMade > 40);
    CHECK(stripsMade > 15);
}

// Fourteen of about fifty generated props and buildings stood on a shadow
// drawn onto the background: a darker shade of the background's own colour,
// beside the subject. That description found them, and nothing else.
TEST_CASE("A drawn shadow is found and left in; asked, it is removed", "[framestrip][cut][shadow]") {
    const Rgba8 shadow{140, 141, 143, 255};            // the background's grey at 80%
    Image img = backdrop(128, 96, kGrey, 1);
    img.fillRect({40, 60, 70, 12}, shadow);            // under and to the right of the subject: 70 x 12
    img.fillRect({30, 20, 40, 48}, kOutline);
    img.fillRect({32, 22, 36, 44}, kRed);
    // 840 px of shadow, of which the subject covers 30 x 8.
    const int shadowArea = 70 * 12 - 30 * 8;
    SECTION("left in and counted") {
        auto res = cutBackground(img);
        REQUIRE(res);
        CHECK(res.value().shadowPixels == shadowArea);
        CHECK(res.value().image.pixel(100, 66) == shadow);
        CHECK(res.value().bounds == IntRect{30, 20, 80, 52});
        auto one = cutOut(img);
        REQUIRE(one);
        REQUIRE(one.value().notes.size() == 1);
        CHECK(one.value().notes[0].find("drawn shadow") != std::string::npos);
        CHECK(one.value().notes[0].find("600 px") != std::string::npos);
        auto strip = framesToStrip({img, img});
        REQUIRE(strip);
        REQUIRE(strip.value().notes.size() == 1);
        CHECK(strip.value().notes[0].find("drawn shadow") != std::string::npos);
        CHECK(strip.value().notes[0].find("2 of 2 frames") != std::string::npos);
        CHECK(strip.value().frames[1].shadowPixels == shadowArea);
    }
    SECTION("removed when asked") {
        CutOptions o;
        o.shadow = true;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        CHECK(res.value().shadowPixels == shadowArea);
        CHECK(res.value().image.pixel(100, 66).a == 0);
        CHECK(res.value().image.pixel(45, 67) == kOutline);      // the subject is whole
        CHECK(res.value().bounds == IntRect{30, 20, 40, 48});
        CHECK(res.value().pieces == 1);
        auto one = cutOut(img, o);
        REQUIRE(one);
        CHECK(one.value().notes.empty());
    }
}

TEST_CASE("What is not a darker shade of the background beside the subject is not a shadow", "[framestrip][cut][shadow]") {
    SECTION("a dark part of another hue") {
        Image img = backdrop(128, 96, kGrey, 1);
        img.fillRect({30, 20, 40, 48}, kRed);
        img.fillRect({40, 60, 70, 12}, Rgba8{120, 80, 50, 255});     // wood, not grey
        CutOptions o;
        o.shadow = true;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        CHECK(res.value().shadowPixels == 0);
        CHECK(res.value().image.pixel(100, 66) == Rgba8{120, 80, 50, 255});
    }
    SECTION("grey stone inside the subject, away from the background") {
        Image img = backdrop(128, 96, kGrey, 1);
        img.fillRect({20, 10, 90, 76}, kOutline);
        img.fillRect({30, 20, 70, 56}, Rgba8{140, 141, 143, 255});   // the same grey as a shadow, 10 px inside
        CutOptions o;
        o.shadow = true;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        CHECK(res.value().shadowPixels == 0);
        CHECK(res.value().image.pixel(60, 50) == Rgba8{140, 141, 143, 255});
    }
    // Seen on a generated stone wall and a stone base: grey stone behind its outline.
    SECTION("grey stone behind an outline two pixels wide") {
        Image img = backdrop(128, 96, kGrey, 1);
        img.fillRect({20, 10, 90, 76}, kOutline);
        img.fillRect({22, 12, 86, 72}, Rgba8{140, 141, 143, 255});
        CutOptions o;
        o.shadow = true;
        auto res = cutBackground(img, o);
        REQUIRE(res);
        CHECK(res.value().shadowPixels == 0);
        CHECK(res.value().image.pixel(24, 50) == Rgba8{140, 141, 143, 255});
    }
    SECTION("a small dark fleck") {
        Image img = backdrop(128, 96, kGrey, 1);
        img.fillRect({30, 20, 40, 48}, kRed);                         // 1920 px
        img.fillRect({70, 60, 2, 2}, Rgba8{140, 141, 143, 255});      // 4 px: under 0.3% of the subject
        auto res = cutBackground(img);
        REQUIRE(res);
        CHECK(res.value().shadowPixels == 0);
    }
    SECTION("on a black background nothing is darker") {
        Image img = backdrop(128, 96, kBlack, 1);
        img.fillRect({30, 20, 40, 48}, kRed);
        img.fillRect({40, 60, 70, 12}, Rgba8{14, 14, 14, 255});
        auto res = cutBackground(img);
        REQUIRE(res);
        CHECK(res.value().shadowPixels == 0);
        CHECK(res.value().image.pixel(100, 66) == Rgba8{14, 14, 14, 255});
    }
}
