#include "acestudio/core/PixelFx.h"
#include "acestudio/core/PngCodec.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace acestudio;
using namespace acestudio::pixelfx;

namespace {

std::uint32_t key(Rgba8 c) { return (std::uint32_t(c.r) << 16) | (std::uint32_t(c.g) << 8) | c.b; }

long opaque(const Image& img) {
    long n = 0;
    for (const Rgba8& c : img.pixels()) n += c.a ? 1 : 0;
    return n;
}

long differing(const Image& a, const Image& b) {
    long n = 0;
    for (std::size_t i = 0; i < a.pixels().size(); ++i) n += a.pixels()[i] != b.pixels()[i] ? 1 : 0;
    return n;
}

Clip make(const std::string& id, Glow glow = Glow::Dither, const std::string& palette = {}, unsigned seed = 1, int size = 0) {
    Options o;
    o.id = id;
    o.glow = glow;
    o.palette = palette;
    o.seed = seed;
    o.size = size;
    auto c = render(o);
    REQUIRE(c);
    return c.value();
}

} // namespace

TEST_CASE("The effect catalogue is consistent", "[pixelfx]") {
    const auto& list = catalog();
    REQUIRE(list.size() >= 234);
    std::set<std::string> ids, categories;
    for (const Info& i : list) {
        INFO(i.id);
        CHECK(ids.insert(i.id).second);
        CHECK(!i.name.empty());
        CHECK(!i.description.empty());
        CHECK(!paletteRamp(i.palette).empty());
        CHECK(find(i.id) == &i);
        categories.insert(i.category);
    }
    CHECK(categories.size() >= 11);
    CHECK(find("no-such-effect") == nullptr);
    CHECK(paletteRamp("no-such-palette").empty());
    for (const std::string& p : paletteNames()) CHECK(paletteRamp(p).size() == 6);
}

TEST_CASE("Every effect is pixel art: whole pixels, binary alpha, a short palette", "[pixelfx]") {
    // Every colour an effect may use: the ramps and white.
    std::set<std::uint32_t> allowed{0xffffff};
    for (const std::string& p : paletteNames())
        for (const Rgba8& c : paletteRamp(p)) allowed.insert(key(c));
    for (const Info& info : catalog()) {
        INFO(info.id);
        const Clip c = make(info.id);
        REQUIRE(static_cast<int>(c.frames.size()) == info.frames);
        REQUIRE(c.durations.size() == c.frames.size());
        std::set<std::uint32_t> used;
        long most = 0;
        for (const Image& f : c.frames) {
            REQUIRE(f.width() == info.size);
            REQUIRE(f.height() == info.size);
            most = std::max(most, opaque(f));
            for (const Rgba8& px : f.pixels()) {
                REQUIRE((px.a == 0 || px.a == 255));
                if (px.a) used.insert(key(px));
            }
        }
        // Something is drawn, and it does not flood the canvas.
        CHECK(most >= 12);
        CHECK(most <= static_cast<long>(info.size) * info.size * 3 / 4);
        // At most three ramps and white.
        CHECK(used.size() <= 19);
        for (std::uint32_t k : used) CHECK(allowed.count(k) == 1);
    }
}

TEST_CASE("One-shot effects end empty, loops close", "[pixelfx]") {
    for (const Info& info : catalog()) {
        INFO(info.id);
        const Clip c = make(info.id, Glow::None);
        long most = 0;
        for (const Image& f : c.frames) most = std::max(most, opaque(f));
        if (!info.loops) {
            // The last frame is nearly gone: the effect can be removed after it.
            CHECK(opaque(c.frames.back()) * 8 <= most);
        } else {
            // The step from the last frame back to the first is no bigger
            // than the biggest step inside the loop.
            long inside = 0;
            for (std::size_t i = 1; i < c.frames.size(); ++i) inside = std::max(inside, differing(c.frames[i - 1], c.frames[i]));
            CHECK(differing(c.frames.back(), c.frames.front()) <= inside * 3 / 2 + 4);
            // And no frame is empty.
            for (const Image& f : c.frames) CHECK(opaque(f) > 0);
        }
    }
}

TEST_CASE("An effect is repeatable from its seed", "[pixelfx]") {
    for (const char* id : {"firework-burst", "explosion", "portal", "rain"}) {
        INFO(id);
        const Clip a = make(id, Glow::Dither, {}, 7), b = make(id, Glow::Dither, {}, 7), c = make(id, Glow::Dither, {}, 8);
        bool same = true, other = false;
        for (std::size_t i = 0; i < a.frames.size(); ++i) {
            same = same && a.frames[i] == b.frames[i];
            other = other || !(a.frames[i] == c.frames[i]);
        }
        CHECK(same);
        CHECK(other);
    }
}

TEST_CASE("A palette recolours an effect; glow modes", "[pixelfx]") {
    std::set<std::uint32_t> ice{0xffffff};
    for (const Rgba8& c : paletteRamp("ice")) ice.insert(key(c));
    for (const Rgba8& c : paletteRamp("smoke")) ice.insert(key(c));   // explosions keep their smoke
    for (const char* id : {"firework-burst", "explosion", "flame", "magic-burst"}) {
        INFO(id);
        const Clip c = make(id, Glow::Dither, "ice");
        CHECK(c.info.palette == "ice");
        for (const Image& f : c.frames)
            for (const Rgba8& px : f.pixels())
                if (px.a) REQUIRE(ice.count(key(px)) == 1);
    }
    // Soft glow is the only mode with see-through pixels; no glow draws less.
    const Clip soft = make("magic-burst", Glow::Soft), dith = make("magic-burst", Glow::Dither), none = make("magic-burst", Glow::None);
    bool partial = false;
    for (const Rgba8& px : soft.frames[2].pixels()) partial = partial || (px.a > 0 && px.a < 255);
    CHECK(partial);
    CHECK(opaque(dith.frames[2]) > opaque(none.frames[2]));
}

TEST_CASE("Size, length and speed can be chosen, within limits", "[pixelfx]") {
    Options o;
    o.id = "firework-burst";
    o.size = 128;
    o.frames = 60;
    o.fps = 30;
    auto big = render(o);
    REQUIRE(big);
    CHECK(big.value().frames.size() == 60);
    CHECK(big.value().frames[0].width() == 128);
    CHECK(big.value().durations[0] == 33);
    // A bigger canvas has more detail, not bigger pixels.
    const Clip small = make("firework-burst", Glow::None, {}, 1, 48);
    long a = 0, b = 0;
    for (const Image& f : small.frames) a = std::max(a, opaque(f));
    for (const Image& f : big.value().frames) b = std::max(b, opaque(f));
    CHECK(b > a * 2);
    auto bad = [](const char* id, int size, int frames, int fps, const char* palette) {
        Options bo;
        bo.id = id;
        bo.size = size;
        bo.frames = frames;
        bo.fps = fps;
        bo.palette = palette;
        return !render(bo);
    };
    CHECK(bad("firework-burst", 8, 0, 0, ""));
    CHECK(bad("firework-burst", 300, 0, 0, ""));
    CHECK(bad("firework-burst", 0, 2, 0, ""));
    CHECK(bad("firework-burst", 0, 0, 100, ""));
    CHECK(bad("nothing", 0, 0, 0, ""));
    CHECK(bad("flame", 0, 0, 0, "nope"));
}

TEST_CASE("Mirror flips every frame left to right", "[pixelfx]") {
    Options o;
    o.id = "fireball";
    const Clip a = render(o).value();
    o.mirror = true;
    const Clip b = render(o).value();
    REQUIRE(a.frames.size() == b.frames.size());
    for (std::size_t f = 0; f < a.frames.size(); ++f) {
        const int w = a.frames[f].width();
        bool same = true;
        for (int y = 0; y < a.frames[f].height() && same; ++y)
            for (int x = 0; x < w && same; ++x) same = a.frames[f].pixel(x, y) == b.frames[f].pixel(w - 1 - x, y);
        CHECK(same);
    }
    // The head is on the right unmirrored, on the left mirrored.
    long right = 0, left = 0;
    const Image& f0 = a.frames[0];
    for (int y = 0; y < f0.height(); ++y)
        for (int x = 0; x < f0.width(); ++x)
            if (f0.pixel(x, y).r == 255 && f0.pixel(x, y).g == 255 && f0.pixel(x, y).b == 255) (x >= f0.width() / 2 ? right : left)++;
    CHECK(right > left);
}

TEST_CASE("The outline adds one dark colour around shapes and changes nothing else", "[pixelfx]") {
    for (const char* id : {"explosion", "slash", "coin-spin", "heart-pop", "lightning-strike"}) {
        INFO(id);
        Options o;
        o.id = id;
        const Clip plain = render(o).value();
        o.outline = true;
        const Clip lined = render(o).value();
        long lines = 0;
        for (std::size_t f = 0; f < plain.frames.size(); ++f) {
            const Image& a = plain.frames[f];
            const Image& b = lined.frames[f];
            for (int y = 0; y < a.height(); ++y)
                for (int x = 0; x < a.width(); ++x) {
                    const Rgba8 pa = a.pixel(x, y), pb = b.pixel(x, y);
                    REQUIRE((pb.a == 0 || pb.a == 255));
                    if (pb == kOutlineColour) {
                        ++lines;
                        // A line pixel touches the shape on a side.
                        bool touches = false;
                        for (auto [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                            const int nx = x + dx, ny = y + dy;
                            if (nx < 0 || ny < 0 || nx >= b.width() || ny >= b.height()) continue;
                            const Rgba8 n = b.pixel(nx, ny);
                            touches = touches || (n.a && !(n == kOutlineColour));
                        }
                        REQUIRE(touches);
                    } else if (pa.a && !(pa == pb)) {
                        FAIL("a drawn pixel changed at " << x << "," << y);   // only glow may give way to the line
                    }
                }
        }
        CHECK(lines > 60);
    }
}

TEST_CASE("Effects layer on one canvas: a+b draws b over a", "[pixelfx]") {
    Options o;
    o.id = "explosion+shockwave";
    o.glow = Glow::None;
    const Clip both = render(o).value();
    o.id = "explosion";
    const Clip back = render(o).value();
    o.id = "shockwave";
    o.frames = back.info.frames;   // the first effect gives the size, length and speed
    o.fps = back.info.fps;
    o.size = back.info.size;
    o.seed = 1 + 7919;             // the second layer's particle pattern
    const Clip front = render(o).value();
    CHECK(both.info.id == "explosion+shockwave");
    CHECK(both.info.name == "Explosion + Shockwave");
    CHECK(both.info.frames == back.info.frames);
    CHECK(both.info.size == back.info.size);
    CHECK(!both.info.loops);
    REQUIRE(both.frames.size() == back.frames.size());
    for (std::size_t f = 0; f < both.frames.size(); ++f) {
        bool ok = true;
        for (int y = 0; y < both.info.size && ok; ++y)
            for (int x = 0; x < both.info.size && ok; ++x) {
                const Rgba8 top = front.frames[f].pixel(x, y);
                ok = both.frames[f].pixel(x, y) == (top.a ? top : back.frames[f].pixel(x, y));
            }
        CHECK(ok);
    }
    // Two loops still loop; a loop with a one-shot does not.
    o = Options{};
    o.id = "flame+embers";
    CHECK(render(o).value().info.loops);
    o.id = "flame+explosion";
    CHECK(!render(o).value().info.loops);
    // Dithered glow of the upper layer never covers what the lower layer drew.
    o.id = "coin-spin+magic-burst";
    const Clip lit = render(o).value();
    o.id = "coin-spin";
    const Clip coin = render(o).value();
    o.glow = Glow::None;
    o.id = "coin-spin+magic-burst";
    const Clip unlit = render(o).value();
    for (std::size_t f = 0; f < lit.frames.size(); ++f)
        for (int y = 0; y < lit.info.size; ++y)
            for (int x = 0; x < lit.info.size; ++x) {
                const Rgba8 c = coin.frames[f].pixel(x, y), u = unlit.frames[f].pixel(x, y);
                if (c.a && u == c) REQUIRE(lit.frames[f].pixel(x, y) == c);
            }
    // Still pixel art, and the errors are clear.
    for (const Image& f : lit.frames)
        for (const Rgba8& px : f.pixels()) REQUIRE((px.a == 0 || px.a == 255));
    o.id = "flame+nothing";
    CHECK(!render(o));
    o.id = "flame+";
    CHECK(!render(o));
    o.id = "flame+embers+smolder+candle+torch";
    CHECK(!render(o));
}

TEST_CASE("Reverse plays the same frames backwards", "[pixelfx]") {
    Options o;
    o.id = "explosion";
    const Clip a = render(o).value();
    o.reverse = true;
    const Clip b = render(o).value();
    REQUIRE(a.frames.size() == b.frames.size());
    for (std::size_t f = 0; f < a.frames.size(); ++f) CHECK(a.frames[f] == b.frames[a.frames.size() - 1 - f]);
    CHECK(a.durations == b.durations);
}

TEST_CASE("Quarter turns move every pixel and change none", "[pixelfx]") {
    Options o;
    o.id = "fireball";
    const Clip a = render(o).value();
    const int n = a.info.size;
    auto turned = [&](int angle) {
        Options t = o;
        t.angle = angle;
        return render(t).value();
    };
    const Clip down = turned(90), back = turned(180), up = turned(270);
    for (std::size_t f = 0; f < a.frames.size(); ++f) {
        bool ok = true;
        for (int y = 0; y < n && ok; ++y)
            for (int x = 0; x < n && ok; ++x) {
                const Rgba8 c = a.frames[f].pixel(x, y);
                ok = down.frames[f].pixel(n - 1 - y, x) == c && back.frames[f].pixel(n - 1 - x, n - 1 - y) == c &&
                     up.frames[f].pixel(y, n - 1 - x) == c;
            }
        CHECK(ok);
    }
    // The white head leads: at the bottom when turned 90 degrees, at the top at 270.
    auto whiteBelowMiddle = [&](const Image& img) {
        long below = 0, above = 0;
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
                if (img.pixel(x, y) == Rgba8{255, 255, 255, 255}) (y >= n / 2 ? below : above)++;
        return below > above;
    };
    CHECK(whiteBelowMiddle(down.frames[0]));
    CHECK(!whiteBelowMiddle(up.frames[0]));
    // Mirroring happens first, then the turn.
    Options m = o;
    m.mirror = true;
    m.angle = 90;
    const Clip md = render(m).value();
    m.angle = 0;
    const Clip mo = render(m).value();
    CHECK(md.frames[2].pixel(n - 1 - 20, 30) == mo.frames[2].pixel(30, 20));
    o.angle = 45;
    CHECK(!render(o));
}

TEST_CASE("A long effect's sheet wraps onto rows no wider than 4096 px", "[pixelfx]") {
    namespace fs = std::filesystem;
    CHECK(sheetColumns(64, 24) == 24);     // 1536 px: one row
    CHECK(sheetColumns(64, 64) == 64);     // exactly 4096 px
    CHECK(sheetColumns(64, 65) == 64);
    CHECK(sheetColumns(256, 120) == 16);
    CHECK(sheetColumns(96, 4) == 4);
    const fs::path dir = fs::temp_directory_path() / "acestudio_pixelfx_sheet";
    fs::remove_all(dir);
    Options o;
    o.id = "flame";
    o.size = 128;
    o.frames = 40;                         // 5120 px in one row: wraps to 32 + 8
    const Clip c = render(o).value();
    auto files = writeFiles(c, o, dir, false);
    REQUIRE(files);
    auto sheet = readPng(files.value().png);
    REQUIRE(sheet);
    CHECK(sheet.value().width() == 4096);
    CHECK(sheet.value().height() == 256);
    CHECK(sheet.value().copy({128 * 31, 0, 128, 128}) == c.frames[31]);
    CHECK(sheet.value().copy({0, 128, 128, 128}) == c.frames[32]);
    CHECK(sheet.value().copy({128 * 7, 128, 128, 128}) == c.frames[39]);
    // The frame data says where each frame is.
    nlohmann::json doc;
    {
        std::ifstream in(files.value().json);   // closed before the folder is removed (Windows refuses otherwise)
        doc = nlohmann::json::parse(in);
    }
    CHECK(doc["columns"] == 32);
    CHECK(doc["rows"] == 2);
    CHECK(doc["frames"].size() == 40);
    CHECK(doc["frames"][33]["x"] == 128);
    CHECK(doc["frames"][33]["y"] == 128);
    fs::remove_all(dir);
}

TEST_CASE("An effect is saved as a strip, a GIF and frame data", "[pixelfx]") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "acestudio_pixelfx_files";
    fs::remove_all(dir);
    Options o;
    o.id = "hit-spark";
    o.seed = 4;
    const Clip c = render(o).value();
    auto files = writeFiles(c, o, dir, false);
    REQUIRE(files);
    CHECK(fs::file_size(files.value().png) > 100);
    CHECK(fs::file_size(files.value().gif) > 100);
    CHECK(files.value().json.filename() == "hit-spark.json");
    // The strip holds every frame side by side, unchanged.
    auto strip = readPng(files.value().png);
    REQUIRE(strip);
    REQUIRE(strip.value().width() == c.info.size * static_cast<int>(c.frames.size()));
    CHECK(strip.value().copy({c.info.size * 3, 0, c.info.size, c.info.size}) == c.frames[3]);
    // Nothing is replaced unless asked.
    CHECK(!writeFiles(c, o, dir, false));
    CHECK(writeFiles(c, o, dir, true));
    fs::remove_all(dir);
}
