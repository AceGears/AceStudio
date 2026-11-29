# Testing

## Running the tests and benchmarks

```sh
cmake --preset core-only && cmake --build --preset core-only && ctest --preset core-only
```

Benchmarks: `build/<preset>/bench/acestudio_bench` (build in Release for meaningful numbers).
On Windows use the `windows-release` preset. Tests never touch real user data: they use unique
temporary directories, and `ACESTUDIO_DATA_DIR` redirects the app's settings and logs.

## Suites

| Suite | Kind | Covers |
|---|---|---|
| `test_color_image` | unit | hex parsing, luma, image limits, bounds safety, fill/copy/blit clipping, palette capacity and lookups |
| `test_blend` | unit | all 9 blend modes against reference values, opacity, transparent backdrops, exact opaque fast path |
| `test_document` | unit | layer/group hierarchy, cel rules, frame insert/duplicate/remove with cel and tag shifting, compositing with offsets/visibility/opacity/groups, corruption detection (cycles, duplicate IDs) |
| `test_png` | unit | lossless RGBA round trip, garbage rejection, file I/O |
| `test_project_io` | unit/integration | lossless save/load, `.bak` creation, no temp-file leftovers, truncated archive, CRC failure on damaged pixel data, non-ZIP input, newer-schema refusal, refusal to save an invalid document |
| `test_fileutil` | unit | atomic write create/replace/backup, size limits, timestamps, data-dir override |
| `test_settings` | unit | defaults, type enforcement, persistence, corrupt-file quarantine, unknown/mistyped values skipped, newer schema not overwritten |
| `test_log` | unit | level filtering, file sink, listener, rotation |
| `test_undo` | unit | push/undo/redo, failed commands not recorded, redo-branch discard, clean point, merging, step and memory limits |
| `test_editor` | unit | every Editor operation (layers, frames, palette) is checked to undo to the exact prior state and redo to the exact post state twice; invalid ops leave no history; slider merging; isolated group compositing |
| `test_paint` | unit | Bresenham, rect/ellipse symmetry, pixel-perfect, flood fill (incl. 1M-pixel region without stack overflow), live painting + single undo step, cancel/no-op, offset-cel restore, brush size/shape/mirror, selection, alpha lock, lock/hidden/group refusal, indexed/grayscale constraints, shape preview, fill, eyedropper |
| `test_recovery` | unit | recovery write/load/remove, live-writer exclusion, unsafe ids, bad metadata, process liveness |
| `test_transform` | unit | flips/rotations as exact permutations, nearest scaling round trip, Scale2x behaviour, RotSprite palette preservation/area/right-angle equivalence, outline modes, polygon masks, selection ops, Bayer matrix, gradients, dither brush |
| `test_palette_io` | unit | .gpl/.pal/.hex/.txt round trips, real-world variants (CRLF, comments, alpha), malformed and oversized input rejected, files on disk, extraction (exact and median cut), colour-mode conversion with undo |
| `test_animation` | unit | tag cycles for every direction, repeats, `AnimationPlayer` looping/finite tags/all-frames, frame move with exact undo, tag validation and undo, onion-skin fade/tint/wrap |
| `test_export` | unit/integration | frame ranges and playback order, every sheet layout placing frames exactly, trim/merge/packed/power-of-two, Aseprite JSON (hash/array, tag remapping), GIF/APNG/WebP round trips, noisy-frame LZW resets, >255-colour reduction bound, corrupt input, PNG sequence and file writers refusing to overwrite |
| `test_layers_advanced` | unit | layer masks (partial alpha, disabled, outside the cel), clipping (hidden base, group bottom), every adjustment type and weighting, tile mode, schema 2 round trip and schema 1 fallback, banded multi-threaded compositing identical to row-by-row |
| `test_paint2` | unit | curve/polygon rasterisation, clone stroke, custom tips (round trip, from selection), blend and shading inks, mask painting, tiled wrap |
| `test_subprocess` | unit | stdin/stdout/stderr lines, UTF-8, exit codes, 5000-line output with unterminated tail, arguments with spaces/quotes/backslashes (Windows quoting round-trips through the real C runtime), environment, working directory, kill, destructor kill, missing programs |
| `test_ai_worker` | integration | the real Python worker: handshake, progress, ordering, queued cancel, cooperative and forced cancel, crash retry then failure with stderr, restart-storm cut-off, external SIGKILL mid-job (job retried and succeeds), image inputs, stop, unstartable worker |
| `test_pixel_fx` | unit | every code-made effect: catalogue consistent, binary alpha, colours only from the ramps, one-shots end empty, loops close, repeatable from the seed, palette override, glow modes, size/length/speed limits, mirror, quarter turns, dark outline, layered effects, reverse, sheet wrapping at 4096 px |
| `test_model_catalog` | unit/integration | shipped catalogue valid and commercial-only, unsafe entries rejected, licence-gated downloads, install state, hash pinning, end-to-end download through the worker from a local HTTP server |
| `ai_worker/tests/test_server.py` | integration (Python) | protocol, busy/next-job race, cancel, failures, stdout protection, crash exit, EOF, downloads with resume, hash mismatch, licence refusal, unsafe paths, pip stdin, ONNX provider fallback, NVIDIA driver threshold, subject framing, LoRA strength validation |
| `ai_worker/tests/test_models_real.py` | integration (Python, optional) | BiRefNet IoU against a known mask; Real-ESRGAN reconstruction; tiny random SDXL through real Diffusers (seeds, cache, pixel post-process with exact palette, img2img, cancel, input errors) |
| `test_engine_export` | unit | Godot TileSet/SpriteFrames/StyleBox text, Unity meta (bottom-left rects, borders, stable GUIDs) and AnimationClips, Tiled Wang sets, asset writers (no overwrite without permission, dry runs, engine-only sheets) |
| `test_script` | unit | Lua: output and error locations, sandbox escapes (io, os.execute, require, loadfile, string.dump, bytecode), paths outside the allowed folders, memory and time limits, pcall-proof stops, cancel, image/document/asset API, host document as one undo step and rollback, `Editor::replaceDocument` |
| `test_mcp` | unit | MCP protocol layer: discover, envelope and -32022 errors, resultType/serverInfo/ttl, legacy handshake, era locking both ways, argument checks as tool errors, progress and log notifications, base64, root checks |
| `tests/mcp/` (CI, Windows) | end-to-end | conformance suite 0.2.0-alpha.12, every scenario and each spec version, no baseline; Python SDK 2.3.0 (auto, 2026-07-28, legacy) and TypeScript SDK 1.32.2 over stdio and HTTP; the app bridge over a named pipe |
| `tests/engine/` | end-to-end (manual) | Godot 4 headless and Unity imports of the engine fixture |
| `cli_smoke` | end-to-end | every CLI command, JSON output, exit codes, overwrite protection, corrupt-file handling |
| `test_regression` | regression | projects written by 0.1.0, 0.5.0 and 0.8.1 (`tests/data/compat`) open and render identically; golden renders of blend modes, adjustments/masks/clipping, onion skin and the packed sheet with its JSON (`tests/data/golden`) |
| `test_fuzz_regressions` | regression | every input the fuzzers found (`tests/fuzz/regressions`) |
| `ui_audit` | end-to-end (app, offscreen) | every menu command runs; every window it opens has a name for each control and keyboard access; background autosave writes and removes recovery files |
| `perf_budget` | performance | `acestudio_bench` medians against `bench/perf_budgets.json` (optimised builds only) |
| `tests/fuzz` | fuzzing (manual) | libFuzzer + ASan/UBSan targets for projects, PNG, GIF, APNG, WebP, palettes, Lua, MCP (SECURITY.md) |
| Installer test (CI, Windows) | end-to-end | silent per-user install, files and association, CLI from the install folder, AI setup with the bundled Python, silent uninstall keeping user data |

## Recorded results

### 2026-11-01 — Phase 8, version 0.9.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release | ✅ 269/269 CTest, including `ui_audit` (136 commands, 55 windows, 689 controls, 0 unnamed, 0 unreachable; autosave checked) and `perf_budget` |
| Linux, clang 18, AddressSanitizer + LeakSanitizer | all core tests | ✅ 251 test cases, no errors or leaks |
| Linux, clang 18, ThreadSanitizer | core tests except the Python-worker ones | ✅ 234 test cases, no data races (copy-on-write images, parallel compositing and cel compression) |
| Windows CI (MSVC `/W4 /WX`, Qt 6.12), packaged build, run 41314895908 (9d099a3) | everything | ✅ all CTest tests including `ui_audit` (136 commands, 691 controls, 0 unnamed) and `perf_budget`; MCP conformance and SDK clients; **installer test**: silent per-user install, files and association, CLI from the install folder, `ai setup --profile onnx-cpu` with the bundled Python → runtime **ready** (Python 3.12.10, ONNX CPU), silent uninstall with user data kept |
| Test PC (Windows 11), nightly 9d099a3 installer | SHA-256 7a3d03ff… matches CI | 🔶 **SmartScreen blocks the unsigned installer** ("Windows protected your PC"); after Run anyway the wizard starts and shows the EULA page. The rest of the GUI install was not completed on the PC in this session (accepting the EULA is the owner's click); the same installer passed the silent install/uninstall test in CI |

**Fuzzing** (libFuzzer, ASan + UBSan, clang 18):
- First pass: all nine targets, 10 minutes each from seed files (about 12 million inputs).
- Second pass: GIF, MCP, WebP, Lua, PNG and APNG, 10 more minutes each on the grown corpus.
- Then the new GIF decoder: 20 minutes with 4 workers, which found finding 6, and after that
  fix 20 more minutes with 4 workers (391,286 inputs) with no findings.

Six findings were fixed (SECURITY.md); each crashing input is now a regression test.

**Benchmarks** (median ms; `acestudio_bench`):

| Benchmark | VM 2 vCPU, GCC, before | VM after | Linux CI 4 vCPU, GCC | Windows CI, MSVC |
|---|---|---|---|---|
| composite 1024², 20 layers | 58–68 | 34–44 | 28.6 | 33.2 |
| composite 256², 20 layers | 4.4 | 2.2–2.9 | 1.8 | 2.4 |
| onion skin 1+1 (uncached), 1024² | 132–168 | 102–109 | 77.9 | 98.2 |
| stroke 200 px + commit, 1024² | 1.7 | 0.8 | 0.29 | 1.43 |
| project save, 160 cels of 1024² | 1920 | 1057–1270 | 880 | 715 |
| project load, same | 1488 | 474–498 | 333 | 434 |
| autosave cost on the UI thread, same | 1100–1300 (synchronous save) | 0.01 (snapshot) | 0.01 | 0.014 |
| GIF / APNG / WebP encode, 16 × 256² | not changed | 48 / 38 / 76 | 33 / 31 / 64 | 53 / 37 / 111 |

"Before" was measured on the idle VM with this benchmark built against the previous code for
each change: the blend loops, serial cel coding, and deep image copies.

**Golden and old-file checks:**
- 0.5.0 and 0.8.1 projects render identically.
- In the 0.1.0 project, pixels differ only under group content: the documented 0.2.0 change
  to isolated groups. Everything else matches.


### 2026-11-01 — Phase 7 pass, version 0.8.1

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release | ✅ 254/254 CTest, `-Werror` (tasks, MRTR, prompts/resources, Lua memory/require/API, Rule Tiles, multi-page atlas, Tiled sheets) |
| Linux, GCC 13.3, AddressSanitizer | core tests `[script]`, `[mcp]` | ✅ no errors or leaks |

| Check | Result |
|---|---|
| Conformance 0.2.0-alpha.12, `--suite all` | ✅ 228/228, including all ten tasks scenarios (`tasks-status-notifications` has no checks: the server does not send them) |
| Same, `--spec-version` 2026-07-28 / 2025-11-25 / 2025-06-18 | ✅ 150/150, 80/80, 56/56 |
| Python SDK client (`py_client.py`), all modes, stdio and HTTP | ✅ including elicitation-confirmed overwrite, resources, templates, prompts, completions, listen |
| App bridge client (`bridge_client.py`), both eras | ✅ `app_documents`, tab selection, script output with errors, frame PNG, change notifications from a second process |
| Claude Code 2.1.316 (no sign-in) | ✅ `claude mcp add --scope user` from `--print-config claude-code`: `claude mcp list` shows **Connected**. `${CLAUDE_PROJECT_DIR:-.}` expands to `.` outside a session. The project `.mcp.json` shows "Pending approval", as Claude Code requires |
| Codex 0.166.0 (no sign-in) | ✅ `codex mcp list/get` read the printed `config.toml` (command, timeouts). Not checked: a Codex session starting the server |
| Unity 6000.6.7f1 + 2D Tilemap Extras 9.0.1, test PC | ✅ `compare_unity.py`: 11 textures, 190 sprites, 3 clips, 13 keys and 1780 painted cells match: AceStudioAutoTile and RuleTile for Blob47 and Cardinal16 (2 levels each), and the Wang16 dual grid (AceStudioDualGrid, offset half a cell) as painted and after a rebuild. No console warnings |
| Task persistence, real binary over stdio | ✅ a `slow_compute` task keeps running after the client closes stdin; a second acestudio-mcp on the same task folder reports it **completed** with its result; the first exits once it finishes. `notifications/tasks` arrive on a listen stream that asked for them |
| Windows CI, packaged build (MSVC `/W4 /WX`, Qt 6.12) | ✅ conformance 228/228, 150/150, 80/80, 56/56; Python and TypeScript SDK clients; app bridge over a named pipe |
| AceStudio 0.8.1 nightly on the test PC | ✅ the start page shows 0.8.1 and the log shows the bridge listening. Scripts › outline_frame on the knight sample: the Run Script window stays open while the main window's menus work; one Undo takes the script back |
| Nightly `a5326da` on the test PC | ✅ installed over 0.8.1; the Tileset Generator offers Godot / Unity / **+ Rule Tiles** / Tiled |

### 2026-11-01 — Phase 7, version 0.8.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release | ✅ 241/241 CTest |
| Linux, GCC 13.3, no Qt | core + CLI + tests, `-Werror` | ✅ 241/241 |

MCP on Linux:

| Check | Result |
|---|---|
| Conformance 0.1.16, `--suite all` against `--http --conformance-fixtures` | ✅ 19 scenarios pass. The 16 in the baseline are features not offered: resources, prompts, completions, sampling/elicitation and SSE resumability. The suite found one real bug first: a session negotiated at 2025-11-25 refused a request whose header said 2025-03-26. It is fixed |
| Python SDK 2.3.0: auto, `2026-07-28` and `legacy` modes, over stdio and HTTP | ✅ the era is negotiated as expected. Checked: 17 tools in a fixed order, file tools, PNG render, Lua, root limits, overwrite refusal, argument and unknown-tool errors, legacy ping |
| TypeScript SDK 1.32.2, over stdio and HTTP | ✅ |
| App bridge (offscreen app, local socket) | ✅ document info and image; `app_run_lua` change applied and visible; escapes refused; a failing script changes nothing; `app_open_file` |

Engines:

| Check | Result |
|---|---|
| Godot 4.6.2 headless | ✅ all resources load. AceStudio's placement matches Godot's own terrain painting for every cell (Blob47, Cardinal16) |
| Windows CI, packaged build (MSVC, Qt 6.12) | ✅ conformance baseline, Python and TypeScript SDK clients, and the app bridge over a real named pipe (offscreen app): every check passes |
| AceStudio 0.8.0 on the Windows test PC | ✅ the log shows the MCP bridge listening. Scripts › outline_frame on the knight sample adds an Outline layer, and one Ctrl+Z removes it. Set Up AI Assistants shows this PC's `acestudio-mcp.exe` path (JSON-escaped for Claude Code / Cursor / VS Code, a TOML literal for Codex). Sprite Sheet export with Godot + Unity ticked writes `.png`, `.json`, `.tres`, `.png.meta` and `_idle.anim` (+ `.meta`) |
| Unity 6000.6.7f1 on the Windows test PC | ✅ `compare_unity.py`: 11 textures, 190 sprites (rects, 9-slice borders, pivots, PPU), 3 clips and 13 keys all match; no import errors. The clip lengths equal the frame durations |

### 2026-10-31 — Phase 6 second review pass, version 0.7.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release | ✅ 219/219 CTest: sky/ground split on banded skies (castle kept at two shades, wrap), refineCutout (missed legs back, filled gap opened, no specks), the real BiRefNet cut-out from the PC as a regression test, level margins |
| GitHub Actions, Windows, MSVC `/W4 /WX`, Qt 6.12.0 | everything + package | ✅ |

Real models on the Windows 11 test PC (RTX 4070 Laptop, 8 GB):

| Check | Result |
|---|---|
| Parallax › Remove Background (AI) on a repeating castle layer (now cut on a wrapped copy) | ✅ clean cut-out over the sunset layer, and the dialog reports no wrap problems (the earlier build's cut-out failed the wrap check at 38%) |
| Clear Sky › Sky against ground on the same kind of layer | ⚠ the layer's bottom was mist that fades into the sky, so the mist counted as ground and only the top strip went. Undo restored it; the dialog now reports how little was cleared and suggests the AI cut-out (KNOWN_ISSUES) |
| Sandbox, Margins on: grass painted on open water | ✅ a ring of sand around it |
| Slicer › Remove Background (AI) on the 4-knight test sheet | ❌ first build: one knight showed background between his legs (BiRefNet filled the gap at full alpha). Fixed in refineCutout, checked on the exported cut-out → ✅ final build on the PC: four clean knights |

### 2026-10-31 — Phase 6 review pass, version 0.7.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release, and the app with `-Werror` | ✅ 215/215 CTest: levels, phases, rotation, Clear Sky modes, picked background, sheet frames, noisy-texture seam false positives (72 sets), template grid lines |
| GitHub Actions, Windows, MSVC `/W4 /WX`, Qt 6.12.0 | everything + package | ✅ |

Xvfb: three-level set from files with 2×2 phases (8288 pairs, no seams), export (`_base`,
`_level1..2`, `_terrain.json`, `phases`/`phaseOffset` in each JSON), level painting and
Random in the sandbox, slicer colour picking on a framed magenta sheet.

Real models on the Windows 11 test PC (RTX 4070 Laptop, 8 GB):

| Check | Result |
|---|---|
| Tileset Generator, Wang, 2×2-tile textures: dirt base, grass, rock, snow (4 queued SDXL jobs) | ✅ about 40 s each; all "tiles seamlessly"; three levels render as layers. The first build's check flagged 1 of 1536 pairs, an outline corner and not a seam → the per-pixel check reports 0 on the exported PNGs. Grass still came out as bushes on pale stone with the reworded prompt; the negative prompt now also excludes paving |
| Return in the Layout box | ❌ pressed Add Terrain Level → fixed (no default buttons) |
| Parallax: "orange sunset sky with clouds" + "dark stone castle on a hill" | ✅ 43 s and 42 s. ❌ The first layer was named after the second prompt → fixed. ❌ Follow gradient at tolerance 24 cleared most of the castle and there was no undo → fixed: tolerance 6 for gradients, Undo |
| Parallax › Remove Background (AI) on a castle layer | ✅ BiRefNet on CUDA in 9.6 s, sky behind shows through. The cut-out no longer wraps, and the check says so (38%) |
| Return in the tile size box (fixed build) | ✅ no level added |
| Grass prompt: "lush green grass" (with the paving negative) vs "dense short green grass lawn, solid green" | bushes on pale stone again vs ✅ a plain grass texture → the second is now the default |
| Parallax (fixed build): Follow gradient on a castle layer, tolerance 6 then 14, Undo between | Undo restores the layer ✅. Both tolerances cleared only the top band of the banded sky: Follow gradient suits smooth skies; Remove Background (AI) is the tool for these (KNOWN_ISSUES) |
| Slicer on 4 knights over a noisy gradient (test sheet in the samples folder) | ✅ before: 1 sprite (no uniform background). Remove Background (AI): 11.4 s, 4 sprites, opened as a 54×78 4-frame animation. One knight lost part of a leg to the cut-out |

### 2026-10-31 — Phase 6, version 0.7.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release, and the app with `-Werror` | ✅ 207/207 CTest (new cases in the atlas, autotile and asset-tool suites) |
| Python 3.13 + Diffusers 0.42.1 | worker suite + tiny-SDXL plumbing | ✅ 27 + 4. The tileable test checks the VAE is equivariant on the torus and that settings restore byte-identically |
| GitHub Actions, Windows, MSVC `/W4 /WX`, Qt 6.12.0 | everything + package | ✅ |

Desktop checks under Xvfb: every Assets dialog opened and used. Generator with file textures
(0 seams in 1036 pairs for blob, 128 for Wang); sandbox paint and erase; template opened (it
reports seams, as expected for a guide with grid lines); slicer grid mode found 47 tiles and
opened them as a 47-frame animation; atlas packed those frames; UI kit exported (`nineSlice`
per frame in the JSON); parallax flagged a 5 px outline step at the wrap, and Make Seamless
cleared it.

Real SDXL on the Windows 11 test PC (RTX 4070 Laptop, 8 GB):

| Check | Result |
|---|---|
| Tileset Generator › Generate "lush green grass", then "brown dirt ground" (queued) | ✅ 72 s (cold, including PyTorch start) and 41 s; both "tiles seamlessly"; blob set with 0 seams in 1036 pairs. The grass came out as grass on pale stones: the prompt suffix said "game tile", which now reads "seamless repeating texture" |
| Parallax › Generate "orange evening sky with soft clouds", then "dark green pine forest treeline silhouette" | ✅ 43 s and 42 s, 315×180, no wrap problems found. Clear Sky made the forest's sky transparent; gaps between trunks stayed (now an "Also enclosed gaps" option) |

### 2026-10-31 — Phase 5 review pass, version 0.6.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release | ✅ 191/191 CTest |
| Python 3.13 + Diffusers 0.42.1 | worker suite + tiny-SDXL plumbing | ✅ 27 + 3. Includes a cancel mid-step followed by a regeneration that gives the same image |
| GitHub Actions, Windows, MSVC `/W4 /WX`, Qt 6.12.0 | everything + package | ✅ every push |

**Re-scoring real frames from the test PC.** I staged the 21 real frames (walk, regenerated
walk, two idle runs, chests) and ran the checks in a harness:
- The old colour checks did nothing when the character had no palette.
- A 32-colour version gave 0.53–0.69 on visually consistent frames.
- The perceptual profile gives ≤ 0.31 within the character and ≥ 0.41 for chests and
  recoloured knights.
- No false positives on the earlier runs.

Real models on the Windows 11 test PC (RTX 4070 Laptop, 8 GB):

| Check | Result |
|---|---|
| Second launch from Explorer while AceStudio runs | ✅ existing window comes to the front; one window, one taskbar entry |
| Generate tab on a 1080p maximised window | ✅ prompt and negative visible; other settings under Options |
| Cancel right after Generate (worker still importing PyTorch / loading SDXL) | ❌ **crash** (cancel events modified the job map the dialog was iterating) → fixed. ✅ After the fix: "Cancelling after the model has loaded…", cancelled about 40 s later, worker not restarted; the next Generate skipped loading |
| Crash recovery after that crash | ✅ recovery prompt on restart, document recovered |
| Live preview on the frame being generated | ✅ the tile updates during steps |
| Frame tooltips | ✅ e.g. "shape changed (44% overlap)", "ground off by 6 px" |
| Run, 6 frames | ✅ 50–56 s per frame, clear running poses facing right. One frame flagged; regenerating it got worse (63) and also failed the good next frame → fixed: shape is compared with both neighbours |
| Jump, 6 frames (old poses) | ❌ raised hands and head left the image (clipped conditioning) → fixed (`fitPoses`). ❌ Floor drawn under airborne frames set the ground 4–6 px low → fixed (`removeDetachedBelow`). ❌ Auto-Correct lifted a frame off the top and clipped the helmet → fixed (never clips). ❌ crouch-to-air frames failed the 55% shape threshold → fixed (threshold from the poses' own overlap). ❌ identical poses ran twice → fixed (one job; tolerance compare) |
| Jump, 6 frames (fixed build) | ✅ headroom above the figure; nothing needs regenerating; 3 frames flagged ground. Auto-Correct correctly left the two whose sword touches the top edge (no clipping) → Regenerate Flagged now retries them |
| Final build (6e4ed99): 6-frame jump | ✅ 4 SDXL jobs instead of 6 (frames 5 and 6 reuse 3 and 2; ~105 s saved). After Auto-Correct the dialog says why 3 frames still fail, and Regenerate Flagged is enabled for them |
| Cancel mid-frame at Auto precision | ✅ queued frames cancelled at once, no worker restart. The running frame took ~8 s (latent decode after interrupt) → fixed: cancel is raised from the step callback |
| Precision: Auto (FP8) vs Full, same seed and pose, 10 steps | Full 505.5 s against ~20 s for FP8. Different images (PSNR 13 dB), similar quality. Cancel during a Full step restarted the worker → fixed: slow steps are reported as uninterruptible |
| Single pixel-art sprite ("a wooden treasure chest") | ✅ one centred chest instead of a sheet. SDXL put it on floor planks, so the prompt now asks for "isolated on a plain white background" |

### 2026-10-31 — Phase 5, version 0.6.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release | ✅ 182/182 CTest (pose, animation QA, character profiles, job-folder pruning, queued-cancel events) |
| Python 3.13 + Diffusers 0.42.1 (scratch venv) | worker suite + tiny-SDXL plumbing | ✅ worker suite; 3/3 plumbing tests: ControlNet changes the output, IP-Adapter with 1 and 2 references, FP8 weight storage, live preview |
| GitHub Actions, Windows, MSVC `/W4 /WX`, Qt 6.12.0 | everything + package | ✅ |

Real models on the Windows 11 test PC (RTX 4070 Laptop, 8 GB, so model CPU offload).
Downloads went through the Models dialog with each licence accepted, and were checked by
SHA-256:

| Check | Result |
|---|---|
| Download TAESD-XL (9.8 MB), OpenPose ControlNet (2.50 GB), IP-Adapter Plus + ViT-H (3.38 GB) | ✅ 1.8 s, 146.7 s, 221.3 s; all verified |
| First 8-frame walk with ControlNet (FP16 weights) | ❌ ~30 s per step: UNet + ControlNet weights spill past 8 GB into shared memory. Cancelling also showed queued jobs never reached the UI. **Both fixed** |
| Same walk after the fix (FP8 weight storage, FP16 compute) | ✅ frame 1 in 73.2 s (includes loading), frames 2–8 in 46.6–49.4 s, including background removal; QA 88%, frame 5 flagged (81) |
| Regenerate Flagged | ✅ frame 5 regenerated in 46.9 s → 84; all pass, 89% |
| Commit to a blank document | ✅ new 64×64 document, 8 frames at 100 ms, walk tag, preview plays |
| Characters: reference from the current layer (cropped to 29×57) | ✅ |
| 4-frame idle with the reference (IP-Adapter + ControlNet) | ✅ ~48 s per frame; 95% consistency, all pass |
| Commit into a document that has frames, then one Ctrl+Z | ✅ one undo step. ❌ The idle was drawn over frames 1–4 of the walk; **fixed**: actions are appended after the last frame |
| Live preview (plain Generate, 30 steps) | ✅ previews at steps 5–30, 4.4 s apart. ❌ Not visible in the panel on a 1080p layout; **fixed**: moved out of the scrolling page |
| Disk: AI job folders | ❌ 47 kept forever; **fixed**: folders older than 7 days are pruned at start-up |
| 0.6.0 build re-test: cancel an 8-frame run during model loading | ✅ all 8 frames and queue rows show Cancelled, dialog idle; worker restarted after the 10 s grace (loading cannot be interrupted). ❌ Status said "Some frames failed"; **fixed** wording |
| 0.6.0: 4-frame idle committed into a document with a generated image on frame 1 | ✅ appended as frames 2–5 with tag `idle (2–5)`; 98% consistency; 52 s per warm frame |
| 0.6.0: live preview in the AI panel | ✅ visible while generating, hidden when done. ❌ Its fixed 128 px raised the dock's minimum height and pushed the status bar off a 1080p screen; **fixed** and re-verified in a 940×770 window: the preview shrinks to the free space (~56 px), status bar and bottom tabs stay visible |

### 2026-10-31 — Phases 1–4 completion, version 0.5.1

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2 | everything, Release | ✅ 157/157 CTest |
| Linux, AddressSanitizer + UBSan | everything | ✅ 157/157 CTest; the app driven through every Phase 2c action under ASan with no reports |
| Python 3.13 | worker suite | ✅ 26 passed, 3 skipped (real-model tests need the packages) |
| GitHub Actions, Windows, MSVC `/W4 /WX`, **Qt 6.12.0** | everything + package | ✅ (first green build against 6.12 on 2026-10-31); app-local VC++ runtime check passes |

Benchmarks (2-vCPU Xeon VM, Release):

| Measurement | Result |
|---|---|
| Full composite, 1024×1024 × 20 layers (random, mixed blend/opacity) | 115 ms → **67 ms** with banded threading (identical output) |
| Full composite, 2048×2048 × 10 layers | 258 ms → 129 ms |
| Full composite, 256×256 × 20 layers | 8.0 ms → 5.1 ms |

Manual desktop checks (Linux, Xvfb 1456×819 and 2880×1620), real mouse and keyboard input via xdotool:

| Check | Result |
|---|---|
| Polygon (preview, close on first point), Curve (both handles) | ✅ |
| Hue/Saturation adjustment layer with live preview; Cancel removes it | ✅ |
| Layer mask add/edit; Delete in mask mode hides instead of erasing; undo | ✅ |
| Clipping mask (blue clipped to the red base below) | ✅ |
| Move tool drag (original area cleared, block moved) and 3× arrow nudge | ✅ moved 21 px = 3 image px at 700% |
| Tiled Mode › Both draws the dimmed neighbours | ✅ |
| Brush tip from selection saved as `brushes/Brush 1.png` | ✅ |
| Clone stamp stroke; 15× Ctrl+Z back to the pre-move state | ✅ no ASan reports |
| Layer › Layer Mask items: only Add enabled without a mask | ✅ |
| Tools dock width stays the same switching Pencil ↔ Rectangle Select | ✅ |
| Timeline: Shift-click frames 2–4, Duplicate → copies at 5–7, Alt+← → 4–6, Delete → 5 frames, one Ctrl+Z restores 8 | ✅ |
| Timeline: drag frames 2–3 to the end; frame contents read back in order 0, 3, 4, 1, 2 | ✅ |
| `QT_SCALE_FACTOR` 1.5 and 2 on a 2880×1620 screen: icons crisp, text scaled, no clipped or overlapping controls | ✅ |
| Defects found and fixed: crash editing a layer row (synchronous rebuild in the tree's signal handler); clearing a selection in mask mode erased pixels; mask menu items enabled without a mask; tools dock widened by long combo items; first MSVC build of the Phase 2c code failed on C4244 (32-bit `long`) | ✅ fixed and re-verified |

### 2026-10-30 — Phase 4, version 0.5.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2, Python 3.13 | everything | ✅ 125/125 CTest (incl. the real-worker AI tests); Python worker suite 14/14 |
| Windows target via MinGW-w64, `-Werror`, under Wine | core + CLI + tests | ✅ 116 passed, 7 skipped (they need Python, absent in Wine), 1941 assertions; `ai models` / `ai status` find the worker files |
| Real models, CPU (2-vCPU VM, 7 GB RAM) | Python suite with torch 2.15, diffusers 0.42, onnxruntime 1.31 | ✅ Real-ESRGAN x4plus 64→256 px: 6.0 s, PSNR 28.3 dB vs original (bicubic 33.2 dB on this synthetic image; ESRGAN adds texture); ✅ tiny SDXL plumbing 12.8 s; ❌ BiRefNet Lite: OOM-killed above 6 GB RSS at its fixed 1024² input |
| Real downloads | CLI | ✅ Real-ESRGAN anime 17.9 MB in 1.4 s and BiRefNet Lite 224 MB in 12 s from the official GitHub releases, both matching the pinned SHA-256 |
| Runtime setup | CLI and app | ✅ private venv created, `onnx-cpu` profile installed from PyPI, worker restarted with the new packages |

Manual desktop checks (Linux, Xvfb), real input:

| Check | Result |
|---|---|
| AI Studio menu and dock; Upscale ×4 on the knight opens a 128×128 document | ✅ |
| Models dialog: licence, size, state; SDXL licence dialog keeps "Accept and Download" disabled until the box is ticked | ✅ |
| Remove Background with BiRefNet on the 7 GB VM: worker OOM-killed twice (attempt + retry), job Failed with "The system may have run out of memory", worker restarted, editor responsive | ✅ (recovery path); the model itself is unverified here |
| Set Up AI Runtime in a fresh data folder: venv, install, restart, status "AI ready" | ✅ |
| Defects found and fixed: hello blocked for tens of seconds importing torch (now probed after hello); "done" was sent before the worker was free, so the next job was refused as busy; a Diffusers 0.42 API change (VAE tiling); dropped final progress step; AI dock forced the window taller than the screen; long model names widened the dock; Models dialog buttons enabled with no selection; setup text named the wrong destination for a configured Python; log lines stuck in the buffer | ✅ fixed and re-verified |

Windows (GitHub Actions, windows-2022, MSVC, Qt 6.8.3), first fully green run 2026-10-30
(run 40998686282): all 124 CTest tests including the real-worker AI tests, the Python worker
suite on Windows Python 3.14, and the packaged CLI finding its worker files. Three defects only
real Windows exposed, all fixed: MSVC C4996 on `sscanf`/`getenv` (warnings are errors); a
test-fixture bug that took `begin()`/`end()` from two copies of the Python launcher arguments
(harmless on Linux where the list is empty, a crash on Windows where it holds `-3`); and
program/working-directory paths are now normalised to backslashes before `CreateProcessW`
(a defensive change made while diagnosing; not proven to have been needed).

First desktop launch: the CI build started and opened its window on a Windows 11 PC
(NVIDIA GPU, VC++ runtime already installed), copied without the software-OpenGL, DirectX
shader compiler, network and TLS files windeployqt adds, which a Widgets app does not need.

Hands-on checks on that PC (Windows 11, 1456×819 logical desktop, NVIDIA GPU), through
computer use on 2026-10-30 with build 8955520:

| Check | Result |
|---|---|
| Launch; welcome page; Open Project through the native file dialog; knight renders correctly | ✅ |
| Pencil draws, unsaved marker appears; Ctrl+Z twice restores the file and clears the marker | ✅ |
| AI Studio: "AI runtime not set up"; Set Up found Python 3.15.0 through the `py` launcher | ✅ |
| Set Up created the private venv in `%LOCALAPPDATA%\AceStudio\ai\python`; worker started (hello in 0.2 s) and began installing `onnx-windows` | ✅ |
| Cancel Job on the running install: job Cancelled, worker idle and ready | ✅ |
| Install `onnx-windows` on Python 3.15 | ❌ cannot work: onnxruntime-directml has no 3.15 wheels; pip ran for 5+ minutes with no output in the app. Fixed in 53256f7 (version preference, warning, pip output in the log, binary-only installs) |
| Maximised window at 1456×819 | ❌ four stacked right-hand docks needed ~850 px, so the window grew past the screen and hid the timeline; layer buttons and Properties text overlapped. Fixed in 53256f7 (tab groups, smaller minimums; verified at 1456×740 in Xvfb) |
| Properties "File" row | ❌ showed "C:" only; fixed (file name, full path in the tooltip) |

Re-check on the same PC with nightly build c57e5c2 (portable mode, data in `<exe>\data`):

| Check | Result |
|---|---|
| Window fits 1456×819: timeline and Log tabs visible, Layers/AI Studio and Palette/Preview/Properties tab groups | ✅ |
| Set Up AI Runtime with only Python 3.15 installed: warns it is newer than the AI packages support, links python.org, background-removal option disabled; destination shows the portable data folder | ✅ |
| Properties "File" row shows `knight.acestudio` | ✅ |
| Palette buttons with no document open are clipped vertically (cosmetic) | ⚠️ known issue |
| Python 3.14.10 installed by the user: found and accepted, but it was the **32-bit** build (win32 wheels; no ONNX Runtime or PyTorch builds exist) | ❌ fixed: 32-bit detection |
| Build a3c7faf with 64-bit Python 3.14.10 also installed: picked the 64-bit one, rebuilt the AI environment that had been made from the 32-bit one | ✅ |
| Install `onnx-windows` (a3c7faf): pip output streamed into the Log, `win_amd64` wheels, finished in 29 s | ✅ |
| BiRefNet Lite download (224 MB, licence accepted by the user's instruction): SHA-256 verified, state Installed | ✅ |
| Remove background, DirectML (onnxruntime-directml 1.24.4): `RUNTIME_EXCEPTION` in `DmlFusedNode_17_58` | ❌ on this GPU/driver; fixed by falling back (below) |
| Remove background with the fallback: DirectML failed, the retry ran on the CPU; ~16 s for BiRefNet at 1024², result added as a layer | ✅ (CPU) |
| BiRefNet quality on the synthetic `scene.png`: background gradient removed and figure kept, but many flat circles kept as foreground (IoU 0.60 vs the intended mask) | ⚠️ synthetic image is a weak test for a photo-trained model |
| Install `diffusion-cuda` with the old pins: pip took PyPI's CPU-only torch 2.15.0 (126.7 MB) without error | ❌ fixed: `torch==2.14.1+cu126` and a CUDA check after install |
| "checking GPU…" never finished (2.5 h) after the PyTorch install | ❌ fixed: worker protocol stdin moved off fd 0; after the change the probe finished within 30 s of a restart |
| Install `diffusion-cuda` with the fixed pins: torch 2.14.1+cu126 (CUDA 12.6) downloaded from download.pytorch.org and verified; ~4 min including diffusers/transformers | ✅ |
| Device probe: NVIDIA GeForce RTX 4070 Laptop GPU, 8.0 GB | ✅ |
| Real-ESRGAN x4plus download (67 MB, BSD-3, licence accepted on the user's instruction): SHA-256 verified | ✅ |
| Upscale ×4 on CUDA, 512×512 → 2048×2048: 3.1 s for the whole job (model load, tiled inference, 4.3 MB PNG); result opened as a new document; downscaled back it matches the source at 37.6 dB PSNR, edges smooth | ✅ |
| SDXL Base 1.0 + Pixel Art XL file lists checked against the Hugging Face API; URLs pinned to commits 462165984030 / 8bf4a4d9ea28; weight hashes pinned | ✅ |
| SDXL download (6.94 GB, licence accepted on the user's instruction): ~8 min; every pinned SHA-256 matched; Pixel Art XL (170.5 MB) likewise | ✅ |
| SDXL text-to-image with Pixel Art XL on the RTX 4070 Laptop (8 GB, so model CPU offload), 1024×1024, 30 steps: ~50 s for the first job (includes loading 7 GB from disk), ~34 s warm; times read from the job files, ±3 s | ✅ |
| Generated knight sprite is clean at 1024²; the 64×64 pixel-art result (palette-limited, 10 colours) is coarse: 16× reduction, figure drawn small | ⚠️ quality limitation; see KNOWN_ISSUES |
| "Pixel art for this canvas" was unticked whenever the session started on the welcome page, so the first result arrived as a 1024² document | ❌ fixed (b49bd18) |
| Tab in the prompt typed a tab character | ❌ fixed (b49bd18) |
| `diffusion-cuda` with the driver check: NVIDIA driver 621.01 detected → torch 2.14.1+cu130 (1998.9 MB) and onnxruntime-gpu 1.31.1 replacing onnxruntime-directml; ~3 min | ✅ |
| BiRefNet Lite on the CUDA execution provider (no fallback warnings): cold job 6.4 s session + 1.2 s run; warm jobs reuse the cached session: runs of 7.7 s, 2.6 s, 2.6 s (the outlier coincides with the laptop GPU waking); CPU was ~16 s | ✅ |
| Build 43e1f42: "Pixel art for this canvas" ticked after starting on the welcome page; Shift+Tab/Tab leave the prompt | ✅ |
| SDXL + Pixel Art XL on CUDA 13 PyTorch, 128×128 canvas: clean knight sprite placed on the canvas; job logged "succeeded in 55.7 s" (cold: worker start, 7 GB load, 30 steps, offload) | ✅ |
| Remove BG tab: the Run button is below the fold of a ~80 px tab area on a 819 px screen; needs scrolling | ⚠️ usability |
| Install `onnx-windows`: no pip output for 4+ minutes. Same pip from a console (PIP-CHECK.cmd) reached PyPI in 0.8 s and downloaded numpy in under a second | ❌ fixed: pip inherited the worker's protocol stdin and stalled at startup; it now gets DEVNULL (unit-tested; Windows re-check pending) |

**Not yet verified:** anything on an NVIDIA GPU (SDXL quality and speed, CUDA wheels from the
PyTorch index, DirectML), BiRefNet output quality, the `onnx-windows` and `diffusion-cuda`
profiles, and the SDXL/Pixel Art XL file lists against Hugging Face (not reachable from the
build environment).

### 2026-10-29 — Phase 3, version 0.4.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2, Release, `-Werror` | everything | ✅ zero warnings; 106/106 CTest |
| Windows target via MinGW-w64, `-Werror`, under Wine | core + CLI + tests | ✅ 105/105 test cases, 1823 assertions; cli_smoke (incl. all export formats) passed |
| Independent decoder | GIF from the app | ✅ Pillow: 4 frames, durations 100/120/120/120 ms, loop 0 |
| GitHub Actions (Windows MSVC + Linux) | everything | see commit status on GitHub |

Benchmarks (2-vCPU Xeon VM, Release, median ms):

| Benchmark | 256×256 | 1024×1024 |
|---|---|---|
| Full composite, 20 layers | 6.5 | 110.3 |
| Onion skin, 1 ghost each side (populated frames) | 14.2 | 242.7 |

Manual desktop checks (Linux, Xvfb 1600×1000, Qt 6.4.2), real mouse/keyboard input on the
knight sample:

| Check | Result |
|---|---|
| F3 shows tinted ghosts of frames 1 and 3 under frame 2 | ✅ |
| Dragging frame 1 past frame 3 moves it with its 100 ms duration; Ctrl+Z restores the order | ✅ |
| Tags dialog: add "walk" frames 2–3 ping-pong; timeline lists both tags | ✅ |
| Preview dock loops while the canvas stays on another frame | ✅ |
| Export Sprite Sheet: grid, 2×, trim → 128×104 PNG + JSON with both tags and trimmed source rects | ✅ |
| Export GIF twice: second time asks "Replace existing files?" with Cancel as default | ✅ |
| Enter / play button: playback starts and stops on the current frame | ✅ |
| Defects found and fixed during this check: literal "&" in the export dialog's File label; near-invisible summary text; every new tag got the same colour | ✅ fixed and re-verified |

### 2026-10-29 — Phase 2b, version 0.3.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2, Release, `-Werror`, clean build | everything | ✅ zero warnings; 90/90 CTest |
| Windows target via MinGW-w64, `-Werror`, under Wine | core + CLI + tests + bench | ✅ 89/89 test cases, 1518 assertions |
| GitHub Actions (Windows MSVC + Linux) | everything | see commit status on GitHub |

Manual desktop checks (Linux, Xvfb), real mouse/keyboard input:

| Check | Result |
|---|---|
| RotSprite 45° on the knight's body layer: clean edges, no new colours; undo restores | ✅ |
| Dithered gradient red→blue on a new layer (Bayer pattern) | ✅ (after fixing the Shift+G shortcut clash this check exposed) |
| Lasso selection outline; magic wand Alt+click subtracts a region | ✅ |
| Edit menu shows labelled undo ("Undo Gradient") and new items | ✅ |
| Keyboard Shortcuts dialog: filter, conflict (Ctrl+J twice) refused, Ctrl+G saved to settings and immediately creates a group | ✅ |

### 2026-10-29 — Phase 2a, version 0.2.0

| Environment | Build | Result |
|---|---|---|
| **GitHub Actions `windows-2022`, MSVC 2022, Qt 6.8.3, Release, `/W4 /WX`** | core + CLI + tests + bench + app, `windeployqt` staging | ✅ zero warnings; 71/71 CTest; `AceStudio-windows-x64` artifact produced (run 40944993023) |
| GitHub Actions `ubuntu-24.04`, GCC, `-Werror` | core + CLI + tests | ✅ 71/71 |
| Linux, GCC 13.3, Qt 6.4.2, Release, `-Werror`, clean build | core + CLI + tests + bench + app | ✅ zero warnings; 70/70 CTest (69 test cases + cli_smoke) |
| Windows target via MinGW-w64, `-Werror`, run under Wine 64 | core + CLI + tests + bench | ✅ zero warnings; 69/69 test cases, 1192 assertions; cli_smoke passed |

Manual desktop checks (Linux, Xvfb, Qt 6.4.2), driven with real mouse/keyboard events:

| Check | Result |
|---|---|
| Pick colour from palette, pencil stroke, rectangle, bucket fill inside the outline, ellipse | ✅ screenshot reviewed |
| Undo removes the last shape; redo restores it; save writes exactly what is on screen (CLI render compared) | ✅ |
| Tab shows modified dot and Properties shows "Unsaved changes" after edits; "Saved" after save | ✅ |
| New layer above current, 3px brush stroke on it, opacity change reflected in slider and layer list; two undos revert opacity then stroke | ✅ |
| Crash recovery: draw → autosave (5 s interval) → `kill -9` → relaunch → prompt → Recover restores the stroke under the original file path as unsaved; recovery file re-stamped with the new process; saving deletes the recovery files | ✅ |

Benchmarks (`acestudio_bench`, Release, 2-vCPU Intel Xeon 2.8 GHz VM, CPU only — not the
target Windows/GPU machine):

| Benchmark | Before optimisation | After |
|---|---|---|
| Full composite 256×256, 20 layers | 17.74 ms | 9.24 ms |
| Composite 32×32 dirty region of 256×256 | — | 0.16 ms |
| Stroke 200 px + commit, 256×256 | 0.17 ms | 0.34 ms |
| Undo + redo of a paint step, 256×256 | 0.01 ms | 0.01 ms |
| Full composite 1024×1024, 20 layers | 369.48 ms | 108.97 ms |
| Composite 32×32 dirty region of 1024×1024 | — | 0.10 ms |
| Stroke 200 px + commit, 1024×1024 | 2.46 ms | 2.41 ms |

Bugs found by the first real-Windows CI runs and fixed:
- MSVC C4996 on `getenv`/`_wfopen` (now `GetEnvironmentVariableW` and shared `_wfsopen`).
- MSVC C4245 signed/unsigned miniz constant in a test.
- **Reading a file that another handle had open failed on Windows** (`_wfopen_s` opens
  exclusively). Wine did not reproduce this. Regression test added in `test_fileutil`.

Not yet measured: real on-screen frame rate on Windows, high-DPI rendering cost. The Windows
app has been compiled, packaged and unit-tested on Windows, but not yet launched and used
interactively on a Windows desktop.

### 2026-10-29 — Phase 1, version 0.1.0

| Environment | Build | Result |
|---|---|---|
| Linux, GCC 13.3, Qt 6.4.2, RelWithDebInfo | core + CLI + tests + app | ✅ 40/40 CTest (39 unit test cases + cli_smoke) |
| Linux, GCC 13.3, Release, `-Werror` (CI config), clean build | core + CLI + tests + app | ✅ builds with zero warnings; 40/40 |
| Windows target via MinGW-w64 GCC (posix), `-Werror`, run under Wine 64 | core + CLI + tests (no app) | ✅ zero warnings; 39/39 test cases, 584 assertions; cli_smoke passed |
| Cross-platform format check | — | ✅ Windows-built CLI writes a project the Linux build validates; Linux-written project read by Windows build; frame renders pixel-identical |

**Not yet tested:** MSVC compilation, Qt 6.12, the desktop app on real Windows, high-DPI
scaling, and the GitHub Actions workflow itself. Wine is not real Windows: NTFS semantics,
antivirus file locking and `MoveFileExW` behaviour under load still need verification on a
Windows 10/11 machine.

### Manual desktop checks (Linux, Xvfb 1600×1000, Qt 6.4.2)

| Check | Result |
|---|---|
| App launches with a project path argument and opens it | ✅ |
| Canvas fits to window at integer zoom (2200% for 32×32), nearest-neighbour, grid visible | ✅ screenshot reviewed |
| Multiply layer at 43% opacity composites correctly (matches CLI render) | ✅ |
| Layers panel shows group nesting, blend mode and opacity | ✅ |
| Timeline: Enter starts playback, frames advance, Enter stops on the current frame | ✅ |
| Ctrl+Q exits cleanly; settings.json written with recent project and window layout; log written | ✅ |
| Defects found and fixed during this check: canvas fitted before final window size; transport icons blank on platforms without stock media icons; truncated frame label | ✅ fixed and re-verified |
