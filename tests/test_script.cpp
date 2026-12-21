#include "TestSupport.h"

#include "acestudio/core/Document.h"
#include "acestudio/core/Editor.h"
#include "acestudio/core/PngCodec.h"
#include "acestudio/core/Script.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <fstream>
#include <thread>

using namespace acestudio;

namespace {

Result<ScriptResult> run(const std::string& src, ScriptOptions o = {}) { return runScript(src, "test.lua", o); }

std::string errorOf(const Result<ScriptResult>& r) { return r ? std::string() : r.error().message; }

} // namespace

TEST_CASE("Lua runs and prints", "[script]") {
    auto r = run("print('hello', 1 + 2, ace.version ~= nil)\nace.log('x')");
    REQUIRE(r);
    CHECK(r.value().output == "hello\t3\ttrue\nx\n");
    CHECK(luaVersion() == "Lua 5.4.9");
    // Script errors carry the chunk name and line.
    auto e = run("local a = 1\nerror('boom')");
    REQUIRE_FALSE(e);
    CHECK(errorOf(e).find("test.lua:2") != std::string::npos);
    CHECK(errorOf(e).find("boom") != std::string::npos);
}

TEST_CASE("Lua sandbox blocks escapes", "[script]") {
    // No io, package, debug, require, dofile, loadfile, os.execute, string.dump.
    for (const char* src : {"return io.open('x')", "return package.loadlib", "return debug.getinfo(1)", "return require('os')",
                            "return dofile('x')", "return loadfile('x')", "return os.execute('ls')", "return os.remove('x')",
                            "return os.getenv('HOME')", "return string.dump(print)"}) {
        INFO(src);
        auto r = run(std::string("local v = ") + (src + 7) + "\nif v == nil then error('blocked') end");
        CHECK_FALSE(r);
    }
    // os.time / os.clock still work.
    CHECK(run("assert(os.time() > 0 and os.clock() >= 0)"));
    // load: text works (with and without env), binary chunks are refused.
    CHECK(run("assert(load('return 1 + 1')() == 2)"));
    CHECK(run("local f = load('return x', 'c', 't', {x = 5}); assert(f() == 5)"));
    CHECK(run("local f, err = load('\\27Lua...'); assert(f == nil and err:find('binary'))"));
    // Files: none allowed by default.
    auto noFiles = run("ace.image(2, 2):save('a.png')");
    REQUIRE_FALSE(noFiles);
    CHECK(errorOf(noFiles).find("may not read or write") != std::string::npos);
}

TEST_CASE("Lua file access stays inside the allowed folders", "[script]") {
    TempDir dir;
    std::filesystem::create_directories(dir / "inside");
    ScriptOptions o;
    o.allowedRoots = {dir / "inside"};
    REQUIRE(run("ace.image(4, 3, '#ff0000'):save('a.png')", o));
    auto img = readPng(dir / "inside" / "a.png");
    REQUIRE(img);
    CHECK(img.value().width() == 4);
    CHECK(img.value().pixel(1, 1) == Rgba8{255, 0, 0, 255});
    for (const char* bad : {"ace.image(1, 1):save('../out.png')", "ace.load_png('../../etc/passwd')", "ace.write_text('/tmp/x.txt', 'x')",
                            "ace.image(1, 1):save('sub/../../x.png')"}) {
        INFO(bad);
        auto r = run(bad, o);
        REQUIRE_FALSE(r);
        CHECK(errorOf(r).find("outside the allowed folders") != std::string::npos);
    }
    CHECK_FALSE(std::filesystem::exists(dir / "out.png"));
    CHECK_FALSE(std::filesystem::exists(dir / "x.png"));
}

TEST_CASE("Lua memory and time limits and cancel", "[script]") {
    ScriptOptions o;
    o.limits.memoryBytes = 16u << 20;
    auto mem = run("local t = {} for i = 1, 1e8 do t[i] = string.rep('x', 100000) .. i end", o);
    REQUIRE_FALSE(mem);
    CHECK(errorOf(mem).find("not enough memory") != std::string::npos);

    ScriptOptions t;
    t.limits.seconds = 0.3;
    auto slow = run("while true do end", t);
    REQUIRE_FALSE(slow);
    CHECK(errorOf(slow).find("longer than") != std::string::npos);
    // pcall cannot swallow the limit forever: it fires again at the next check.
    auto sneaky = run("while true do pcall(function() while true do end end) end", t);
    REQUIRE_FALSE(sneaky);

    std::atomic<bool> stop{false};
    ScriptOptions c;
    c.limits.seconds = 0;
    c.cancel = &stop;
    std::thread th([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        stop = true;
    });
    auto cancelled = run("while true do end", c);
    th.join();
    REQUIRE_FALSE(cancelled);
    CHECK(errorOf(cancelled).find("cancelled") != std::string::npos);
}

TEST_CASE("Lua image API", "[script]") {
    auto r = run(R"(
        local img = ace.image(8, 8)
        assert(img.width == 8 and img.height == 8)
        img:set(1, 2, '#11223344')
        local r, g, b, a = img:get(1, 2)
        assert(r == 0x11 and g == 0x22 and b == 0x33 and a == 0x44)
        img:set(0, 0, {255, 0, 0})
        assert(img:hex(0, 0) == '#ff0000ff')
        img:rect(2, 2, 3, 3, '#00ff00')
        img:line(0, 7, 7, 7, '#0000ff')
        local _, _, bb = img:get(5, 7); assert(bb == 255)
        local big = img:scale(16, 16); assert(big.width == 16)
        local f = img:flip(); local fr = f:get(7, 0); assert(fr == 255)
        local rot = ace.image(4, 2):rotate(90); assert(rot.width == 2 and rot.height == 4)
        local part = img:copy(2, 2, 3, 3); local _, pg = part:get(0, 0); assert(pg == 255)
        local o = part:outline('#000000'); assert(o.width == 3)
        assert(not pcall(img.get, img, 8, 0))
        assert(not pcall(img.set, img, 0, 0, 'nope'))
    )");
    INFO(errorOf(r));
    CHECK(r);
}

TEST_CASE("Lua edits the host document in one undo step", "[script]") {
    auto doc = Document::create(16, 16);
    REQUIRE(doc);
    REQUIRE(doc.value().addLayer("Base"));
    Editor ed(std::move(doc).value());
    const std::size_t before = ed.history().mark();
    ScriptOptions o;
    o.document = &ed;
    auto r = run(R"(
        local d = ace.document()
        assert(d.width == 16 and d.frames == 1)
        local img = ace.image(16, 16, '#ff00ff')
        d:set_cel(0, 0, img)
        local f = d:add_frame(80)
        assert(f == 1 and d.frames == 2)
        d:set_cel(0, f, img:flip())
        d:add_tag('walk', 0, 1, 'pingpong')
        local l = d:add_layer('Top')
        assert(#d:layers() == 2 and d:layers()[l + 1].name == 'Top')
        assert(d:duration(1) == 80)
        local c = d:composite(0); local r = c:get(3, 3); assert(r == 255)
    )", o);
    INFO(errorOf(r));
    REQUIRE(r);
    CHECK(r.value().documentChanged);
    CHECK(ed.document().frameCount() == 2);
    CHECK(ed.document().tags().size() == 1);
    CHECK(ed.history().mark() == before + 1);   // one undo step
    REQUIRE(ed.undo());
    CHECK(ed.document().frameCount() == 1);
    CHECK(ed.document().layers().size() == 1);

    // A failing script leaves the document as it was.
    auto bad = run("local d = ace.document(); d:add_frame(); d:add_layer('x'); error('stop')", o);
    REQUIRE_FALSE(bad);
    CHECK(ed.document().frameCount() == 1);
    CHECK(ed.document().layers().size() == 1);
    CHECK(ed.history().mark() == before);
}

TEST_CASE("Lua documents and asset tools", "[script]") {
    TempDir dir;
    ScriptOptions o;
    o.allowedRoots = {dir.path()};
    auto r = run(R"(
        assert(ace.document() == nil)
        local d = ace.new_document(8, 8, 3)
        assert(d.frames == 3)
        for f = 0, 2 do d:set_cel(0, f, ace.image(8, 8, {f * 100, 0, 0})) end
        d:save('hero.acestudio')
        local again = ace.open('hero.acestudio'); assert(again.frames == 3)
        assert(d:export_sheet('hero.png', {engines = 'godot,unity'}) >= 3)

        local grass = ace.image(16, 16, '#3a8a3a')
        local sand = ace.image(16, 16, '#d8c070')
        local ts = ace.tileset{base = sand, terrains = {grass}, scheme = 'blob47', tile = 16}
        assert(ts.levels == 1 and ts:seams() == 0)
        local n, pairs = ace.check_seams(ts:image(1), 'blob47')
        assert(n == 0 and pairs > 0)
        assert(ts:write('ground.png', {engines = 'godot,tiled'}) >= 3)

        local atlas = ace.atlas({{name = 'a', image = grass}, {name = 'b', image = ace.image(4, 4, "#ffffff")}}, {padding = 1})
        assert(#atlas.sprites == 2 and atlas.json:find('"a"'))
        local sheet = ace.image(20, 8)
        sheet:rect(1, 1, 4, 4, '#ff0000'); sheet:rect(12, 2, 5, 5, '#00ff00')
        local s = ace.slice(sheet)
        assert(#s == 2, 'slices: ' .. #s)
        assert(#ace.slice(sheet, {grid = '10x8'}) == 2)
        assert(ace.write_uikit('ui.png', {accent = '#ff8800'}) >= 2)
        print(#arg)
    )", o);
    INFO(errorOf(r));
    REQUIRE(r);
    CHECK(std::filesystem::exists(dir / "hero.acestudio"));
    CHECK(std::filesystem::exists(dir / "hero.png"));
    CHECK(std::filesystem::exists(dir / "ground.png"));
    CHECK(std::filesystem::exists(dir / "ui.png"));
    CHECK(r.value().written.size() >= 9);
    // Writing over files needs overwrite = true.
    auto again = run("ace.write_uikit('ui.png')", o);
    REQUIRE_FALSE(again);
    auto forced = run("ace.write_uikit('ui.png', {overwrite = true})", o);
    CHECK(forced);
}

TEST_CASE("Lua script files get their folder and arguments", "[script]") {
    TempDir dir;
    {
        std::ofstream f(dir / "make.lua");
        f << "ace.image(2, 2, arg[1]):save(arg[2])\nprint(#arg)\n";
    }
    ScriptOptions o;
    o.args = {"#00ff00", "out.png"};
    auto r = runScriptFile(dir / "make.lua", o);
    INFO(errorOf(r));
    REQUIRE(r);
    CHECK(r.value().output == "2\n");
    auto img = readPng(dir / "out.png");
    REQUIRE(img);
    CHECK(img.value().pixel(0, 0) == Rgba8{0, 255, 0, 255});
}

TEST_CASE("Editor::replaceDocument is one undo step", "[script]") {
    auto doc = Document::create(8, 8);
    REQUIRE(doc);
    REQUIRE(doc.value().addLayer("Base"));
    Editor ed(std::move(doc).value());
    // The app runs scripts on a copy, then swaps the result in.
    Editor copy(ed.document());
    ScriptOptions o;
    o.document = &copy;
    REQUIRE(run("local d = ace.document(); d:add_frame(); d:add_layer('Lua')", o));
    REQUIRE(ed.replaceDocument(copy.document(), "Run Script"));
    CHECK(ed.document().frameCount() == 2);
    CHECK(ed.document().layers().size() == 2);
    REQUIRE(ed.undo());
    CHECK(ed.document().frameCount() == 1);
    CHECK(ed.document().layers().size() == 1);
    REQUIRE(ed.redo());
    CHECK(ed.document().layers().size() == 2);
}

TEST_CASE("Lua memory limit counts images and documents", "[script]") {
    ScriptOptions o;
    o.limits.memoryBytes = 32u << 20;
    // 64 images of 256x256 (16 MB of pixels) fit; 1024 (256 MB) do not.
    CHECK(run("local t = {} for i = 1, 64 do t[i] = ace.image(256, 256) end", o));
    auto many = run("local t = {} for i = 1, 1024 do t[i] = ace.image(256, 256) end", o);
    REQUIRE_FALSE(many);
    CHECK(errorOf(many).find("not enough memory") != std::string::npos);
    // One huge image is refused before it is allocated.
    CHECK(errorOf(run("local big = ace.image(16384, 16384)", o)).find("not enough memory") != std::string::npos);
    // Copies and scaled images count too; freed ones are given back.
    CHECK(run("for i = 1, 200 do local a = ace.image(512, 512):scale(1024, 1024) end collectgarbage()", o));
    CHECK_FALSE(run("local t = {} local a = ace.image(1024, 1024) for i = 1, 64 do t[i] = a:copy() end", o));
    // Documents: frames added to a script-made document count.
    auto doc = run("local d = ace.new_document(512, 512) for i = 1, 200 do d:set_cel(0, d:add_frame(), ace.image(512, 512, '#ffffff')) end", o);
    REQUIRE_FALSE(doc);
    INFO(errorOf(doc));
    CHECK(errorOf(doc).find("not enough memory") != std::string::npos);
}

TEST_CASE("Lua require loads modules from the allowed folders", "[script]") {
    TempDir dir;
    std::filesystem::create_directories(dir / "lib" / "util");
    std::ofstream(dir / "lib" / "util" / "colors.lua") << "local M = {} M.red = '#ff0000' print('loaded') return M\n";
    std::ofstream(dir / "lib" / "loop.lua") << "return require('loop')\n";
    std::ofstream(dir / "lib" / "esc.lua") << "return io\n";
    ScriptOptions o;
    o.allowedRoots = {dir / "lib"};
    auto r = run("local c = require('util.colors') local again = require('util.colors') assert(c == again) assert(c.red == '#ff0000')", o);
    REQUIRE(r);
    CHECK(r.value().output == "loaded\n");   // cached: runs once
    CHECK(errorOf(run("require('loop')", o)).find("requires itself") != std::string::npos);
    CHECK(errorOf(run("require('missing')", o)).find("not found") != std::string::npos);
    CHECK(errorOf(run("require('../secret')", o)).find("bad module name") != std::string::npos);
    CHECK(errorOf(run("require('/etc/passwd')", o)).find("bad module name") != std::string::npos);
    // Modules run in the same sandbox.
    CHECK(run("assert(require('esc') == true)", o));   // io is nil there
}

TEST_CASE("Lua layer, frame and palette API", "[script]") {
    auto doc = Document::create(4, 4);
    REQUIRE(doc);
    REQUIRE(doc.value().addLayer("A"));
    Editor ed(std::move(doc).value());
    ScriptOptions o;
    o.document = &ed;
    auto r = run(R"(
        local d = ace.document()
        local b = d:add_layer('B')
        d:set_layer(b, {name = 'Shade', visible = false, opacity = 128, blend = 'multiply'})
        local l = d:layers()[2]
        assert(l.name == 'Shade' and l.visible == false and l.opacity == 128 and l.blend == 'multiply' and l.locked == false)
        d:add_frame() d:add_frame()
        d:remove_frame(1)
        assert(d.frames == 2)
        d:remove_layer(0)
        assert(#d:layers() == 1)
        d:set_palette({'#000000', '#ff0000', {0, 255, 0}})
        local p = d:palette()
        assert(#p == 3 and p[2] == '#ff0000ff' and p[3] == '#00ff00ff')
        local ok = pcall(function() d:remove_layer(0) end)
        assert(not ok)
        local bad = pcall(function() d:set_layer(0, {blend = 'nope'}) end)
        assert(not bad)
    )", o);
    INFO(errorOf(r));
    REQUIRE(r);
    CHECK(ed.document().layers().size() == 1);
    CHECK(ed.document().layers()[0].name == "Shade");
    CHECK(ed.document().palette().size() == 3);
    // All of it is one undo step.
    REQUIRE(ed.undo());
    CHECK(ed.document().layers().size() == 1);
    CHECK(ed.document().layers()[0].name == "A");
    CHECK(ed.document().frameCount() == 1);
}

TEST_CASE("Lua reads and writes rigs, vector shapes and the palette lock", "[script][rig][vector][palette]") {
    auto r = run(R"(
        local d = ace.new_document(32, 24, 3)
        local layer = d:layers()[1]
        assert(layer.id ~= nil)

        -- Vector shapes, in the project-file form.
        assert(#d:vector_shapes(0, 0) == 0)
        d:set_vector_shapes(0, 0, {
            {kind = 'rectangle', points = {{x = 2, y = 2}, {x = 12, y = 10}},
             stroke = {style = 'solid', color = '#000000', width = 1}, fill = {style = 'solid', color = '#ff0000'}},
            {kind = 'path', closed = true, points = {{x = 14, y = 2}, {x = 30, y = 2, ['in'] = {-4, 6}}, {x = 22, y = 20}},
             stroke = {style = 'dashed', color = '#0000ff', dash = 3, gap = 1}},
        })
        local s = d:vector_shapes(0, 0)
        assert(#s == 2 and s[1].kind == 'rectangle' and #s[2].points == 3 and s[2].closed == true)
        assert(d:cel(0, 0):hex(6, 6) == '#ff0000ff')
        assert(not pcall(function() d:set_vector_shapes(0, 0, {{kind = 'blob', points = {}}}) end))
        d:rasterize_vectors(0, 0)
        assert(#d:vector_shapes(0, 0) == 0 and d:cel(0, 0):hex(6, 6) == '#ff0000ff')

        -- Rigs: none yet; set one, key it, read it back.
        assert(d:rig() == nil)
        assert(not pcall(function() d:key_rig(1, {}) end))
        d:set_rig({version = 1, nextId = 2, bones = {{id = 1, parent = 0, name = 'body', x = 8, y = 8, length = 6, angle = 0}},
                   bindings = {}, chains = {}})
        local rig = d:rig()
        assert(#rig.bones == 1 and rig.bones[1].name == 'body')
        d:key_rig(0, {})
        d:key_rig(2, {turn = {body = 30}, stretch = {body = 0.5}, dx = 1}, 'ease-in')
        assert(not pcall(function() d:key_rig(2, {stretch = {body = 0}}) end))
        assert(not pcall(function() d:key_rig(2, {stretch = {tail = 0.5}}) end))
        d:key_rig(1, {turn = {body = 10}}, 'bezier', {0.42, 0, 0.58, 1})
        assert(not pcall(function() d:key_rig(1, {turn = {tail = 5}}) end))
        rig = d:rig()
        assert(rig.version == 4 and #rig.keys == 3 and rig.keys[3].frame == 2 and rig.keys[3].pose.dx == 1)
        assert(rig.keys[3].pose.stretch[1].factor == 0.5 and rig.keys[1].pose.stretch == nil)
        assert(rig.keys[2].curve.type == 'bezier')
        d:unkey_rig(1)
        assert(#d:rig().keys == 2)
        d:set_rig(nil)
        assert(d:rig() == nil)

        -- Palette lock.
        assert(d:palette_locked() == false)
        d:set_cel(0, 1, ace.image(4, 4, {201, 13, 77}))
        assert(d:off_palette() > 0)
        d:lock_palette()
        assert(d:palette_locked())
        assert(not pcall(function() d:set_palette({'#000000'}) end))
        assert(d:conform_palette() >= 16 and d:off_palette() == 0)   -- the 4x4 block, and frame 0's shapes if off the palette
        d:set_cel(0, 2, ace.image(4, 4, {3, 250, 9}))
        assert(d:off_palette() == 0)
        d:lock_palette(false)
        assert(not d:palette_locked())
    )");
    INFO(errorOf(r));
    REQUIRE(r);
}

TEST_CASE("Lua motion library and retarget", "[script][mocap]") {
    auto r = run(R"(
        local names = {}
        for _, p in ipairs(ace.motion_presets()) do names[p.name] = p end
        assert(names.walk and names.walk.built_in and names.walk.loops)
        assert(names['quad-walk'] and names['quad-walk'].four_legged)
        assert(names['hex-walk'] and names['hex-walk'].four_legged)
        assert(names.jump and not names.jump.loops)

        -- A dog drawn from the side, facing right (as tests/test_creature_motion.cpp).
        local dog = ace.image(72, 48)
        dog:rect(10, 12, 46, 14, '#966432')
        dog:rect(52, 4, 14, 12, '#966432')
        dog:rect(64, 9, 4, 4, '#1e1414')
        dog:rect(4, 10, 7, 3, '#5a3c23')
        for _, x in ipairs({14, 22, 44, 52}) do dog:rect(x, 26, 5, 20, '#966432') end
        local walk = ace.retarget(dog, 'preset:quad-walk', {fps = 10})
        assert(walk.body == 'quadruped', walk.body)
        assert(#walk.frames == 12, #walk.frames)
        assert(#walk.durations == 12 and walk.durations[1] == 100)
        assert(walk.loops and not walk.approximate_view and walk.turn == 90)
        assert(walk.frames[1].width == walk.frames[12].width)
        -- A view far from the drawn one is flagged.
        local back = ace.retarget(dog, 'preset:quad-walk', {fps = 5, view = 'back'})
        assert(back.approximate_view and #back.notes > 0)
        -- Refusals: a humanoid motion on four legs, unknown names and options.
        assert(not pcall(ace.retarget, dog, 'preset:walk'))
        assert(not pcall(ace.retarget, dog, 'preset:moonwalk'))
        assert(not pcall(ace.retarget, dog, 'preset:quad-walk', {body = 'six-legged'}))
        -- Wing joints by hand: two joint names of the motion; they mean a flyer.
        assert(not pcall(ace.retarget, dog, 'preset:wingbeat', {wings = {'LeftWing'}}))
        assert(not pcall(ace.retarget, dog, 'preset:wingbeat', {wings = 'LeftWing,RightWing'}))
        assert(not pcall(ace.retarget, dog, 'preset:wingbeat', {wings = {'LeftWing', 'Feather'}}))
        -- Two good joints make it a flyer unless a body is asked for by name.
        assert(ace.retarget(dog, 'preset:wingbeat', {wings = {'leftwing', 'RightWing'}, fps = 5}).body == 'flyer')
        assert(ace.retarget(dog, 'preset:quad-walk', {wings = {'Hips', 'Chest'}, body = 'quadruped', fps = 4}).body == 'quadruped')
        assert(not pcall(ace.retarget, dog, 'preset:quad-walk', {view = 'sideways'}))
        assert(not pcall(ace.retarget, dog, 'motion.fbx'))
        -- A fish: the swim preset's spine bends it.
        assert(names.swim and names.swim.swimmer and not names.walk.swimmer)
        assert(names.wingbeat and names.wingbeat.winged and not names.flap.winged)
        local fish = ace.image(60, 30)
        fish:rect(4, 8, 34, 14, '#3c82aa')
        fish:rect(38, 13, 6, 4, '#3c82aa')
        fish:rect(44, 5, 8, 20, '#dc9632')
        local swim = ace.retarget(fish, 'preset:swim', {body = 'swimmer', fps = 10})
        assert(swim.body == 'swimmer' and #swim.frames == 8 and swim.loops, swim.body)
    )");
    INFO(errorOf(r));
    CHECK(r);
}

TEST_CASE("Lua keys a motion onto a rig", "[script][rig][mocap]") {
    auto r = run(R"(
        -- The dog of the retarget test, auto-rigged.
        local dog = ace.image(72, 48)
        dog:rect(10, 12, 46, 14, '#966432')
        dog:rect(52, 4, 14, 12, '#966432')
        dog:rect(64, 9, 4, 4, '#1e1414')
        dog:rect(4, 10, 7, 3, '#5a3c23')
        for _, x in ipairs({14, 22, 44, 52}) do dog:rect(x, 26, 5, 20, '#966432') end
        local function rigged()
            local d = ace.new_document(72, 48, 1)
            d:set_cel(0, 0, dog)
            d:auto_rig(0, {as = 'legs'})
            return d
        end
        local d = rigged()
        assert(not pcall(function() ace.new_document(8, 8, 1):rig_motion('preset:walk') end))   -- no rig
        local k = d:rig_motion('preset:quad-walk', {fps = 10})
        assert(k.first == 1 and k.keys == 12 and k.last == 12, k.first .. ' ' .. k.keys)
        assert(k.frames_added == 12, k.frames_added)
        assert(#d:rig().keys == 12)
        assert(d.frames == 13)
        local right = k.matched['leg0 thigh']
        assert(right and right:find('^hind'), tostring(right))

        -- Facing left swaps hind and front; a hand pair wins.
        d = rigged()
        k = d:rig_motion('preset:quad-walk', {fps = 10, facing = 'left', legs = {[3] = 'hind-near'}})
        assert(k.matched['leg0 thigh']:find('^front'), k.matched['leg0 thigh'])
        assert(k.matched['leg3 thigh']:find('^hind'), k.matched['leg3 thigh'])

        -- Baked: the keyed frames are drawn.
        d = rigged()
        k = d:rig_motion('preset:quad-walk', {frames = 6, bake = true})
        assert(k.keys == 6 and d.frames == 7)
        local drawn = 0
        for _, l in ipairs(d:layers()) do
            local c = d:cel(l.index, 3)
            for y = 0, 47 do for x = 0, 71 do if c:hex(x, y):sub(8, 9) ~= '00' then drawn = drawn + 1 end end end
        end
        assert(drawn > 500, drawn)

        -- Refusals.
        d = rigged()
        assert(not pcall(function() d:rig_motion('preset:quad-walk', {facing = 'up'}) end))
        assert(not pcall(function() d:rig_motion('preset:quad-walk', {legs = {[0] = 'middle'}}) end))
        assert(not pcall(function() d:rig_motion('preset:quad-walk', {legs = {[9] = 'hind-near'}}) end))
        assert(not pcall(function() d:rig_motion('preset:walk', {legs = {[0] = 'hind-near'}}) end))
        assert(not pcall(function() d:rig_motion('preset:walk', {bones = {body = 'Wing'}}) end))
        assert(not pcall(function() d:rig_motion('preset:moonwalk') end))
        assert(#(d:rig().keys or {}) == 0)
    )");
    INFO(errorOf(r));
    CHECK(r);
}

TEST_CASE("Lua auto-rig takes arm boxes", "[script][rig]") {
    auto r = run(R"(
        -- A figure with both arms held up beside the head: the analysis finds no arms.
        local man = ace.image(40, 48)
        man:rect(14, 14, 12, 16, '#3c5a96')   -- torso
        man:rect(15, 4, 10, 10, '#e6b48c')    -- head
        man:rect(14, 30, 5, 16, '#28283c')    -- legs
        man:rect(21, 30, 5, 16, '#28283c')
        man:rect(8, 4, 4, 14, '#e6b48c')      -- arms, raised
        man:rect(12, 14, 2, 4, '#e6b48c')
        man:rect(28, 4, 4, 14, '#e6b48c')
        man:rect(26, 14, 2, 4, '#e6b48c')
        local function fresh()
            local d = ace.new_document(40, 48, 1)
            d:set_cel(0, 0, man)
            return d
        end
        local function has(d, name)
            for _, b in ipairs(d:rig().bones) do if b.name == name then return true end end
            return false
        end
        local d = fresh()
        d:auto_rig(0)
        local plain = has(d, 'arm0')
        d = fresh()
        local notes = d:auto_rig(0, {arms = {{8, 4, 6, 14}, {26, 4, 6, 14}}})
        assert(has(d, 'arm0') and has(d, 'arm1'), 'no arm bones')
        assert(type(notes) == 'table')
        print('plain arms: ' .. tostring(plain))
        -- Not boxes, or boxes that overlap, are refused.
        assert(not pcall(function() fresh():auto_rig(0, {arms = {{1, 2, 3}}}) end))
        assert(not pcall(function() fresh():auto_rig(0, {arms = {'8,4,6,14'}}) end))
        assert(not pcall(function() fresh():auto_rig(0, {arms = {{8, 4, 6, 14}, {10, 6, 6, 14}}}) end))
    )");
    INFO(errorOf(r));
    CHECK(r);
}

TEST_CASE("Lua makes a motion in every direction from drawn views", "[script][mocap][directions]") {
    auto r = run(R"(
        -- A figure from the front and from its right side (the side view has a nose).
        local function man(side)
            local m = ace.image(32, 48)
            m:rect(11, 14, 10, 16, '#3c5a96')
            m:rect(11, 4, 10, 10, '#e6b48c')
            m:rect(11, 30, 4, 16, '#28283c')
            m:rect(17, 30, 4, 16, '#28283c')
            if side then m:rect(21, 8, 2, 2, '#c8966e') else
                m:rect(7, 14, 4, 14, '#e6b48c')
                m:rect(21, 14, 4, 14, '#e6b48c')
            end
            return m
        end
        local views = {s = man(false), e = man(true)}
        local all = ace.directions(views, 'preset:walk', {fps = 8})
        assert(#all == 8, #all)
        local by = {}
        for _, d in ipairs(all) do
            by[d.direction] = d
            assert(#d.frames >= 4 and #d.frames == #d.durations and d.loops, d.direction)
            assert(type(d.notes) == 'table')
        end
        assert(by.s.view == 's' and not by.s.mirrored and by.s.off_by == 0, by.s.view)
        assert(by.e.view == 'e' and not by.e.mirrored)
        assert(by.w.mirrored and by.w.view:find('mirrored'), by.w.view)   -- the east view, flipped
        assert(by.n.off_by >= 90 and by.n.approximate_view)             -- no back view drawn
        -- Four directions, named ones, and no mirrors.
        assert(#ace.directions(views, 'preset:walk', {dirs = 4, fps = 6}) == 4)
        local two = ace.directions(views, 'preset:walk', {dirs = {'e', 'w'}, mirror = false, fps = 6})
        assert(#two == 2 and two[2].direction == 'w' and not two[2].mirrored)
        -- A turn on the spot from front to right: both drawn views, in order, one size.
        local turn = ace.turn_clip(views, 's', 'e')
        assert(#turn.frames >= 2 and #turn.frames == #turn.durations and not turn.loops, #turn.frames)
        assert(turn.durations[1] == 100)
        assert(turn.frames[1].width == turn.frames[#turn.frames].width)
        assert(ace.turn_clip(views, 's', 'e', {ms = 60}).durations[1] == 60)
        assert(not pcall(ace.turn_clip, views, 's', 'up'))
        assert(not pcall(ace.turn_clip, {}, 's', 'e'))
        -- Refusals.
        assert(not pcall(ace.directions, {}, 'preset:walk'))
        assert(not pcall(ace.directions, {up = man(false)}, 'preset:walk'))
        assert(not pcall(ace.directions, {s = 'front.png'}, 'preset:walk'))
        assert(not pcall(ace.directions, views, 'preset:walk', {dirs = 6}))
        assert(not pcall(ace.directions, views, 'preset:walk', {dirs = {'up'}}))
        assert(not pcall(ace.directions, views, 'preset:walk', {turn = 30}))
        assert(not pcall(ace.directions, views, 'preset:moonwalk'))
    )");
    INFO(errorOf(r));
    CHECK(r);
}

TEST_CASE("Lua renders the code-made effects", "[script][pixelfx]") {
    auto r = run(R"(
        local list = ace.pixel_fx_list()
        assert(#list >= 234, #list)
        local byId = {}
        for _, e in ipairs(list) do byId[e.id] = e end
        assert(byId.explosion and byId.explosion.category == 'Explosions' and not byId.explosion.loops)
        assert(byId.flame.loops)
        local pals = ace.pixel_fx_palettes()
        assert(#pals == 15 and pals[1] == 'gold')

        local fx = ace.pixel_fx('explosion')
        assert(#fx.frames == byId.explosion.frames and #fx.durations == #fx.frames)
        assert(fx.frames[1].width == 64 and fx.frames[1].height == 64)
        assert(fx.durations[1] == 50 and fx.fps == 20 and not fx.loops and fx.palette == 'fire')

        local big = ace.pixel_fx('fireball', {size = 96, frames = 8, fps = 10, palette = 'ice', glow = 'none', mirror = true, seed = 3})
        assert(#big.frames == 8 and big.frames[1].width == 96 and big.durations[1] == 100 and big.palette == 'ice')
        -- The same seed gives the same pixels.
        local again = ace.pixel_fx('fireball', {size = 96, frames = 8, fps = 10, palette = 'ice', glow = 'none', mirror = true, seed = 3})
        for y = 0, 95, 5 do for x = 0, 95, 5 do assert(big.frames[4]:get(x, y) == again.frames[4]:get(x, y)) end end

        assert(not pcall(ace.pixel_fx, 'no-such-effect'))
        assert(not pcall(ace.pixel_fx, 'flame', {palette = 'nope'}))
        assert(not pcall(ace.pixel_fx, 'flame', {glow = 'neon'}))
        assert(not pcall(ace.pixel_fx, 'flame', {size = 4}))
        -- A quarter turn: (x, y) lands at (95 - y, x).
        local down = ace.pixel_fx('fireball', {size = 96, frames = 8, fps = 10, palette = 'ice', glow = 'none', mirror = true, seed = 3, angle = 90})
        for y = 0, 95, 5 do for x = 0, 95, 5 do assert(down.frames[4]:get(95 - y, x) == big.frames[4]:get(x, y)) end end
        assert(not pcall(ace.pixel_fx, 'flame', {angle = 30}))
        assert(#ace.pixel_fx('slash', {outline = true}).frames == 10)
        local both = ace.pixel_fx('slash+hit-spark')
        assert(#ace.pixel_fx('slash', {reverse = true}).frames == 10)
        assert(both.id == 'slash+hit-spark' and #both.frames == 10 and not both.loops)
    )");
    INFO(errorOf(r));
    REQUIRE(r);
}

TEST_CASE("Lua cuts pictures off a flat background and aligns them into a strip", "[script][framestrip]") {
    auto r = run(R"(
        local function picture(x, y, reach)
          local img = ace.image(256, 256, '#afb0b3')
          img:rect(x + 24, y, 48, 84, '#e6b48c')
          img:rect(x, y + 84, 96, 48, '#5a3c8c')
          img:rect(x, y + 132, 36, 60, '#283cc8')
          img:rect(x + 60, y + 132, 36, 60, '#283cc8')
          if reach > 0 then img:rect(x + 96, y + 96, reach, 12, '#5a3c8c') end
          return img
        end
        local a, b = picture(40, 30, 0), picture(90, 50, 48)
        local strip = ace.frames_to_strip({a, b}, {height = 48, ms = 120, name = 'walk'})
        assert(#strip.frames == 2 and #strip.durations == 2 and strip.durations[2] == 120)
        assert(strip.cell_w == 50 and strip.cell_h == 50 and strip.ground_row == 48 and strip.anchor_column == 25)
        assert(strip.frames[1].width == 50 and strip.frames[1].height == 50)
        assert(strip.frames[1]:hex(25, 5) == '#e6b48cff' and strip.frames[1]:hex(0, 0) == '#00000000')
        assert(strip.loops and #strip.notes == 0 and type(strip.issues) == 'table')
        assert(strip.body == 'biped')
        -- The view is found from the head (alike left and right: the front), or told.
        assert(strip.view == 'front' and strip.head_symmetry > 0.9)
        assert(ace.frames_to_strip({a, b}, {height = 48, view = 'side'}).view == 'side')
        assert(not pcall(ace.frames_to_strip, {a, b}, {height = 48, view = 'above'}))
        local s2 = strip.sources[2]
        assert(s2.x == 90 and s2.y == 50 and s2.w == 144 and s2.h == 192 and s2.scale == 0.25)
        assert(s2.width == 36 and s2.height == 48 and s2.left == 13 and s2.top == 1)
        assert(s2.background == '#AFB0B3' and s2.enclosed_pixels == 0 and not s2.touches_edge)

        local fixed = ace.frames_to_strip({a, b}, {height = 48, cell = '80x84', margin = 4, anchor = 'centre', mirror = true, loop = false})
        assert(fixed.cell_w == 80 and fixed.cell_h == 84 and fixed.ground_row == 79 and fixed.anchor_column == 40 and not fixed.loops)
        -- Half a cycle: the other half is its mirror image.
        local whole = ace.frames_to_strip({a, b}, {height = 48, mirror_half = true})
        assert(#whole.frames == 4 and #whole.durations == 4 and #whole.sources == 4)
        assert(whole.sources[3].mirror_of == 1 and whole.sources[1].mirror_of == nil)
        assert(whole.sources[2].steadied == 0)
        assert(#ace.frames_to_strip({a, b}, {height = 48, steady = false}).frames == 2)
        local each = ace.frames_to_strip({a, b}, {height = 48, fit_each = true, colors = 3, scale_from = nil})
        assert(#each.frames == 2)
        assert(ace.frames_to_strip({a, b}, {height = 48, scale_from = 2}).sources[1].scale == 0.25)
        assert(not pcall(ace.frames_to_strip, {}))
        assert(not pcall(ace.frames_to_strip, {a}, {anchor = 'nose'}))
        assert(not pcall(ace.frames_to_strip, {a}, {height = 48, cell = '20x50'}))
        assert(not pcall(ace.frames_to_strip, {a, b}, {height = 48, scale_from = 3}))
        assert(not pcall(ace.frames_to_strip, {a, 'b.png'}))

        local fence = ace.image(96, 64, '#afb0b3')
        fence:rect(16, 12, 8, 40, '#785032'); fence:rect(72, 12, 8, 40, '#785032')
        fence:rect(16, 20, 64, 6, '#785032'); fence:rect(16, 38, 64, 6, '#785032')
        local cut = ace.cutout(fence)
        assert(cut.image.width == 64 and cut.image.height == 40)
        assert(cut.x == 16 and cut.y == 12 and cut.w == 64 and cut.h == 40 and cut.scale == 1)
        assert(cut.enclosed_patches == 1 and cut.enclosed_pixels == 576 and #cut.notes == 1)
        assert(cut.background == '#AFB0B3' and cut.tolerance == 3 and cut.pieces == 1 and cut.specks_removed == 0)
        assert(cut.image:hex(32, 18) == '#afb0b3ff')        -- between the rails: left in
        local key = ace.cutout(fence, {key = true, height = 20})
        assert(key.image.width == 32 and key.image.height == 20 and key.scale == 0.5 and #key.notes == 0)
        assert(key.image:hex(16, 9) == '#00000000')         -- cut out
        assert(not pcall(ace.cutout, fence, {height = 500}))
        assert(not pcall(ace.cutout, fence, {tolerance = 300}))
        -- A shadow drawn onto the background is found, and removed when asked.
        local shadowed = ace.image(128, 96, '#afb0b3')
        shadowed:rect(40, 60, 70, 12, '#8c8d8f'); shadowed:rect(30, 20, 40, 48, '#c82828')
        assert(ace.cutout(shadowed).shadow_pixels == 600 and ace.cutout(shadowed).image.width == 80)
        assert(ace.cutout(shadowed, {shadow = true}).image.width == 40)
        assert(ace.frames_to_strip({shadowed}, {shadow = true}).sources[1].shadow_pixels == 600)
        -- A picture that was cut out before passes through.
        local again = ace.cutout(cut.image)
        assert(again.already_transparent and again.background == nil and again.image.width == 64)
    )");
    INFO(errorOf(r));
    REQUIRE(r);
}
