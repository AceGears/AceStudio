#include "acestudio/core/Script.h"

#include "acestudio/core/AssetFiles.h"
#include "acestudio/core/PixelFx.h"
#include "acestudio/core/BlendMode.h"
#include "acestudio/core/AssetTools.h"
#include "acestudio/core/Atlas.h"
#include "acestudio/core/Autotile.h"
#include "acestudio/core/Document.h"
#include "acestudio/core/Editor.h"
#include "acestudio/core/FileUtil.h"
#include "acestudio/core/FrameStrip.h"
#include "acestudio/core/DirectionSet.h"
#include "acestudio/core/Mocap.h"
#include "acestudio/core/MotionLibrary.h"
#include "acestudio/core/PngCodec.h"
#include "acestudio/core/ProjectIO.h"
#include "acestudio/core/RigMotion.h"
#include "acestudio/core/RigTools.h"
#include "acestudio/core/Transform.h"
#include "acestudio/core/Vector.h"
#include "acestudio/core/Version.h"

#include <sol/sol.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <stdexcept>

namespace acestudio {

namespace fs = std::filesystem;

namespace {

struct Runtime {
    ScriptOptions opts;
    std::size_t used = 0;
    std::chrono::steady_clock::time_point start;
    ScriptResult result;
    std::vector<std::unique_ptr<Editor>> owned;   // documents the script created or opened
    std::vector<fs::path> roots;                  // canonical allowed roots
    std::string stopped;                          // set once a limit or cancel stops the script
    // Memory outside the Lua heap, counted against the same limit: images
    // held by the script, and the documents it created, opened or grew.
    std::size_t native = 0;
    std::size_t docs = 0;
    std::size_t hostStart = 0;                    // the host document's size at the start
    lua_State* L = nullptr;
};

thread_local Runtime* tl_runtime = nullptr;

std::size_t total(const Runtime& rt) { return rt.used + rt.native + rt.docs; }

void* limitedAlloc(void* ud, void* ptr, std::size_t osize, std::size_t nsize) {
    auto* rt = static_cast<Runtime*>(ud);
    if (ptr == nullptr) osize = 0;   // osize is a type tag for new blocks
    if (nsize == 0) {
        std::free(ptr);
        rt->used -= osize;
        return nullptr;
    }
    if (nsize > osize && total(*rt) - osize + nsize > rt->opts.limits.memoryBytes) return nullptr;   // Lua raises "not enough memory"
    void* p = std::realloc(ptr, nsize);
    if (p) rt->used = rt->used - osize + nsize;
    return p;
}

Runtime* runtimeOf(lua_State* L) {
    void* ud = nullptr;
    lua_getallocf(L, &ud);
    return static_cast<Runtime*>(ud);
}

// Stops are sticky: once set, every check raises again, and the sandbox's
// pcall / xpcall / coroutine.resume re-raise, so a script cannot catch them.
void countHook(lua_State* L, lua_Debug*) {
    Runtime* rt = runtimeOf(L);
    if (rt->stopped.empty()) {
        if (rt->opts.cancel && rt->opts.cancel->load()) {
            rt->stopped = "the script was cancelled";
        } else if (rt->opts.limits.seconds > 0) {
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - rt->start).count();
            if (s > rt->opts.limits.seconds)
                rt->stopped = "the script ran longer than " + std::to_string(static_cast<int>(rt->opts.limits.seconds)) + " s";
        }
        if (!rt->stopped.empty()) lua_sethook(L, countHook, LUA_MASKCOUNT, 100);
    }
    if (!rt->stopped.empty()) luaL_error(L, "%s", rt->stopped.c_str());
}

[[noreturn]] void fail(const std::string& message) { throw std::runtime_error(message); }

[[noreturn]] void outOfMemory(const Runtime& rt) {
    fail("not enough memory (images and documents count too; the limit is " + std::to_string(rt.opts.limits.memoryBytes >> 20) + " MB)");
}

// Fails before allocating `bytes` more native memory that would not fit.
// Lua's collector does not see native memory, so unreachable images are
// collected first before the limit applies.
void ensureRoom(std::size_t bytes) {
    Runtime* rt = tl_runtime;
    if (!rt || total(*rt) + bytes <= rt->opts.limits.memoryBytes) return;
    if (rt->L) lua_gc(rt->L, LUA_GCCOLLECT);
    if (total(*rt) + bytes > rt->opts.limits.memoryBytes) outOfMemory(*rt);
}

// The native memory of one script-held image, counted while it lives.
class Charge {
public:
    Charge() = default;
    explicit Charge(std::size_t bytes) { take(bytes); }
    Charge(const Charge& o) { take(o.m_bytes); }
    Charge(Charge&& o) noexcept : m_rt(o.m_rt), m_bytes(o.m_bytes) { o.m_bytes = 0; }
    Charge& operator=(const Charge& o) {
        if (this != &o) {
            Charge c(o);
            *this = std::move(c);
        }
        return *this;
    }
    Charge& operator=(Charge&& o) noexcept {
        if (this != &o) {
            release();
            m_rt = o.m_rt;
            m_bytes = o.m_bytes;
            o.m_bytes = 0;
        }
        return *this;
    }
    ~Charge() { release(); }

private:
    void take(std::size_t bytes) {
        m_rt = tl_runtime;
        if (!m_rt || bytes == 0) return;
        ensureRoom(bytes);
        m_rt->native += bytes;
        m_bytes = bytes;
    }
    void release() noexcept {
        if (m_bytes && m_rt && m_rt == tl_runtime) m_rt->native -= m_bytes;
        m_bytes = 0;
    }
    Runtime* m_rt = nullptr;
    std::size_t m_bytes = 0;
};

template <typename T>
T unwrap(Result<T> r) {
    if (!r) fail(r.error().message);
    return std::move(r).value();
}
void check(const Status& s) {
    if (!s) fail(s.error().message);
}

// ---------------------------------------------------------------- paths

fs::path resolvePath(Runtime& rt, const std::string& p) {
    if (rt.roots.empty()) fail("this script may not read or write files");
    fs::path path{std::u8string(p.begin(), p.end())};
    if (path.is_relative()) path = rt.roots.front() / path;
    std::error_code ec;
    path = fs::weakly_canonical(path, ec);
    if (ec) fail("bad path: " + p);
    for (const fs::path& root : rt.roots) {
        auto r = root.begin(), q = path.begin();
        for (; r != root.end() && q != path.end() && *r == *q; ++r, ++q) {}
        if (r == root.end()) return path;
    }
    fail("the script may not use files outside the allowed folders: " + p);
}

// ---------------------------------------------------------------- motion

// The motion ace.retarget and doc:rig_motion take: "preset:NAME" or a
// .bvh/.glb/.gltf file. oneShot: a built-in preset that plays once.
mocap::Motion scriptMotion(Runtime& rt, const std::string& source, bool& oneShot) {
    oneShot = false;
    if (source.rfind("preset:", 0) == 0) {
        const std::string name = source.substr(7);
        auto dir = mocap::defaultPresetDir();
        mocap::Motion m = unwrap(mocap::loadPreset(name, dir ? dir.value() : fs::path()));
        for (const auto& pr : mocap::builtInPresets())
            if (pr.name == name) oneShot = !pr.loops;
        return m;
    }
    return unwrap(mocap::loadMotion(resolvePath(rt, source)));
}

// The camera options view, turn, tilt, roll and perspective; nullopt when
// none is given. turnGiven: a view or a turn was given.
// wings = {"JointA", "JointB"}: the joints a skeleton's wings start at.
std::vector<std::string> wingRootsOpt(const sol::table& t) {
    std::vector<std::string> roots;
    const sol::object w = t.get<sol::object>(std::string("wings"));
    if (w.get_type() == sol::type::lua_nil) return roots;
    if (w.get_type() != sol::type::table) fail("wings is {\"JointA\", \"JointB\"}: the joints the skeleton's wings start at");
    const sol::table list = w.as<sol::table>();
    for (std::size_t i = 1; i <= list.size(); ++i) {
        const auto n = list[i].get<sol::optional<std::string>>();
        if (!n) fail("wings is {\"JointA\", \"JointB\"}: the joints the skeleton's wings start at");
        roots.push_back(*n);
    }
    if (roots.size() != 2) fail("wings is {\"JointA\", \"JointB\"}: the joints the skeleton's wings start at");
    return roots;
}

std::optional<mocap::Camera> cameraOpts(const sol::table& t, bool& turnGiven) {
    std::optional<mocap::Camera> cam;
    turnGiven = false;
    // std::string keys: GCC misreads sol2's string-literal keys here (-Warray-bounds).
    if (auto v = t.get<sol::optional<std::string>>(std::string("view")); v && *v != "auto") {
        cam = mocap::cameraPreset(*v);
        if (!cam) fail("unknown view '" + *v + "'");
        turnGiven = true;
    }
    for (const char* k : {"turn", "tilt", "roll"})
        if (auto v = t.get<sol::optional<double>>(std::string(k))) {
            if (!std::isfinite(*v)) fail(std::string(k) + " must be a number of degrees");
            if (!cam) cam = mocap::Camera{};
            const std::string key = k;
            (key == "turn" ? cam->turn : key == "tilt" ? cam->tilt : cam->roll) = *v;
            if (key == "turn") turnGiven = true;
        }
    if (auto v = t.get<sol::optional<bool>>(std::string("perspective")); v && *v) {
        if (!cam) cam = mocap::Camera{};
        cam->perspective = true;
    }
    return cam;
}

// A path the script writes to: inside the allowed folders.
fs::path writePath(Runtime& rt, const std::string& p) { return resolvePath(rt, p); }

void noteWritten(Runtime& rt, const fs::path& p) { rt.result.written.push_back(p); }

// ---------------------------------------------------------------- colours

int clampByte(double v) { return v < 0 ? 0 : v > 255 ? 255 : static_cast<int>(v + 0.5); }

Rgba8 toColor(const sol::object& o) {
    if (o.is<std::string>()) {
        auto c = Rgba8::fromHex(o.as<std::string>());
        if (!c) fail("bad colour \"" + o.as<std::string>() + "\" (use \"#rrggbb\" or \"#rrggbbaa\")");
        return *c;
    }
    if (o.is<sol::table>()) {
        sol::table t = o.as<sol::table>();
        auto get = [&](const char* k, int i, int def) {
            sol::object v = t[k].get<sol::object>();
            if (v.valid() && v.is<double>()) return clampByte(v.as<double>());
            v = t[i].get<sol::object>();
            if (v.valid() && v.is<double>()) return clampByte(v.as<double>());
            return def;
        };
        return {static_cast<std::uint8_t>(get("r", 1, 0)), static_cast<std::uint8_t>(get("g", 2, 0)), static_cast<std::uint8_t>(get("b", 3, 0)),
                static_cast<std::uint8_t>(get("a", 4, 255))};
    }
    fail("expected a colour (\"#rrggbb\" or {r, g, b, a})");
}

// ---------------------------------------------------------------- types

struct LImage {
    LImage() = default;
    explicit LImage(Image i) : img(std::move(i)), charge(img.byteSize()) {}
    Image img;
    Charge charge;
};

// The drawn views ace.directions and ace.turn_clip take: {s = image, e = image, ...}.
std::vector<directions::DrawnView> drawnViews(const sol::table& drawn) {
    std::vector<directions::DrawnView> views;
    for (const auto& kv : drawn) {
        if (kv.first.get_type() != sol::type::string || !kv.second.is<LImage>())
            fail("views is a table of view name = image (s, se, e, ne, n, nw, w, sw or front, right, back-left, ...)");
        const std::string name = kv.first.as<std::string>();
        const auto turn = directions::viewTurn(name);
        if (!turn) fail("unknown view '" + name + "' (s, se, e, ne, n, nw, w, sw or front, right, back-left, ...)");
        if (static_cast<int>(views.size()) >= directions::kMaxViews) fail("too many views");
        views.push_back({name, *turn, kv.second.as<const LImage&>().img});
    }
    if (views.empty()) fail("views is a table of view name = image; it is empty");
    std::sort(views.begin(), views.end(), [](const auto& x, const auto& y) { return x.turn < y.turn; });
    check(directions::checkViews(views));
    return views;
}

struct LDoc {
    Editor* ed = nullptr;
    bool host = false;   // the app's document: edits mark the result as changed
};

struct LTileset {
    std::vector<Tileset> levels;
};

// The image in a table field, or null.
template <typename Proxy>
const LImage* imageField(Proxy&& proxy) {
    sol::object o = proxy.template get<sol::object>();
    if (!o.valid() || !o.is<LImage>()) return nullptr;
    return &o.as<const LImage&>();
}

void requireCanvas(const LImage& i, int x, int y) {
    if (!i.img.contains(x, y)) fail("pixel (" + std::to_string(x) + ", " + std::to_string(y) + ") is outside the " +
                                    std::to_string(i.img.width()) + "x" + std::to_string(i.img.height()) + " image");
}

Rgba8 over(Rgba8 dst, Rgba8 src) {
    if (src.a == 255 || dst.a == 0) return src;
    if (src.a == 0) return dst;
    const int a = src.a, b = dst.a * (255 - a) / 255, oa = a + b;
    auto ch = [&](int s, int d) { return static_cast<std::uint8_t>((s * a + d * b + oa / 2) / oa); };
    return {ch(src.r, dst.r), ch(src.g, dst.g), ch(src.b, dst.b), static_cast<std::uint8_t>(oa)};
}

Editor& editorOf(LDoc& d) {
    if (!d.ed) fail("the document is closed");
    return *d.ed;
}

std::size_t docBytes(const Editor& ed) {
    std::size_t n = ed.history().memoryBytes();
    const Document& doc = ed.document();
    for (const auto& l : doc.layers())
        for (int f = 0; f < doc.frameCount(); ++f)
            if (const Cel* c = doc.cel(l.id, f)) n += c->image.byteSize();
    return n;
}

// Recounts the documents' memory after a change; fails when over the limit
// (the change is then rolled back with the rest of the script).
void recountDocs(Runtime& rt) {
    std::size_t n = 0;
    for (const auto& e : rt.owned) n += docBytes(*e);
    if (rt.opts.document) {
        const std::size_t host = docBytes(*rt.opts.document);
        if (host > rt.hostStart) n += host - rt.hostStart;
    }
    rt.docs = n;
    if (total(rt) > rt.opts.limits.memoryBytes) outOfMemory(rt);
}

void touched(Runtime& rt, LDoc& d) {
    if (d.host) rt.result.documentChanged = true;
    recountDocs(rt);
}

LayerId layerArg(Editor& ed, int index) {
    const auto& layers = ed.document().layers();
    if (index < 0 || index >= static_cast<int>(layers.size())) fail("there is no layer " + std::to_string(index));
    return layers[static_cast<std::size_t>(index)].id;
}

// A table's key/value pairs (collected first, so nothing throws while Lua
// walks the table).
std::vector<std::pair<sol::object, sol::object>> tableEntries(const sol::table& t) {
    std::vector<std::pair<sol::object, sol::object>> out;
    t.for_each([&out](const sol::object& k, const sol::object& v) { out.emplace_back(k, v); });
    return out;
}

// Lua values <-> JSON, for the file-form data (rigs, vector shapes).
// Tables with keys 1..n become arrays (an empty table too), others objects
// with string keys; whole numbers become integers.
nlohmann::json luaToJson(const sol::object& o, int depth = 0) {
    if (depth > 32) fail("data is nested too deeply");
    switch (o.get_type()) {
    case sol::type::lua_nil:
    case sol::type::none: return nullptr;
    case sol::type::boolean: return o.as<bool>();
    case sol::type::number: {
        const double d = o.as<double>();
        if (!std::isfinite(d)) fail("numbers must be finite");
        // Whole numbers as the JSON parser would read them: unsigned when >= 0.
        if (d == std::floor(d) && d >= 0 && d < 9.0e15) return static_cast<unsigned long long>(d);
        if (d == std::floor(d) && d > -9.0e15) return static_cast<long long>(d);
        return d;
    }
    case sol::type::string: return o.as<std::string>();
    case sol::type::table: {
        const sol::table t = o.as<sol::table>();
        const std::size_t n = t.size();
        const auto entries = tableEntries(t);
        const bool numeric = std::all_of(entries.begin(), entries.end(),
                                         [](const auto& kv) { return kv.first.get_type() == sol::type::number; });
        if (numeric && entries.size() == n) {
            nlohmann::json a = nlohmann::json::array();
            for (std::size_t i = 1; i <= n; ++i) a.push_back(luaToJson(t.get<sol::object>(i), depth + 1));
            return a;
        }
        nlohmann::json obj = nlohmann::json::object();
        for (const auto& [key, value] : entries) {
            if (key.get_type() != sol::type::string) fail("a table mixes list items and named fields");
            obj[key.as<std::string>()] = luaToJson(value, depth + 1);
        }
        return obj;
    }
    default: fail("only nil, booleans, numbers, strings and tables can be data");
    }
}

sol::object jsonToLua(sol::state_view lv, const nlohmann::json& j) {
    switch (j.type()) {
    case nlohmann::json::value_t::boolean: return sol::make_object(lv, j.get<bool>());
    case nlohmann::json::value_t::number_integer: return sol::make_object(lv, j.get<long long>());
    case nlohmann::json::value_t::number_unsigned: return sol::make_object(lv, static_cast<long long>(j.get<unsigned long long>()));
    case nlohmann::json::value_t::number_float: return sol::make_object(lv, j.get<double>());
    case nlohmann::json::value_t::string: return sol::make_object(lv, j.get<std::string>());
    case nlohmann::json::value_t::array: {
        sol::table t = lv.create_table(static_cast<int>(j.size()), 0);
        int i = 1;
        for (const auto& v : j) t[i++] = jsonToLua(lv, v);
        return t;
    }
    case nlohmann::json::value_t::object: {
        sol::table t = lv.create_table();
        for (const auto& [k, v] : j.items()) t[k] = jsonToLua(lv, v);
        return t;
    }
    default: return sol::make_object(lv, sol::lua_nil);
    }
}

// {turn = {["bone name"] = degrees, ...}, stretch = {["bone name"] = factor, ...}, dx = 0, dy = 0} as a RigPose.
RigPose poseArg(const Rig& rig, const sol::optional<sol::table>& t) {
    RigPose p;
    if (!t) return p;
    if (auto turn = (*t)["turn"].get<sol::optional<sol::table>>()) {
        for (const auto& [key, value] : tableEntries(*turn)) {
            if (key.get_type() != sol::type::string || value.get_type() != sol::type::number)
                fail("pose turn is {[\"bone name\"] = degrees, ...}");
            const Bone* b = rig.bone(key.as<std::string>());
            if (!b) fail("the rig has no bone \"" + key.as<std::string>() + "\"");
            p.turn[b->id] = value.as<double>() * 3.14159265358979323846 / 180.0;
        }
    }
    if (auto stretch = (*t)["stretch"].get<sol::optional<sol::table>>()) {
        for (const auto& [key, value] : tableEntries(*stretch)) {
            if (key.get_type() != sol::type::string || value.get_type() != sol::type::number)
                fail("pose stretch is {[\"bone name\"] = factor, ...}");
            const Bone* b = rig.bone(key.as<std::string>());
            if (!b) fail("the rig has no bone \"" + key.as<std::string>() + "\"");
            const double s = value.as<double>();
            if (!(s >= Rig::kMinStretch && s <= Rig::kMaxStretch)) fail("a pose stretch is 0.1 to 4 (1 = as drawn)");
            p.stretch[b->id] = s;
        }
    }
    p.dx = (*t)["dx"].get_or(0.0);
    p.dy = (*t)["dy"].get_or(0.0);
    return p;
}

const Rig& rigOf(Editor& ed) {
    if (!ed.document().rig()) fail("the document has no rig");
    return *ed.document().rig();
}

void frameArg(Editor& ed, int frame) {
    if (frame < 0 || frame >= ed.document().frameCount()) fail("there is no frame " + std::to_string(frame));
}

std::optional<AutotileScheme> schemeArg(const std::string& s) { return autotileSchemeFromString(s); }

unsigned enginesFrom(const sol::table& opts) {
    sol::optional<std::string> e = opts["engines"];
    return e ? unwrap(parseEngineTargets(*e)) : kEngineNone;
}

void bind(sol::state_view lua, Runtime& rt) {
    sol::table ace = lua.create_named_table("ace");
    ace["version"] = std::string(kVersionString);
    ace["lua"] = luaVersion();

    auto emit = [&rt](const std::string& s) {
        rt.result.output += s;
        if (rt.opts.output) rt.opts.output(s);
    };
    lua.set_function("print", [emit](sol::variadic_args va, sol::this_state ts) {
        sol::state_view lv(ts);
        sol::protected_function tostr = lv["tostring"].get<sol::protected_function>();
        std::string line;
        bool first = true;
        for (auto v : va) {
            if (!first) line += "\t";
            first = false;
            sol::protected_function_result r = tostr(v);
            line += r.valid() ? r.get<std::string>() : std::string("?");
        }
        emit(line + "\n");
    });
    ace["log"] = lua["print"];

    // ---- Image
    lua.new_usertype<LImage>("Image", sol::no_constructor,
        "width", sol::readonly_property([](const LImage& i) { return i.img.width(); }),
        "height", sol::readonly_property([](const LImage& i) { return i.img.height(); }),
        "get", [](const LImage& i, int x, int y) {
            requireCanvas(i, x, y);
            const Rgba8 c = i.img.pixel(x, y);
            return std::make_tuple(int(c.r), int(c.g), int(c.b), int(c.a));
        },
        "hex", [](const LImage& i, int x, int y) {
            requireCanvas(i, x, y);
            std::string h = i.img.pixel(x, y).toHex(true);
            for (char& ch : h) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return h;
        },
        "set", [](LImage& i, int x, int y, sol::object c) {
            requireCanvas(i, x, y);
            i.img.setPixel(x, y, toColor(c));
        },
        "fill", [](LImage& i, sol::object c) { i.img.fill(toColor(c)); },
        "rect", [](LImage& i, int x, int y, int w, int h, sol::object c) { i.img.fillRect({x, y, w, h}, toColor(c)); },
        "line", [](LImage& i, int x0, int y0, int x1, int y1, sol::object c) {
            const Rgba8 col = toColor(c);
            const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
            int err = dx + dy;
            for (int guard = 0; guard < 1 << 20; ++guard) {
                i.img.setPixel(x0, y0, col);
                if (x0 == x1 && y0 == y1) break;
                const int e2 = 2 * err;
                if (e2 >= dy) { err += dy; x0 += sx; }
                if (e2 <= dx) { err += dx; y0 += sy; }
            }
        },
        "copy", [](const LImage& i, sol::optional<int> x, sol::optional<int> y, sol::optional<int> w, sol::optional<int> h) {
            if (!x) return LImage{i.img};
            return LImage{i.img.copy({*x, y.value_or(0), w.value_or(i.img.width()), h.value_or(i.img.height())})};
        },
        "blit", [](LImage& i, const LImage& src, int x, int y) { i.img.blit(src.img, x, y); },
        "draw", [](LImage& i, const LImage& src, int x, int y) {
            for (int sy = 0; sy < src.img.height(); ++sy)
                for (int sx = 0; sx < src.img.width(); ++sx)
                    if (i.img.contains(x + sx, y + sy)) i.img.setPixel(x + sx, y + sy, over(i.img.pixel(x + sx, y + sy), src.img.pixel(sx, sy)));
        },
        "scale", [](const LImage& i, int w, int h) {
            if (w > 0 && h > 0) ensureRoom(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
            return LImage{unwrap(scaleNearest(i.img, w, h))};
        },
        "flip", [](const LImage& i, sol::optional<std::string> axis) {
            return LImage{axis.value_or("h") == "v" ? flipVertical(i.img) : flipHorizontal(i.img)};
        },
        "rotate", [](const LImage& i, int degrees) {
            const int d = ((degrees % 360) + 360) % 360;
            if (d == 90) return LImage{rotate90(i.img, true)};
            if (d == 180) return LImage{rotate180(i.img)};
            if (d == 270) return LImage{rotate90(i.img, false)};
            if (d == 0) return LImage{i.img};
            fail("rotate takes 90, 180 or 270");
        },
        "outline", [](const LImage& i, sol::object c, sol::optional<bool> diagonal) {
            return LImage{outline(i.img, toColor(c), OutlineMode::Outside, diagonal.value_or(false))};
        },
        "save", [&rt](const LImage& i, const std::string& path) {
            const fs::path p = writePath(rt, path);
            check(writePng(i.img, p));
            noteWritten(rt, p);
        });
    ace["image"] = [](int w, int h, sol::optional<sol::object> c) {
        if (w < 1 || h < 1 || w > 16384 || h > 16384) fail("image size must be 1..16384");
        ensureRoom(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
        Image img(w, h);
        if (c && c->valid() && c->get_type() != sol::type::lua_nil) img.fill(toColor(*c));
        return LImage{std::move(img)};
    };
    ace["load_png"] = [&rt](const std::string& path) { return LImage{unwrap(readPng(resolvePath(rt, path)))}; };
    ace["write_text"] = [&rt](const std::string& path, const std::string& text) {
        const fs::path p = writePath(rt, path);
        check(writeTextFile(p, text));
        noteWritten(rt, p);
    };

    // ---- Document
    sol::usertype<LDoc> docType = lua.new_usertype<LDoc>("Document", sol::no_constructor,
        "width", sol::readonly_property([](LDoc& d) { return editorOf(d).document().width(); }),
        "height", sol::readonly_property([](LDoc& d) { return editorOf(d).document().height(); }),
        "frames", sol::readonly_property([](LDoc& d) { return editorOf(d).document().frameCount(); }),
        "layers", [](LDoc& d, sol::this_state ts) {
            sol::state_view lv(ts);
            sol::table t = lv.create_table();
            int i = 0;
            for (const auto& l : editorOf(d).document().layers()) {
                sol::table e = lv.create_table_with("index", i, "name", l.name, "visible", l.visible, "opacity", int(l.opacity),
                                                    "group", l.kind == LayerKind::Group);
                e["locked"] = l.locked;
                e["blend"] = std::string(toString(l.blend));
                e["id"] = static_cast<long long>(l.id);   // rigs and vector data name layers by id
                t[i + 1] = e;
                ++i;
            }
            return t;
        },
        "add_layer", [&rt](LDoc& d, sol::optional<std::string> name) {
            Editor& ed = editorOf(d);
            unwrap(ed.addLayer(name.value_or("Layer")));
            touched(rt, d);
            // New layers go on top: report its index.
            const auto& layers = ed.document().layers();
            return static_cast<int>(layers.size()) - 1;
        },
        "cel", [](LDoc& d, int layer, int frame) {
            Editor& ed = editorOf(d);
            frameArg(ed, frame);
            const LayerId id = layerArg(ed, layer);
            Image full(ed.document().width(), ed.document().height());
            if (const Cel* c = ed.document().cel(id, frame)) full.blit(c->image, c->x, c->y);
            return LImage{std::move(full)};
        },
        "set_cel", [&rt](LDoc& d, int layer, int frame, const LImage& img, sol::optional<int> x, sol::optional<int> y) {
            Editor& ed = editorOf(d);
            frameArg(ed, frame);
            check(ed.setCelImage(layerArg(ed, layer), frame, img.img, x.value_or(0), y.value_or(0)));
            touched(rt, d);
        },
        "set_layer", [&rt](LDoc& d, int layer, sol::table props) {
            Editor& ed = editorOf(d);
            const LayerId id = layerArg(ed, layer);
            if (auto n = props.get<sol::optional<std::string>>(std::string("name"))) check(ed.renameLayer(id, *n));
            if (auto v = props.get<sol::optional<bool>>(std::string("visible"))) check(ed.setLayerVisible(id, *v));
            if (auto l = props.get<sol::optional<bool>>(std::string("locked"))) check(ed.setLayerLocked(id, *l));
            if (auto o = props.get<sol::optional<double>>(std::string("opacity"))) {
                if (*o < 0 || *o > 255) fail("opacity is 0..255");
                check(ed.setLayerOpacity(id, static_cast<std::uint8_t>(*o + 0.5)));
            }
            if (auto b = props.get<sol::optional<std::string>>(std::string("blend"))) {
                auto mode = blendModeFromString(*b);
                if (!mode) fail("unknown blend mode \"" + *b + "\"");
                check(ed.setLayerBlend(id, *mode));
            }
            touched(rt, d);
        },
        "remove_layer", [&rt](LDoc& d, int layer) {
            Editor& ed = editorOf(d);
            if (ed.document().layers().size() < 2) fail("a document keeps at least one layer");
            check(ed.removeLayer(layerArg(ed, layer)));
            touched(rt, d);
        },
        "remove_frame", [&rt](LDoc& d, int frame) {
            Editor& ed = editorOf(d);
            frameArg(ed, frame);
            if (ed.document().frameCount() < 2) fail("a document keeps at least one frame");
            check(ed.removeFrame(frame));
            touched(rt, d);
        },
        "palette", [](LDoc& d, sol::this_state ts) {
            sol::state_view lv(ts);
            sol::table t = lv.create_table();
            int i = 1;
            for (const Rgba8 c : editorOf(d).document().palette().colors()) {
                std::string h = c.toHex(true);
                for (char& ch : h) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                t[i++] = h;
            }
            return t;
        },
        "set_palette", [&rt](LDoc& d, sol::table colors) {
            Editor& ed = editorOf(d);
            Palette p(ed.document().palette().name());
            for (std::size_t i = 1; i <= colors.size(); ++i) check(p.add(toColor(colors[i].get<sol::object>())));
            check(ed.replacePalette(std::move(p), "Script: Set Palette"));
            touched(rt, d);
        },
        "add_frame", [&rt](LDoc& d, sol::optional<int> ms) {
            Editor& ed = editorOf(d);
            const int at = unwrap(ed.insertFrame(ed.document().frameCount(), ms.value_or(100)));
            touched(rt, d);
            return at;
        },
        "duration", [](LDoc& d, int frame) {
            Editor& ed = editorOf(d);
            frameArg(ed, frame);
            return ed.document().frames()[static_cast<std::size_t>(frame)].durationMs;
        },
        "set_duration", [&rt](LDoc& d, int frame, int ms) {
            Editor& ed = editorOf(d);
            frameArg(ed, frame);
            check(ed.setFrameDuration(frame, ms));
            touched(rt, d);
        },
        "add_tag", [&rt](LDoc& d, const std::string& name, int from, int to, sol::optional<std::string> dir) {
            Editor& ed = editorOf(d);
            AnimationTag t;
            t.name = name;
            t.fromFrame = from;
            t.toFrame = to;
            if (dir) {
                auto pd = directionFromString(*dir);
                if (!pd) fail("direction must be forward, reverse or pingpong");
                t.direction = *pd;
            }
            unwrap(ed.addTag(t));
            touched(rt, d);
        },
        "tags", [](LDoc& d, sol::this_state ts) {
            sol::state_view lv(ts);
            sol::table t = lv.create_table();
            int i = 1;
            for (const auto& tag : editorOf(d).document().tags())
                t[i++] = lv.create_table_with("name", tag.name, "from", tag.fromFrame, "to", tag.toFrame, "direction", std::string(toString(tag.direction)));
            return t;
        },
        "composite", [](LDoc& d, sol::optional<int> frame) {
            Editor& ed = editorOf(d);
            const int f = frame.value_or(0);
            frameArg(ed, f);
            return LImage{ed.document().composite(f)};
        },
        "save", [&rt](LDoc& d, const std::string& path) {
            const fs::path p = writePath(rt, path);
            check(saveProject(editorOf(d).document(), p));
            noteWritten(rt, p);
        },
        "export_sheet", [&rt](LDoc& d, const std::string& path, sol::optional<sol::table> opts) {
            SheetOptions so;
            AssetWriteOptions wo;
            FrameRange range;
            if (opts) {
                const std::string layout = (*opts)["layout"].get_or(std::string("horizontal"));
                so.layout = layout == "grid" ? SheetLayout::Grid : layout == "vertical" ? SheetLayout::Vertical
                          : layout == "packed" ? SheetLayout::Packed : SheetLayout::Horizontal;
                so.trim = (*opts)["trim"].get_or(false);
                so.scale = (*opts)["scale"].get_or(1);
                range.tag = (*opts)["tag"].get_or(std::string());
                wo.engines = enginesFrom(*opts);
                wo.overwrite = (*opts)["overwrite"].get_or(false);
            }
            const WrittenFiles w = unwrap(writeSheetFiles(editorOf(d).document(), range, so, writePath(rt, path), wo));
            for (const auto& f : w.files) noteWritten(rt, f);
            return static_cast<int>(w.files.size());
        });
    // ---- Rig (ADR-ANIM-004): the file form of docs/project-format.md
    docType["rig"] = [](LDoc& d, sol::this_state ts) -> sol::object {
        const auto& rig = editorOf(d).document().rig();
        if (!rig) return sol::make_object(sol::state_view(ts), sol::lua_nil);
        return jsonToLua(sol::state_view(ts), rigs::toJson(*rig));
    };
    docType["set_rig"] = [&rt](LDoc& d, sol::object data) {
        Editor& ed = editorOf(d);
        if (data.get_type() == sol::type::lua_nil || data.get_type() == sol::type::none) {
            check(ed.setRig(std::nullopt, "Script: Remove Rig"));
        } else {
            check(ed.setRig(unwrap(rigs::fromJson(luaToJson(data))), "Script: Set Rig"));
        }
        touched(rt, d);
    };
    docType["auto_rig"] = [&rt](LDoc& d, int layer, sol::optional<sol::table> opts, sol::this_state ts) {
        Editor& ed = editorOf(d);
        int frame = 0;
        rigs::AutoRigOptions ao;
        if (opts) {
            frame = (*opts)["frame"].get_or(0);
            if (auto as = (*opts)["as"].get<sol::optional<std::string>>()) {
                const auto b = rigs::autoRigBodyFromString(*as);
                if (!b) fail("as must be auto, legs, wings or fins");
                ao.body = *b;
            }
            // arms = {{x, y, w, h}, ...}: arms the analysis missed, in canvas pixels.
            if (auto arms = (*opts)["arms"].get<sol::optional<sol::table>>()) {
                for (std::size_t i = 1; i <= arms->size(); ++i) {
                    const auto box = (*arms)[i].get<sol::optional<sol::table>>();
                    if (!box || box->size() != 4) fail("arms is a list of {x, y, w, h} boxes");
                    int v[4];
                    for (int k = 0; k < 4; ++k) {
                        const auto n = (*box)[k + 1].get<sol::optional<int>>();
                        if (!n) fail("arms is a list of {x, y, w, h} boxes");
                        v[k] = *n;
                    }
                    ao.arms.push_back({v[0], v[1], v[2], v[3]});
                }
            }
        }
        frameArg(ed, frame);
        auto r = unwrap(rigs::autoRig(ed.document(), layerArg(ed, layer), frame, ao));
        check(ed.replaceDocument(std::move(r.document), "Script: Auto-Rig"));
        touched(rt, d);
        sol::state_view lv(ts);
        sol::table notes = lv.create_table();
        int i = 1;
        for (const auto& n : r.notes) notes[i++] = n;
        return notes;
    };
    docType["pose_rig"] = [&rt](LDoc& d, int frame, sol::optional<sol::table> pose, sol::optional<int> rest) {
        Editor& ed = editorOf(d);
        frameArg(ed, frame);
        const Rig& rig = rigOf(ed);
        const int from = rest.value_or(rig.restFrame);
        frameArg(ed, from);
        auto baked = unwrap(rigs::bakePose(ed.document(), from, frame, poseArg(rig, pose)));
        check(ed.replaceDocument(std::move(baked), "Script: Pose Rig"));
        touched(rt, d);
    };
    docType["key_rig"] = [&rt](LDoc& d, int frame, sol::optional<sol::table> pose, sol::optional<std::string> curveName,
                               sol::optional<sol::table> bezier) {
        Editor& ed = editorOf(d);
        frameArg(ed, frame);
        Rig rig = rigOf(ed);
        Curve curve;
        if (curveName) {
            const auto type = rigs::curveFromString(*curveName);
            if (!type) fail("unknown curve \"" + *curveName + "\"");
            curve.type = *type;
        }
        if (curve.type == CurveType::Bezier) {
            if (!bezier || bezier->size() != 4) fail("a bezier curve needs {x1, y1, x2, y2}");
            curve.x1 = (*bezier)[1].get<double>();
            curve.y1 = (*bezier)[2].get<double>();
            curve.x2 = (*bezier)[3].get<double>();
            curve.y2 = (*bezier)[4].get<double>();
        }
        check(rigs::setKey(rig, frame, poseArg(rig, pose), curve));
        check(ed.setRig(std::move(rig), "Script: Set Key"));
        touched(rt, d);
    };
    docType["unkey_rig"] = [&rt](LDoc& d, int frame) {
        Editor& ed = editorOf(d);
        Rig rig = rigOf(ed);
        check(rigs::removeKey(rig, frame));
        check(ed.setRig(std::move(rig), "Script: Remove Key"));
        touched(rt, d);
    };
    // doc:rig_motion("preset:walk" | "motion.bvh" | "motion.glb", {view=, turn=, tilt=, roll=,
    //   perspective=, start=, length=, fps=, frames=, amount=, travel=, loop=, first=,
    //   absolute_arms=, bake=, bones = {["rig bone"] = "Joint"}, facing = "left"|"right",
    //   legs = {[0] = "hind-near", [1] = "hind-far", ...}}) -> {first=, last=, keys=,
    //   frames_added=, matched = {["rig bone"] = "what drives it"}, notes = {...}}
    docType["rig_motion"] = [&rt](LDoc& d, const std::string& source, sol::optional<sol::table> opts, sol::this_state ts) {
        Editor& ed = editorOf(d);
        const mocap::Camera drawn = rigs::drawnCamera(rigOf(ed));
        bool oneShot = false;
        const mocap::Motion motion = scriptMotion(rt, source, oneShot);
        rigs::MotionKeysOptions o;
        o.loop = !oneShot;
        bool bake = false;
        if (opts) {
            const sol::table& t = *opts;
            bool turnGiven = false;
            o.camera = cameraOpts(t, turnGiven);
            if (o.camera && !turnGiven) o.camera->turn = drawn.turn;   // a tilt alone keeps the drawn side
            o.start = std::max(0.0, t["start"].get_or(0.0));
            o.length = std::max(0.0, t["length"].get_or(0.0));
            o.fps = std::clamp(t["fps"].get_or(12), 1, 60);
            o.frames = std::clamp(t["frames"].get_or(0), 0, 240);
            o.amount = std::clamp(t["amount"].get_or(1.0), 0.25, 2.0);
            o.inPlace = !t["travel"].get_or(false);
            o.loop = t["loop"].get_or(o.loop);
            o.armsFromDrawing = !t["absolute_arms"].get_or(false);
            o.wingRoots = wingRootsOpt(t);
            bake = t["bake"].get_or(false);
            if (sol::optional<int> f = t["first"]) {
                if (*f < 0) fail("first must be a frame number");
                o.first = *f;
            }
            if (auto bs = t["bones"].get<sol::optional<sol::table>>())
                for (const auto& [key, value] : tableEntries(*bs)) {
                    if (key.get_type() != sol::type::string || value.get_type() != sol::type::string)
                        fail("bones is {[\"rig bone\"] = \"Joint\", ...} (Joint: Hips, LThigh, RShin, LUpperArm, ...)");
                    const auto joint = mocap::boneFromString(value.as<std::string>());
                    if (!joint) fail("unknown joint \"" + value.as<std::string>() + "\" (Hips, LThigh, RShin, LUpperArm, ...)");
                    o.bones.emplace_back(key.as<std::string>(), *joint);
                }
            if (sol::optional<std::string> f = t["facing"]) {
                if (*f == "left") o.facing = -1;
                else if (*f == "right") o.facing = 1;
                else fail("facing must be \"left\" or \"right\"");
            }
            if (auto ls = t["legs"].get<sol::optional<sol::table>>())
                for (const auto& [key, value] : tableEntries(*ls)) {
                    const bool whole = key.get_type() == sol::type::number && key.as<double>() == std::floor(key.as<double>()) &&
                                       key.as<double>() >= 0 && key.as<double>() < 1000;
                    const auto q = value.get_type() == sol::type::string ? rigs::quadLegFromString(value.as<std::string>()) : std::nullopt;
                    if (!whole || !q) fail("legs is {[0] = \"hind-near\", [1] = \"hind-far\", [2] = \"front-near\", [3] = \"front-far\"}");
                    o.legs.emplace_back(static_cast<int>(key.as<double>()), *q);
                }
        }
        auto r = unwrap(rigs::keysFromMotion(ed.document(), motion, o));
        const int last = r.first + r.count - 1;
        if (bake) check(ed.replaceDocument(unwrap(rigs::bakeKeys(r.document, r.first, last)), "Script: Rig Motion"));
        else check(ed.replaceDocument(std::move(r.document), "Script: Rig Motion"));
        touched(rt, d);
        sol::state_view lv(ts);
        sol::table res = lv.create_table();
        res["first"] = r.first;
        res["last"] = last;
        res["keys"] = r.count;
        res["frames_added"] = r.framesAdded;
        sol::table matched = lv.create_table();
        for (const auto& [bone, what] : r.matched) matched[bone] = what;
        res["matched"] = matched;
        sol::table notes = lv.create_table();
        int i = 1;
        for (const auto& n : r.notes) notes[i++] = n;
        res["notes"] = notes;
        return res;
    };
    docType["bake_rig"] = [&rt](LDoc& d, sol::optional<int> first, sol::optional<int> last) {
        Editor& ed = editorOf(d);
        (void)rigOf(ed);
        auto baked = unwrap(rigs::bakeKeys(ed.document(), first.value_or(0), last.value_or(-1)));
        check(ed.replaceDocument(std::move(baked), "Script: Bake Keys"));
        touched(rt, d);
    };

    // ---- Vector shapes (ADR-ANIM-005): the file form of docs/project-format.md
    docType["vector_shapes"] = [](LDoc& d, int layer, int frame, sol::this_state ts) -> sol::object {
        Editor& ed = editorOf(d);
        frameArg(ed, frame);
        const auto* shapes = ed.document().vectorShapes(layerArg(ed, layer), frame);
        sol::state_view lv(ts);
        if (!shapes) return lv.create_table();
        return jsonToLua(lv, vectors::toJson(*shapes));
    };
    docType["set_vector_shapes"] = [&rt](LDoc& d, int layer, int frame, sol::table shapes) {
        Editor& ed = editorOf(d);
        frameArg(ed, frame);
        auto parsed = unwrap(vectors::fromJson(luaToJson(shapes)));
        check(ed.setVectorShapes(layerArg(ed, layer), frame, std::move(parsed), "Script: Set Vector Shapes"));
        touched(rt, d);
    };
    docType["rasterize_vectors"] = [&rt](LDoc& d, int layer, int frame) {
        Editor& ed = editorOf(d);
        frameArg(ed, frame);
        check(ed.rasterizeVectorShapes(layerArg(ed, layer), frame));
        touched(rt, d);
    };

    // ---- Palette lock (ADR-ANIM-006)
    docType["palette_locked"] = [](LDoc& d) { return editorOf(d).document().paletteLocked(); };
    docType["lock_palette"] = [&rt](LDoc& d, sol::optional<bool> locked) {
        check(editorOf(d).setPaletteLocked(locked.value_or(true)));
        touched(rt, d);
    };
    docType["off_palette"] = [](LDoc& d) { return static_cast<long long>(editorOf(d).document().offPalettePixels()); };
    docType["conform_palette"] = [&rt](LDoc& d) {
        const std::size_t n = unwrap(editorOf(d).conformToPalette());
        if (n > 0) touched(rt, d);
        return static_cast<long long>(n);
    };

    ace["document"] = [&rt]() -> sol::object {
        (void)rt;
        return sol::nil;   // replaced below when the host has one
    };
    if (rt.opts.document) {
        LDoc host{rt.opts.document, true};
        ace["document"] = [host]() { return host; };
    }
    ace["new_document"] = [&rt](int w, int h, sol::optional<int> frames) {
        auto doc = unwrap(Document::create(w, h));
        unwrap(doc.addLayer("Layer 1"));
        for (int i = 1; i < frames.value_or(1); ++i) unwrap(doc.insertFrame(i));
        rt.owned.push_back(std::make_unique<Editor>(std::move(doc)));
        recountDocs(rt);
        return LDoc{rt.owned.back().get(), false};
    };
    ace["open"] = [&rt](const std::string& path) {
        rt.owned.push_back(std::make_unique<Editor>(unwrap(loadProject(resolvePath(rt, path)))));
        recountDocs(rt);
        return LDoc{rt.owned.back().get(), false};
    };

    // ---- Assets
    lua.new_usertype<LTileset>("Tileset", sol::no_constructor,
        "levels", sol::readonly_property([](const LTileset& t) { return static_cast<int>(t.levels.size()); }),
        "image", [](const LTileset& t, sol::optional<int> level) {
            const int l = level.value_or(1);
            if (l < 1 || l > static_cast<int>(t.levels.size())) fail("there is no level " + std::to_string(l));
            return LImage{t.levels[static_cast<std::size_t>(l - 1)].image};
        },
        "seams", [](const LTileset& t) {
            int n = 0;
            for (const auto& lv : t.levels) n += static_cast<int>(unwrap(checkSeams(lv)).issues.size());
            return n;
        },
        "write", [&rt](const LTileset& t, const std::string& path, sol::optional<sol::table> opts) {
            AssetWriteOptions wo;
            GodotTerrainNames names;
            if (opts) {
                wo.engines = enginesFrom(*opts);
                wo.overwrite = (*opts)["overwrite"].get_or(false);
                if (sol::optional<sol::table> n = (*opts)["names"]) {
                    names.base = (*n)[1].get_or(std::string("base"));
                    for (std::size_t i = 2; i <= n->size(); ++i) names.levels.push_back((*n)[i].get_or(std::string()));
                }
            }
            const WrittenFiles w = unwrap(writeTilesetFiles(t.levels, writePath(rt, path), wo, names));
            for (const auto& f : w.files) noteWritten(rt, f);
            return static_cast<int>(w.files.size());
        });
    ace["tileset"] = [](sol::table o) {
        const LImage* base = imageField(o["base"]);
        sol::optional<sol::table> terrains = o["terrains"];
        if (!base || !terrains || terrains->size() == 0) fail("tileset needs base = image and terrains = {image, ...}");
        const auto scheme = schemeArg(o["scheme"].get_or(std::string("blob47")));
        if (!scheme) fail("scheme must be blob47, wang16 or cardinal16");
        TilesetStyle st;
        st.roundness = o["roundness"].get_or(1.0);
        st.edgeNoise = o["noise"].get_or(0.3);
        st.noiseScale = o["noise_scale"].get_or(4);
        st.outline = o["outline"].get_or(true);
        st.seed = static_cast<std::uint32_t>(o["seed"].get_or(1));
        const int tile = o["tile"].get_or(0);
        LTileset t;
        for (std::size_t i = 1; i <= terrains->size(); ++i) {
            const LImage* tex = imageField((*terrains)[i]);
            if (!tex) fail("terrains must all be images");
            t.levels.push_back(unwrap(generateTileset(*scheme, i == 1 ? base->img : Image(), tex->img, st, tile)));
        }
        return t;
    };
    ace["check_seams"] = [](const LImage& img, sol::optional<std::string> scheme, sol::optional<int> phases) {
        const auto s = schemeArg(scheme.value_or("blob47"));
        if (!s) fail("scheme must be blob47, wang16 or cardinal16");
        Tileset t;
        t.scheme = *s;
        t.phases = phases.value_or(1);
        t.image = img.img;
        t.tileSize = img.img.width() / (tilesetGrid(*s).first * std::max(1, t.phases));
        const SeamReport r = unwrap(checkSeams(t));
        return std::make_tuple(static_cast<int>(r.issues.size()), r.pairsChecked);
    };
    ace["atlas"] = [](sol::table items, sol::optional<sol::table> opts, sol::this_state ts) {
        std::vector<AtlasItem> list;
        for (std::size_t i = 1; i <= items.size(); ++i) {
            sol::optional<sol::table> it = items[i];
            if (!it) fail("atlas items are {name = ..., image = ...}");
            const LImage* img = imageField((*it)["image"]);
            if (!img) fail("atlas item " + std::to_string(i) + " has no image");
            list.push_back({(*it)["name"].get_or("sprite_" + std::to_string(i - 1)), img->img});
        }
        AtlasOptions o;
        o.multiplePages = false;
        if (opts) {
            o.padding = (*opts)["padding"].get_or(1);
            o.extrude = (*opts)["extrude"].get_or(0);
            o.trim = (*opts)["trim"].get_or(false);
            o.allowRotation = (*opts)["rotate"].get_or(false);
            o.maxWidth = o.maxHeight = (*opts)["max"].get_or(4096);
        }
        const Atlas a = unwrap(packAtlas(list, o));
        sol::state_view lv(ts);
        sol::table sprites = lv.create_table();
        for (std::size_t i = 0; i < a.sprites.size(); ++i) {
            const auto& s = a.sprites[i];
            sprites[i + 1] = lv.create_table_with("name", s.name, "x", s.rect.x, "y", s.rect.y, "w", s.rect.w, "h", s.rect.h, "rotated", s.rotated);
        }
        return lv.create_table_with("image", LImage{a.pages.front()}, "sprites", sprites, "json", atlasJson(a, {"atlas.png"}));
    };
    ace["slice"] = [](const LImage& img, sol::optional<sol::table> opts, sol::this_state ts) {
        SliceOptions so;
        std::vector<SlicedSprite> slices;
        std::string grid;
        if (opts) {
            if (sol::optional<sol::object> bg = (*opts)["background"]; bg && bg->get_type() != sol::type::lua_nil) so.background = toColor(*bg);
            so.tolerance = (*opts)["tolerance"].get_or(8);
            so.mergeDistance = (*opts)["merge"].get_or(2);
            grid = (*opts)["grid"].get_or(std::string());
        }
        if (grid == "auto") {
            const GridGuess g = detectGrid(img.img, so);
            if (!g.found) fail("no regular grid found");
            slices = sliceGrid(img.img, g, true, so);
        } else if (!grid.empty()) {
            const auto x = grid.find('x');
            if (x == std::string::npos) fail("grid is \"WxH\" or \"auto\"");
            GridGuess g;
            g.cellWidth = std::stoi(grid.substr(0, x));
            g.cellHeight = std::stoi(grid.substr(x + 1));
            if (g.cellWidth < 1 || g.cellHeight < 1) fail("grid cells must be at least 1x1");
            g.columns = img.img.width() / g.cellWidth;
            g.rows = img.img.height() / g.cellHeight;
            g.found = true;
            slices = sliceGrid(img.img, g, true, so);
        } else {
            slices = detectSprites(img.img, so);
        }
        sol::state_view lv(ts);
        sol::table t = lv.create_table();
        for (std::size_t i = 0; i < slices.size(); ++i)
            t[i + 1] = lv.create_table_with("name", slices[i].name, "x", slices[i].rect.x, "y", slices[i].rect.y, "w", slices[i].rect.w, "h", slices[i].rect.h);
        return t;
    };
    // ---- Pictures off a flat background, and generated frames into a strip (FrameStrip.h)
    // ace.cutout(img, {tolerance=, key=, shadow=, edge=, largest=, height=}) and
    // ace.frames_to_strip({img, ...}, {height=, cell="WxH", margin=, anchor="head"|"centre", scale_from=, fit_each=,
    //                                  ms=, loop=, mirror=, colors=, name=, and the cut options}).
    const auto cutOptions = [](const sol::optional<sol::table>& opts) {
        frames::CutOptions c;
        if (!opts) return c;
        const sol::table& t = *opts;
        c.tolerance = t["tolerance"].get_or(0);
        if (c.tolerance < 0 || c.tolerance > 255) fail("tolerance is 0 (measured from the border) to 255");
        c.key = t["key"].get_or(false);
        c.largestOnly = t["largest"].get_or(false);
        c.shadow = t["shadow"].get_or(false);
        if (sol::optional<int> edge = t["edge"]; edge) {
            if (*edge < 0 || *edge > 16) fail("edge is 0 to 16");
            c.edge = *edge;
        }
        return c;
    };
    const auto noteTable = [](sol::state_view& lv, const std::vector<std::string>& notes) {
        sol::table t = lv.create_table();
        for (std::size_t i = 0; i < notes.size(); ++i) t[i + 1] = notes[i];
        return t;
    };
    // The cut keeps the picture and several bytes of working memory per pixel.
    const auto cutRoom = [](const Image& img) { return static_cast<std::size_t>(img.width()) * static_cast<std::size_t>(img.height()) * 20; };
    ace["cutout"] = [cutOptions, noteTable, cutRoom](const LImage& img, sol::optional<sol::table> opts, sol::this_state ts) {
        const int height = opts ? (*opts)["height"].get_or(0) : 0;
        const frames::CutOptions cut = cutOptions(opts);
        ensureRoom(cutRoom(img.img));
        const frames::CutOut c = unwrap(frames::cutOut(img.img, cut, height));
        sol::state_view lv(ts);
        sol::table res = lv.create_table();
        res["image"] = LImage{c.image};
        res["x"] = c.cut.bounds.x;
        res["y"] = c.cut.bounds.y;
        res["w"] = c.cut.bounds.w;
        res["h"] = c.cut.bounds.h;
        res["scale"] = c.scale;
        if (!c.cut.alreadyTransparent) res["background"] = c.cut.background.toHex(false);
        res["tolerance"] = c.cut.tolerance;
        res["already_transparent"] = c.cut.alreadyTransparent;
        res["pieces"] = c.cut.pieces;
        res["specks_removed"] = c.cut.specksRemoved;
        res["enclosed_patches"] = c.cut.enclosedPatches;
        res["enclosed_pixels"] = c.cut.enclosedPixels;
        res["shadow_pixels"] = c.cut.shadowPixels;
        res["touches_edge"] = c.cut.touchesEdge;
        res["notes"] = noteTable(lv, c.notes);
        return res;
    };
    ace["frames_to_strip"] = [cutOptions, noteTable, cutRoom](sol::table images, sol::optional<sol::table> opts, sol::this_state ts) {
        std::vector<Image> pictures;
        std::size_t room = 0, largest = 0;
        for (std::size_t i = 1; i <= images.size(); ++i) {
            const LImage* img = imageField(images[i]);
            if (!img) fail("frames_to_strip takes a list of images; item " + std::to_string(i) + " is not one");
            pictures.push_back(img->img);
            const std::size_t bytes = static_cast<std::size_t>(img->img.width()) * static_cast<std::size_t>(img->img.height()) * 4;
            room += bytes;
            largest = std::max(largest, cutRoom(img->img));
        }
        const frames::CutOptions cut = cutOptions(opts);
        frames::StripOptions o;
        if (opts) {
            const sol::table& t = *opts;
            o.height = t["height"].get_or(0);
            o.margin = t["margin"].get_or(1);
            o.fitEach = t["fit_each"].get_or(false);
            o.mirrorHalf = t["mirror_half"].get_or(false);
            o.steadyHead = t["steady"].get_or(true);
            o.scaleFrom = t["scale_from"].get_or(0) - 1;      // pictures count from 1; none = the median height
            o.frameMs = t["ms"].get_or(100);
            o.loops = t["loop"].get_or(true);
            o.mirror = t["mirror"].get_or(false);
            o.colors = t["colors"].get_or(0);
            o.name = t["name"].get_or(std::string("frames"));
            const std::string anchor = t["anchor"].get_or(std::string("head"));
            if (anchor == "centre" || anchor == "center") o.anchor = frames::Anchor::Centre;
            else if (anchor != "head") fail("anchor is \"head\" or \"centre\"");
            if (const sol::optional<std::string> view = t["view"]) {
                if (*view == "front" || *view == "back") o.view = frames::View::Front;
                else if (*view == "side") o.view = frames::View::Side;
                else fail("view is \"front\" (or \"back\") or \"side\"");
            }
            if (const std::string cell = t["cell"].get_or(std::string()); !cell.empty()) {
                const auto x = cell.find('x');
                if (x == std::string::npos) fail("cell is \"WxH\"");
                try {
                    o.cellWidth = std::stoi(cell.substr(0, x));
                    o.cellHeight = std::stoi(cell.substr(x + 1));
                } catch (const std::exception&) {
                    fail("cell is \"WxH\"");
                }
                if (o.cellWidth < 1 || o.cellHeight < 1) fail("cell is \"WxH\", at least 1x1");
            }
            if (o.margin < 0 || o.margin > 64) fail("margin is 0 to 64");
            if (o.frameMs < 10 || o.frameMs > 60000) fail("ms is 10 to 60000");
            if (o.fitEach && o.scaleFrom >= 0) fail("scale_from and fit_each cannot be used together");
        }
        ensureRoom((o.mirrorHalf ? 2 * room : room) + largest);   // a mirrored half is as many frames again
        const frames::StripResult r = unwrap(frames::framesToStrip(pictures, cut, o));
        const motion::ClipCheck chk = motion::checkClip(r.clip);
        sol::state_view lv(ts);
        sol::table frameList = lv.create_table(), durations = lv.create_table(), sources = lv.create_table();
        for (std::size_t i = 0; i < r.clip.frames.size(); ++i) {
            frameList[i + 1] = LImage{r.clip.frames[i]};
            durations[i + 1] = r.clip.durations[i];
            const frames::StripFrame& f = r.frames[i];
            sol::table s = lv.create_table_with("x", f.source.x, "y", f.source.y, "w", f.source.w, "h", f.source.h, "scale", f.scale,
                                                "width", f.width, "height", f.height, "left", f.x, "top", f.y);
            if (!f.alreadyTransparent) s["background"] = f.background.toHex(false);
            s["tolerance"] = f.tolerance;
            s["specks_removed"] = f.specksRemoved;
            s["enclosed_patches"] = f.enclosedPatches;
            s["enclosed_pixels"] = f.enclosedPixels;
            s["shadow_pixels"] = f.shadowPixels;
            s["touches_edge"] = f.touchesEdge;
            s["steadied"] = f.steadied;
            if (f.mirrorOf >= 0) s["mirror_of"] = f.mirrorOf + 1;   // the frame it is the mirror image of, from 1 as Lua counts
            sources[i + 1] = s;
        }
        sol::table res = lv.create_table();
        res["frames"] = frameList;
        res["durations"] = durations;
        res["sources"] = sources;
        res["cell_w"] = r.cellWidth;
        res["cell_h"] = r.cellHeight;
        res["ground_row"] = r.groundRow;
        res["anchor_column"] = r.anchorColumn;
        res["loops"] = r.clip.loops;
        res["body"] = std::string(motion::toString(r.clip.body));
        res["view"] = r.view == frames::View::Front ? "front" : r.view == frames::View::Side ? "side" : "undecided";
        res["head_symmetry"] = r.headSymmetry;
        res["notes"] = noteTable(lv, r.notes);
        res["issues"] = noteTable(lv, chk.issues);
        return res;
    };
    // ---- 3D motion onto a sprite (ADR-ANIM-002): the motion library and retarget
    // Effects made by code (PixelFx.h): ace.pixel_fx_list() and
    // ace.pixel_fx(id, {size=, frames=, fps=, seed=, palette=, glow="dither"|"soft"|"none", mirror=, angle=, outline=, reverse=}).
    ace["pixel_fx_list"] = [](sol::this_state ts) {
        sol::state_view lv(ts);
        sol::table t = lv.create_table();
        const auto& all = pixelfx::catalog();
        for (std::size_t i = 0; i < all.size(); ++i) {
            const pixelfx::Info& e = all[i];
            sol::table row = lv.create_table();
            row["id"] = e.id;
            row["name"] = e.name;
            row["category"] = e.category;
            row["description"] = e.description;
            row["size"] = e.size;
            row["frames"] = e.frames;
            row["fps"] = e.fps;
            row["loops"] = e.loops;
            row["palette"] = e.palette;
            t[i + 1] = row;
        }
        return t;
    };
    ace["pixel_fx_palettes"] = [](sol::this_state ts) {
        sol::state_view lv(ts);
        sol::table t = lv.create_table();
        const auto& names = pixelfx::paletteNames();
        for (std::size_t i = 0; i < names.size(); ++i) t[i + 1] = names[i];
        return t;
    };
    ace["pixel_fx"] = [](const std::string& id, sol::optional<sol::table> opts, sol::this_state ts) {
        pixelfx::Options o;
        o.id = id;
        if (opts) {
            const sol::table& t = *opts;
            o.size = t["size"].get_or(0);
            o.frames = t["frames"].get_or(0);
            o.fps = t["fps"].get_or(0);
            o.seed = static_cast<unsigned>(std::max(0, t["seed"].get_or(1)));
            o.palette = t["palette"].get_or(std::string());
            o.mirror = t["mirror"].get_or(false);
            o.angle = t["angle"].get_or(0);
            o.outline = t["outline"].get_or(false);
            o.reverse = t["reverse"].get_or(false);
            if (!pixelfx::glowFromString(t["glow"].get_or(std::string("dither")), o.glow)) fail("glow is \"dither\", \"soft\" or \"none\"");
        }
        // Refuse before rendering what would not fit in the script's memory.
        // (A layered id, "a+b", takes its size and length from the first effect.)
        if (const pixelfx::Info* info = pixelfx::find(id.substr(0, id.find('+')))) {
            const std::size_t n = static_cast<std::size_t>(o.size ? std::clamp(o.size, 16, 256) : info->size);
            ensureRoom(n * n * 4 * static_cast<std::size_t>(o.frames ? std::clamp(o.frames, 4, 120) : info->frames));
        }
        const pixelfx::Clip c = unwrap(pixelfx::render(o));
        sol::state_view lv(ts);
        sol::table frames = lv.create_table(), durations = lv.create_table();
        for (std::size_t i = 0; i < c.frames.size(); ++i) {
            frames[i + 1] = LImage{c.frames[i]};
            durations[i + 1] = c.durations[i];
        }
        sol::table res = lv.create_table();
        res["frames"] = frames;
        res["durations"] = durations;
        res["loops"] = c.info.loops;
        res["fps"] = c.info.fps;
        res["size"] = c.info.size;
        res["palette"] = c.info.palette;
        res["id"] = c.info.id;
        return res;
    };
    ace["motion_presets"] = [](sol::this_state ts) {
        sol::state_view lv(ts);
        sol::table t = lv.create_table();
        std::vector<mocap::PresetInfo> all = mocap::builtInPresets();
        if (auto dir = mocap::defaultPresetDir())
            if (auto saved = mocap::savedPresets(dir.value()))
                for (const auto& p : saved.value())
                    if (p.error.empty()) all.push_back(p);
        for (std::size_t i = 0; i < all.size(); ++i) {
            const auto& p = all[i];
            t[i + 1] = lv.create_table_with("name", p.name, "description", p.description, "seconds", p.seconds, "loops", p.loops,
                                            "built_in", p.builtIn, "four_legged", p.fourLegged, "swimmer", p.swimmer, "winged", p.winged);
        }
        return t;
    };
    // ace.retarget(sprite, "preset:walk" | "motion.bvh" | "motion.glb", {view=, turn=, tilt=, roll=,
    //   perspective=, start=, length=, fps=, frames=, amount=, travel=, loop=, body="auto"|"biped"|"quadruped"|"flyer"|"swimmer",
    //   wing_line=})
    ace["retarget"] = [&rt](const LImage& sprite, const std::string& source, sol::optional<sol::table> opts, sol::this_state ts) {
        bool oneShot = false;
        const mocap::Motion motion = scriptMotion(rt, source, oneShot);
        mocap::RetargetOptions o;
        o.loop = !oneShot;
        std::string body = "auto";
        if (opts) {
            const sol::table& t = *opts;
            bool turnGiven = false;
            o.camera = cameraOpts(t, turnGiven);
            o.start = std::max(0.0, t["start"].get_or(0.0));
            o.length = std::max(0.0, t["length"].get_or(0.0));
            o.fps = std::clamp(t["fps"].get_or(12), 1, 60);
            o.frames = std::clamp(t["frames"].get_or(0), 0, 240);
            o.amount = std::clamp(t["amount"].get_or(1.0), 0.25, 2.0);
            o.inPlace = !t["travel"].get_or(false);
            o.loop = t["loop"].get_or(o.loop);
            body = t["body"].get_or(std::string("auto"));
            o.wingLine = std::clamp(t["wing_line"].get_or(0.45), 0.05, 0.95);
            o.wingRoots = wingRootsOpt(t);
        }
        std::string whyBody;
        if (body == "auto" && !o.wingRoots.empty()) o.body = motion::Body::Flyer;   // wing joints given by hand
        else if (body == "auto") o.body = mocap::autoBody(sprite.img, motion, &whyBody);
        else if (body == "biped") o.body = motion::Body::Biped;
        else if (body == "quadruped") o.body = motion::Body::Quadruped;
        else if (body == "flyer") o.body = motion::Body::Flyer;
        else if (body == "swimmer") o.body = motion::Body::Swimmer;
        else fail("body is \"auto\", \"biped\", \"quadruped\", \"flyer\" or \"swimmer\"");
        mocap::RetargetResult r = unwrap(mocap::retarget(sprite.img, motion, o));
        if (!whyBody.empty()) r.notes.insert(r.notes.begin(), whyBody);
        std::size_t bytes = 0;
        for (const Image& f : r.clip.frames) bytes += f.byteSize();
        ensureRoom(bytes);
        sol::state_view lv(ts);
        sol::table frames = lv.create_table(), durations = lv.create_table(), notes = lv.create_table();
        for (std::size_t i = 0; i < r.clip.frames.size(); ++i) {
            frames[i + 1] = LImage{r.clip.frames[i]};
            durations[i + 1] = i < r.clip.durations.size() ? r.clip.durations[i] : 100;
        }
        for (std::size_t i = 0; i < r.notes.size(); ++i) notes[i + 1] = r.notes[i];
        return lv.create_table_with("frames", frames, "durations", durations, "notes", notes, "loops", r.clip.loops, "body",
                                    std::string(motion::toString(o.body)), "approximate_view",
                                    r.approximateView, "turn", r.camera.turn);
    };
    // ace.directions({s = image, e = image, ...}, motion, {dirs = 8 | 4 | {"s", "e", ...}, mirror = true,
    //   tilt=, roll=, perspective=, start=, length=, fps=, frames=, amount=, travel=, loop=,
    //   body="auto"|"biped"|"quadruped"|"flyer"|"swimmer"}): the motion in every direction, each on the
    // nearest drawn view (DirectionSet.h).
    ace["directions"] = [&rt](const sol::table& drawn, const std::string& source, sol::optional<sol::table> opts, sol::this_state ts) {
        const std::vector<directions::DrawnView> views = drawnViews(drawn);
        bool oneShot = false;
        const mocap::Motion motion = scriptMotion(rt, source, oneShot);
        directions::DirectionOptions o;
        o.retarget.loop = !oneShot;
        o.turns = directions::compassTurns(8);
        std::string body = "auto";
        if (opts) {
            const sol::table& t = *opts;
            bool turnGiven = false;
            o.retarget.camera = cameraOpts(t, turnGiven);
            if (turnGiven) fail("the camera turns to each direction by itself (view and turn are for ace.retarget; tilt, roll and perspective work)");
            o.retarget.start = std::max(0.0, t["start"].get_or(0.0));
            o.retarget.length = std::max(0.0, t["length"].get_or(0.0));
            o.retarget.fps = std::clamp(t["fps"].get_or(12), 1, 60);
            o.retarget.frames = std::clamp(t["frames"].get_or(0), 0, 240);
            o.retarget.amount = std::clamp(t["amount"].get_or(1.0), 0.25, 2.0);
            o.retarget.inPlace = !t["travel"].get_or(false);
            o.retarget.loop = t["loop"].get_or(o.retarget.loop);
            o.allowMirror = t["mirror"].get_or(true);
            o.retarget.wingRoots = wingRootsOpt(t);
            body = t["body"].get_or(std::string("auto"));
            const sol::object dirs = t.get<sol::object>(std::string("dirs"));
            if (dirs.get_type() == sol::type::number) {
                const int n = dirs.as<int>();
                if (n != 4 && n != 8) fail("dirs is 8, 4 or a list of direction names");
                o.turns = directions::compassTurns(n);
            } else if (dirs.get_type() == sol::type::table) {
                o.turns.clear();
                const sol::table list = dirs.as<sol::table>();
                for (std::size_t i = 1; i <= list.size(); ++i) {
                    const auto n = list[i].get<sol::optional<std::string>>();
                    const auto turn = n ? directions::viewTurn(*n) : std::nullopt;
                    if (!turn) fail("dirs is 8, 4 or a list of direction names (s, se, e, ne, n, nw, w, sw)");
                    o.turns.push_back(*turn);
                }
            } else if (dirs.get_type() != sol::type::lua_nil) {
                fail("dirs is 8, 4 or a list of direction names");
            }
        }
        // As the directions command: a body read from the first view's art.
        if (body == "auto")
            o.retarget.body = motion::analyzeSubject(views.front().art).body == motion::Body::Quadruped ? motion::Body::Quadruped : motion::Body::Biped;
        else if (body == "biped") o.retarget.body = motion::Body::Biped;
        else if (body == "quadruped") o.retarget.body = motion::Body::Quadruped;
        else if (body == "flyer") o.retarget.body = motion::Body::Flyer;
        else if (body == "swimmer") o.retarget.body = motion::Body::Swimmer;
        else fail("body is \"auto\", \"biped\", \"quadruped\", \"flyer\" or \"swimmer\"");
        const std::vector<directions::DirectionClip> made = unwrap(directions::retargetDirections(views, motion, o));
        std::size_t bytes = 0;
        for (const directions::DirectionClip& d : made)
            for (const Image& f : d.result.clip.frames) bytes += f.byteSize();
        ensureRoom(bytes);
        sol::state_view lv(ts);
        sol::table out = lv.create_table();
        for (std::size_t k = 0; k < made.size(); ++k) {
            const directions::DirectionClip& d = made[k];
            sol::table frames = lv.create_table(), durations = lv.create_table(), notes = lv.create_table();
            for (std::size_t i = 0; i < d.result.clip.frames.size(); ++i) {
                frames[i + 1] = LImage{d.result.clip.frames[i]};
                durations[i + 1] = i < d.result.clip.durations.size() ? d.result.clip.durations[i] : 100;
            }
            for (std::size_t i = 0; i < d.result.notes.size(); ++i) notes[i + 1] = d.result.notes[i];
            out[k + 1] = lv.create_table_with("direction", d.direction, "turn", d.turn, "view", d.viewName, "mirrored", d.choice.mirrored, "off_by",
                                              d.choice.offBy, "approximate_view", d.approximateView, "frames", frames, "durations", durations,
                                              "notes", notes, "loops", d.result.clip.loops);
        }
        return out;
    };
    // ace.turn_clip(views, "s", "n", {step = 45, ms = 100, mirror = true}): a turn on the spot, the
    // short way round, cutting between the drawn views.
    ace["turn_clip"] = [](const sol::table& drawn, const std::string& from, const std::string& to, sol::optional<sol::table> opts,
                          sol::this_state ts) {
        const std::vector<directions::DrawnView> views = drawnViews(drawn);
        const auto a = directions::viewTurn(from), b = directions::viewTurn(to);
        if (!a || !b) fail("turn_clip takes two direction names (s, se, e, ne, n, nw, w, sw)");
        double step = 45;
        int ms = 100;
        bool mirror = true;
        if (opts) {
            step = (*opts)["step"].get_or(45.0);
            ms = (*opts)["ms"].get_or(100);
            mirror = (*opts)["mirror"].get_or(true);
        }
        if (!std::isfinite(step)) fail("step must be a number of degrees");
        const motion::Clip clip = unwrap(directions::turnClip(views, *a, *b, step, ms, mirror));
        std::size_t bytes = 0;
        for (const Image& f : clip.frames) bytes += f.byteSize();
        ensureRoom(bytes);
        sol::state_view lv(ts);
        sol::table frames = lv.create_table(), durations = lv.create_table();
        for (std::size_t i = 0; i < clip.frames.size(); ++i) {
            frames[i + 1] = LImage{clip.frames[i]};
            durations[i + 1] = i < clip.durations.size() ? clip.durations[i] : ms;
        }
        return lv.create_table_with("frames", frames, "durations", durations, "loops", clip.loops);
    };
    ace["write_uikit"] = [&rt](const std::string& path, sol::optional<sol::table> opts) {
        UiTheme th;
        AssetWriteOptions wo;
        if (opts) {
            th.scale = (*opts)["scale"].get_or(1);
            th.rounded = (*opts)["rounded"].get_or(true);
            Rgba8* slots[] = {&th.base, &th.light, &th.dark, &th.outline, &th.accent, &th.text};
            const char* keys[] = {"base", "light", "dark", "outline", "accent", "text"};
            for (int i = 0; i < 6; ++i)
                if (sol::optional<sol::object> c = (*opts)[keys[i]]; c && c->get_type() != sol::type::lua_nil) *slots[i] = toColor(*c);
            wo.engines = enginesFrom(*opts);
            wo.overwrite = (*opts)["overwrite"].get_or(false);
        }
        const WrittenFiles w = unwrap(writeUiKitFiles(generateUiKit(th), writePath(rt, path), wo));
        for (const auto& f : w.files) noteWritten(rt, f);
        return static_cast<int>(w.files.size());
    };

    // require: plain .lua modules from the allowed folders ("a.b" -> a/b.lua),
    // run in the sandbox like the script itself. Loaded modules are cached.
    lua.set_function("__ace_module_source", [&rt](const std::string& name) {
        if (name.empty() || name.size() > 200 || name.front() == '.' || name.back() == '.' || name.find("..") != std::string::npos)
            fail("bad module name \"" + name + "\"");
        for (char ch : name)
            if (!(std::isalnum(static_cast<unsigned char>(ch)) || ch == '_' || ch == '.' || ch == '-')) fail("bad module name \"" + name + "\"");
        std::string rel = name;
        std::replace(rel.begin(), rel.end(), '.', '/');
        rel += ".lua";
        if (rt.roots.empty()) fail("module '" + name + "' not found (this script may not read files)");
        for (const fs::path& root : rt.roots) {
            std::error_code ec;
            const std::u8string u = (root / fs::path(std::u8string(rel.begin(), rel.end()))).u8string();
            const fs::path file = resolvePath(rt, std::string(u.begin(), u.end()));   // no way out through links
            if (!fs::is_regular_file(file, ec)) continue;
            auto bytes = unwrap(readFileBytes(file, 4u * 1024u * 1024u));
            return std::make_tuple(std::string(bytes.begin(), bytes.end()), "@" + rel);
        }
        fail("module '" + name + "' not found in the allowed folders (looked for " + rel + ")");
    });
    lua.safe_script(R"(
        local source, load_text = __ace_module_source, load
        __ace_module_source = nil
        local loaded, loading = {}, {}
        require = function(name)
          if type(name) ~= "string" then error("require takes a module name", 2) end
          if loaded[name] ~= nil then return loaded[name] end
          if loading[name] then error("require: module '" .. name .. "' requires itself", 2) end
          local code, chunk = source(name)
          local f, err = load_text(code, chunk, "t")
          if not f then error(err, 2) end
          loading[name] = true
          local r = f(name)
          loading[name] = nil
          if r == nil then r = true end
          loaded[name] = r
          return r
        end
    )", sol::script_throw_on_error, "=sandbox");

    sol::table args = lua.create_table();
    for (std::size_t i = 0; i < rt.opts.args.size(); ++i) args[i + 1] = rt.opts.args[i];
    lua["arg"] = args;
}

void sandbox(sol::state_view lua) {
    lua.open_libraries(sol::lib::base, sol::lib::string, sol::lib::table, sol::lib::math, sol::lib::utf8, sol::lib::coroutine,
                       sol::lib::os);
    lua["dofile"] = sol::nil;
    lua["loadfile"] = sol::nil;
    // load: text chunks only (precompiled bytecode can crash Lua). Written in
    // Lua so that a missing env argument stays missing.
    lua.safe_script("local raw = load; load = function(chunk, name, mode, ...) return raw(chunk, name, 't', ...) end",
                    sol::script_throw_on_error, "=sandbox");
    // Protected calls re-raise a limit stop or cancel (see countHook).
    lua.set_function("__ace_stopped", [](sol::this_state ts) {
        const Runtime* rt = runtimeOf(ts.lua_state());
        return rt->stopped.empty() ? sol::optional<std::string>() : sol::optional<std::string>(rt->stopped);
    });
    lua.safe_script(R"(
        local stopped = __ace_stopped
        __ace_stopped = nil
        local pack, unpack = table.pack, table.unpack
        local function guard(r)
          local why = stopped()
          if why then error(why, 0) end
          return unpack(r, 1, r.n)
        end
        local raw_pcall, raw_xpcall, raw_resume = pcall, xpcall, coroutine.resume
        pcall = function(...) return guard(pack(raw_pcall(...))) end
        xpcall = function(...) return guard(pack(raw_xpcall(...))) end
        coroutine.resume = function(...) return guard(pack(raw_resume(...))) end
    )", sol::script_throw_on_error, "=sandbox");
    sol::table os = lua["os"].get<sol::table>();
    sol::table safeOs = lua.create_table();
    for (const char* f : {"time", "clock", "date", "difftime"}) safeOs[f] = os[f];
    lua["os"] = safeOs;
    lua["string"]["dump"] = sol::nil;
}

} // namespace

std::string luaVersion() { return std::string("Lua ") + LUA_VERSION_MAJOR "." LUA_VERSION_MINOR "." LUA_VERSION_RELEASE; }

Result<ScriptResult> runScript(const std::string& source, const std::string& chunkName, const ScriptOptions& opts) {
    Runtime rt;
    rt.opts = opts;
    rt.start = std::chrono::steady_clock::now();
    for (const auto& r : opts.allowedRoots) {
        std::error_code ec;
        fs::path c = fs::weakly_canonical(r, ec);
        if (!ec) rt.roots.push_back(c);
    }
    if (opts.document) rt.hostStart = docBytes(*opts.document);
    lua_State* L = lua_newstate(limitedAlloc, &rt);
    if (!L) return Error{ErrorCode::Internal, "Could not start Lua"};
    tl_runtime = &rt;
    rt.L = L;
    // The editor command group: the host document changes in one undo step.
    std::size_t mark = 0;
    if (opts.document) mark = opts.document->history().mark();
    std::string failure;
    try {
        sol::state_view lua(L);
        sandbox(lua);
        bind(lua, rt);
        lua_sethook(L, countHook, LUA_MASKCOUNT, 10000);
        sol::protected_function_result r = lua.safe_script(source, sol::script_pass_on_error, "@" + chunkName);
        if (!r.valid()) {
            sol::error e = r;
            failure = e.what();
        }
        if (!rt.stopped.empty()) failure = rt.stopped;
    } catch (const std::exception& e) {
        failure = e.what();
    } catch (...) {
        failure = "the script stopped with an unknown error";
    }
    rt.owned.clear();
    lua_close(L);
    tl_runtime = nullptr;
    if (opts.document) {
        Editor& ed = *opts.document;
        if (!failure.empty()) {
            // Roll back everything the script did to the host document.
            while (ed.history().mark() > mark && ed.history().canUndo()) (void)ed.undo();
        } else if (ed.history().mark() > mark + 1) {
            (void)ed.history().squash(mark, "Run Script");
        }
    }
    if (!failure.empty()) {
        if (failure.find("not enough memory") != std::string::npos && failure.find("count too") == std::string::npos)
            failure += " (the script used more than " + std::to_string(opts.limits.memoryBytes >> 20) + " MB)";
        return Error{ErrorCode::InvalidArgument, failure};
    }
    return std::move(rt.result);
}

Result<ScriptResult> runScriptFile(const fs::path& file, ScriptOptions opts) {
    auto bytes = readFileBytes(file, 16u * 1024u * 1024u);
    if (!bytes) return bytes.error();
    const std::string source(bytes.value().begin(), bytes.value().end());
    if (opts.allowedRoots.empty()) {
        std::error_code ec;
        opts.allowedRoots.push_back(fs::absolute(file, ec).parent_path());
    }
    return runScript(source, file.filename().string(), opts);
}

} // namespace acestudio
