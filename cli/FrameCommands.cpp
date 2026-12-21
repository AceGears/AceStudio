// acestudio-cli frames and cutout: generated pictures to a sprite strip, and
// one picture off its flat background, without AI (core: FrameStrip.h).

#include "CliCommon.h"

#include "acestudio/core/FrameStrip.h"
#include "acestudio/core/ProjectIO.h"
#include "acestudio/core/PngCodec.h"

#include <filesystem>
#include <optional>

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
    cut.shadow = a.flags.count("shadow") > 0;
    return {};
}

json colourOrNull(Rgba8 c, bool none) { return none ? json(nullptr) : json(c.toHex(false)); }

} // namespace

// frames <picture1.png> [<picture2.png> ...] --out <folder> [--name frames] [--action walk] [--height H]
//        [--cell WxH] [--margin 1] [--anchor head|centre] [--view front|side] [--mirror-half] [--no-steady] [--scale-from N | --fit-each] [--ms 100] [--no-loop]
//        [--mirror] [--colors N] [--tolerance N] [--key] [--shadow] [--edge N] [--largest]
//        [--project <file.acestudio> [--tag NAME] [--append]]
int cmdFrames(const Args& a, Output& out) {
    if (a.positional.size() < 2) return out.fail(kUsage, "frames: expected one or more pictures (one figure each, on a flat background)");
    const auto outDir = a.opt("out");
    const auto project = a.opt("project");
    if (!outDir && !project) return out.fail(kUsage, "frames: --out (a folder for the strip) or --project (a project to put it in) is required");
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
    if (const auto view = a.opt("view")) {
        if (*view == "front" || *view == "back") strip.view = frames::View::Front;
        else if (*view == "side") strip.view = frames::View::Side;
        else return out.fail(kUsage, "frames: --view expects front (or back) or side");
    }
    strip.fitEach = a.flags.count("fit-each") > 0;
    strip.mirrorHalf = a.flags.count("mirror-half") > 0;
    strip.steadyHead = a.flags.count("no-steady") == 0;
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

    // The project first: nothing is written when the strip does not fit it.
    std::optional<Document> doc;
    const std::string tag = a.opt("tag").value_or(name);
    if (project) {
        std::error_code ec;
        const bool exists = fs::exists(*project, ec);
        const bool append = a.flags.count("append") > 0;
        if (exists && !append && !a.force)
            return out.fail(kIo, *project + " already exists (use --append to add this strip to it, or --force to replace the project)");
        std::optional<Document> onto;
        if (exists && append) {
            auto loaded = loadProject(*project);
            if (!loaded) return out.fail(loaded.error());
            onto = std::move(loaded).value();
        }
        auto made = frames::stripOnDocument(r, tag, onto ? &*onto : nullptr);
        if (!made) return out.fail(made.error());
        doc = std::move(made).value();
    }
    json j;
    std::string human;
    if (outDir) {
        // The motion is the clip's name; the files have their own.
        auto files = frames::writeStrip(r, fs::path(*outDir), name, std::vector<std::string>(a.positional.begin() + 1, a.positional.end()), a.force);
        if (!files) {
            if (files.error().code == ErrorCode::IoError && files.error().message.find("already exists") != std::string::npos)
                return out.fail(kIo, files.error().message + " (use --force)");
            return out.fail(files.error());
        }
        j = json::parse(files.value().jsonText);
        j["files"] = {files.value().png.string(), files.value().gif.string(), files.value().json.string()};
        human = "Wrote " + files.value().png.string() + " and " + files.value().gif.string() + "\n";
    } else {
        j = {{"name", name}, {"frames", c.frames.size()}, {"frameWidth", r.cellWidth}, {"frameHeight", r.cellHeight},
             {"groundRow", r.groundRow}, {"anchorColumn", r.anchorColumn}, {"notes", r.notes},
             {"view", r.view == frames::View::Front ? "front" : r.view == frames::View::Side ? "side" : "undecided"},
             {"headSymmetry", r.headSymmetry}};
    }
    if (doc) {
        if (auto st = saveProject(*doc, *project); !st) return out.fail(st.error());
        const AnimationTag& t = doc->tags().back();
        j["project"] = {{"path", *project}, {"tag", t.name}, {"firstFrame", t.fromFrame}, {"frames", doc->frameCount()}};
        human += "Wrote " + *project + " (tag " + t.name + ", frames " + std::to_string(t.fromFrame + 1) + " to " + std::to_string(t.toFrame + 1) +
                 " of " + std::to_string(doc->frameCount()) + ")\n";
    }
    const motion::ClipCheck chk = motion::checkClip(c);
    human += std::to_string(c.frames.size()) + " frames of " + std::to_string(r.cellWidth) + " x " + std::to_string(r.cellHeight) +
             "; the feet stand on row " + std::to_string(r.groundRow) + ", the " + (strip.anchor == frames::Anchor::Head ? "head" : "figure") +
             " is centred on column " + std::to_string(r.anchorColumn) + "\n";
    for (const auto& note : r.notes) human += "note: " + note + "\n";
    for (const auto& issue : chk.issues) human += "check: " + issue + "\n";
    return out.success(j, human);
}

// cutout <picture.png> --out <png> [--tolerance N] [--key] [--shadow] [--edge N] [--largest] [--height H]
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
           {"enclosedPatches", c.cut.enclosedPatches}, {"enclosedPixels", c.cut.enclosedPixels}, {"shadowPixels", c.cut.shadowPixels},
           {"touchesEdge", c.cut.touchesEdge},
           {"notes", c.notes}};
    std::string human = "Wrote " + png.string() + " (" + std::to_string(c.image.width()) + " x " + std::to_string(c.image.height());
    if (c.cut.alreadyTransparent) human += "; the picture was cut out already";
    else human += "; background " + c.cut.background.toHex(false) + ", tolerance " + std::to_string(c.cut.tolerance);
    human += ")\n";
    for (const auto& note : c.notes) human += "note: " + note + "\n";
    return out.success(j, human);
}

} // namespace acestudio::cli
