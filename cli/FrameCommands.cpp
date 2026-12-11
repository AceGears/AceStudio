// acestudio-cli frames and cutout: generated pictures to a sprite strip, and
// one picture off its flat background, without AI (core: FrameStrip.h).

#include "CliCommon.h"

#include "acestudio/core/AnimCodec.h"
#include "acestudio/core/AssetFiles.h"
#include "acestudio/core/FileUtil.h"
#include "acestudio/core/FrameStrip.h"
#include "acestudio/core/PngCodec.h"

#include <cstdint>
#include <filesystem>

namespace acestudio::cli {

namespace fs = std::filesystem;

namespace {

// The cut options that frames and cutout share. Returns an error text, or empty.
std::string readCutOptions(const Args& a, const std::string& cmd, frames::CutOptions& cut) {
    if (auto t = a.opt("tolerance")) {
        const auto v = parseInt(*t);
        if (!v || *v < 1 || *v > 255) return cmd + ": --tolerance expects 1 to 255 (the largest channel difference that is still background)";
        cut.tolerance = *v;
    }
    if (auto e = a.opt("edge")) {
        const auto v = parseInt(*e);
        if (!v || *v < 0 || *v > 16) return cmd + ": --edge expects 0 to 16 (pixels of soft edge to trim)";
        cut.edge = *v;
    }
    cut.key = a.flags.count("key") > 0;
    cut.largestOnly = a.flags.count("largest") > 0;
    return {};
}

json colourOrNull(Rgba8 c, bool none) { return none ? json(nullptr) : json(c.toHex(false)); }

} // namespace

// frames <picture1.png> [<picture2.png> ...] --out <folder> [--name frames] [--action walk] [--height H]
//        [--cell WxH] [--margin 1] [--anchor head|centre] [--scale-from N | --fit-each] [--ms 100] [--no-loop]
//        [--mirror] [--colors N] [--tolerance N] [--key] [--edge N] [--largest]
int cmdFrames(const Args& a, Output& out) {
    if (a.positional.size() < 2) return out.fail(kUsage, "frames: expected one or more pictures (one figure each, on a flat background)");
    const auto outDir = a.opt("out");
    if (!outDir) return out.fail(kUsage, "frames: --out (a folder) is required");
    const std::string name = a.opt("name").value_or("frames");
    if (name.empty() || name.find_first_of("/\\:") != std::string::npos) return out.fail(kUsage, "frames: --name is a file name without a folder");

    frames::CutOptions cut;
    if (const std::string err = readCutOptions(a, "frames", cut); !err.empty()) return out.fail(kUsage, err);
    frames::StripOptions strip;
    strip.name = name;
    if (auto action = a.opt("action")) {
        // What the motion is, so that a walk is checked as a walk whatever the files are called.
        if (!motion::actionFromKey(*action)) return out.fail(kUsage, "frames: unknown action '" + *action + "' (walk, run, idle, ...; see animate)");
        strip.name = *action;
    }
    if (auto h = a.opt("height")) {
        const auto v = parseInt(*h);
        if (!v || *v < 1 || *v > 4096) return out.fail(kUsage, "frames: --height expects the figure's height in pixels, 1 to 4096");
        strip.height = *v;
    }
    if (auto cell = a.opt("cell")) {
        const auto x = cell->find('x');
        const auto w = x == std::string::npos ? std::nullopt : parseInt(cell->substr(0, x));
        const auto h = x == std::string::npos ? std::nullopt : parseInt(cell->substr(x + 1));
        if (!w || !h || *w < 1 || *h < 1 || *w > 4096 || *h > 4096) return out.fail(kUsage, "frames: --cell expects WxH, as 80x84");
        strip.cellWidth = *w;
        strip.cellHeight = *h;
    }
    if (auto m = a.opt("margin")) {
        const auto v = parseInt(*m);
        if (!v || *v < 0 || *v > 64) return out.fail(kUsage, "frames: --margin expects 0 to 64");
        strip.margin = *v;
    }
    const std::string anchor = a.opt("anchor").value_or("head");
    if (anchor == "head") strip.anchor = frames::Anchor::Head;
    else if (anchor == "centre" || anchor == "center") strip.anchor = frames::Anchor::Centre;
    else return out.fail(kUsage, "frames: --anchor expects head or centre");
    strip.fitEach = a.flags.count("fit-each") > 0;
    if (auto from = a.opt("scale-from")) {
        const auto v = parseInt(*from);
        if (!v || *v < 1) return out.fail(kUsage, "frames: --scale-from expects a picture number, from 1");
        if (strip.fitEach) return out.fail(kUsage, "frames: --scale-from and --fit-each cannot be used together");
        strip.scaleFrom = *v - 1;
    }
    if (auto ms = a.opt("ms")) {
        const auto v = parseInt(*ms);
        if (!v || *v < 10 || *v > 60000) return out.fail(kUsage, "frames: --ms expects a frame duration, 10 to 60000");
        strip.frameMs = *v;
    }
    if (auto colors = a.opt("colors")) {
        const auto v = parseInt(*colors);
        if (!v || *v < 2 || *v > 256) return out.fail(kUsage, "frames: --colors expects 2 to 256");
        strip.colors = *v;
    }
    strip.mirror = a.flags.count("mirror") > 0;
    strip.loops = a.flags.count("no-loop") == 0;

    std::vector<Image> pictures;
    for (std::size_t i = 1; i < a.positional.size(); ++i) {
        auto img = readPng(a.positional[i]);
        if (!img) return out.fail(img.error());
        pictures.push_back(std::move(img).value());
    }
    auto res = frames::framesToStrip(pictures, cut, strip);
    if (!res) return out.fail(res.error());
    const frames::StripResult& r = res.value();
    const motion::Clip& c = r.clip;

    const std::int64_t stripWidth = std::int64_t{r.cellWidth} * static_cast<std::int64_t>(c.frames.size());
    if (stripWidth > Image::kMaxDimension)
        return out.fail(kUsage, "frames: the strip would be " + std::to_string(stripWidth) + " px wide and an image holds " +
                                    std::to_string(Image::kMaxDimension) + ": use fewer frames, a smaller --height or a narrower --cell");
    const fs::path dir = *outDir;
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path png = dir / (name + ".png"), gif = dir / (name + ".gif"), js = dir / (name + ".json");
    if (!a.force && (fs::exists(png, ec) || fs::exists(gif, ec) || fs::exists(js, ec)))
        return out.fail(kIo, png.string() + " already exists (use --force)");
    Image sheet(r.cellWidth * static_cast<int>(c.frames.size()), r.cellHeight);
    std::vector<AnimFrame> anim;
    for (std::size_t i = 0; i < c.frames.size(); ++i) {
        sheet.blit(c.frames[i], static_cast<int>(i) * r.cellWidth, 0);
        anim.push_back({c.frames[i], c.durations[i]});
    }
    if (auto st = writePng(sheet, png); !st) return out.fail(st.error());
    // A GIF to watch: a strip shows that each frame is clean, only playback shows how it moves.
    auto bytes = encodeGif(anim, c.loops ? 0 : 1);
    if (!bytes) return out.fail(bytes.error());
    if (auto st = writeFileAtomic(gif, bytes.value()); !st) return out.fail(st.error());

    const motion::ClipCheck chk = motion::checkClip(c);
    json sources = json::array();
    for (std::size_t i = 0; i < r.frames.size(); ++i) {
        const frames::StripFrame& f = r.frames[i];
        sources.push_back({{"file", a.positional[i + 1]}, {"bounds", {f.source.x, f.source.y, f.source.w, f.source.h}}, {"scale", f.scale},
                           {"width", f.width}, {"height", f.height}, {"x", f.x}, {"y", f.y},
                           {"background", colourOrNull(f.background, f.alreadyTransparent)}, {"tolerance", f.tolerance},
                           {"specksRemoved", f.specksRemoved}, {"enclosedPatches", f.enclosedPatches}, {"enclosedPixels", f.enclosedPixels},
                           {"touchesEdge", f.touchesEdge}});
    }
    json j{{"name", name}, {"action", a.opt("action") ? json(*a.opt("action")) : json(nullptr)}, {"body", motion::toString(c.body)},
           {"frames", c.frames.size()}, {"frameWidth", r.cellWidth}, {"frameHeight", r.cellHeight}, {"durations", c.durations},
           {"loop", c.loops}, {"image", png.filename().string()}, {"preview", gif.filename().string()},
           {"groundRow", r.groundRow}, {"anchorColumn", r.anchorColumn}, {"anchor", strip.anchor == frames::Anchor::Head ? "head" : "centre"},
           {"sources", sources}, {"notes", r.notes},
           {"check", {{"maxAreaChange", chk.maxAreaChange}, {"minNeighbourIoU", chk.minNeighbourIoU}, {"loopIoU", chk.loopIoU},
                      {"flicker", chk.flicker}, {"floatingFrames", chk.floatingFrames}, {"legChange", chk.legChange},
                      {"sameLegSteps", chk.sameLegSteps}, {"issues", chk.issues}}}};
    if (auto st = writeTextFile(js, j.dump(2)); !st) return out.fail(st.error());
    j["files"] = {png.string(), gif.string(), js.string()};
    std::string human = "Wrote " + png.string() + " and " + gif.string() + " (" + std::to_string(c.frames.size()) + " frames of " +
                        std::to_string(r.cellWidth) + " x " + std::to_string(r.cellHeight) + "; the feet stand on row " +
                        std::to_string(r.groundRow) + ", the " + (strip.anchor == frames::Anchor::Head ? "head" : "figure") +
                        " is centred on column " + std::to_string(r.anchorColumn) + ")\n";
    for (const auto& note : r.notes) human += "note: " + note + "\n";
    for (const auto& issue : chk.issues) human += "check: " + issue + "\n";
    return out.success(j, human);
}

// cutout <picture.png> --out <png> [--tolerance N] [--key] [--edge N] [--largest] [--height H]
int cmdCutout(const Args& a, Output& out) {
    if (a.positional.size() != 2) return out.fail(kUsage, "cutout: expected one picture");
    const auto outPath = a.opt("out");
    if (!outPath) return out.fail(kUsage, "cutout: --out (a PNG) is required");
    frames::CutOptions cut;
    if (const std::string err = readCutOptions(a, "cutout", cut); !err.empty()) return out.fail(kUsage, err);
    int height = 0;
    if (auto h = a.opt("height")) {
        const auto v = parseInt(*h);
        if (!v || *v < 1 || *v > 4096) return out.fail(kUsage, "cutout: --height expects the subject's height in pixels, 1 to 4096");
        height = *v;
    }
    auto img = readPng(a.positional[1]);
    if (!img) return out.fail(img.error());
    auto res = frames::cutOut(img.value(), cut, height);
    if (!res) return out.fail(res.error());
    const frames::CutOut& c = res.value();
    const fs::path png = *outPath;
    std::error_code ec;
    if (!a.force && fs::exists(png, ec)) return out.fail(kIo, png.string() + " already exists (use --force)");
    if (png.has_parent_path()) fs::create_directories(png.parent_path(), ec);
    if (auto st = writePng(c.image, png); !st) return out.fail(st.error());
    const IntRect b = c.cut.bounds;
    json j{{"file", png.string()}, {"width", c.image.width()}, {"height", c.image.height()}, {"source", {b.x, b.y, b.w, b.h}},
           {"scale", c.scale}, {"background", colourOrNull(c.cut.background, c.cut.alreadyTransparent)}, {"tolerance", c.cut.tolerance},
           {"alreadyTransparent", c.cut.alreadyTransparent}, {"pieces", c.cut.pieces}, {"specksRemoved", c.cut.specksRemoved},
           {"enclosedPatches", c.cut.enclosedPatches}, {"enclosedPixels", c.cut.enclosedPixels}, {"touchesEdge", c.cut.touchesEdge},
           {"notes", c.notes}};
    std::string human = "Wrote " + png.string() + " (" + std::to_string(c.image.width()) + " x " + std::to_string(c.image.height());
    if (c.cut.alreadyTransparent) human += "; the picture was cut out already";
    else human += "; background " + c.cut.background.toHex(false) + ", tolerance " + std::to_string(c.cut.tolerance);
    human += ")\n";
    for (const auto& note : c.notes) human += "note: " + note + "\n";
    return out.success(j, human);
}

} // namespace acestudio::cli
