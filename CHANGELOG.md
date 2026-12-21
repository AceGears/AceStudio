# Changelog

All notable changes are documented here. Format follows Keep a Changelog; versions follow SemVer.

## [0.10.0] — 2026-11-01 — Premium AI game asset studio (unreleased)

### Added
- **A walk or run whose view is told is checked as a figure with legs.** A run towards the viewer
  never shows two feet apart, so its legs went unchecked ("No frame shows two feet apart"; the
  note now says to tell the view). With `--view front` this project's hero's run south and run
  north are reported like its walks: the same leg steps in three and in four pairs of frames
  (looked at in enlarged leg bands for the run south). Made from their first four pictures with
  `--mirror-half`, they pass. For that the check now compares a mirrored step about the middle
  of the head, the middle of the figure and between: a run leans, and a strip mirrored about
  the figure's middle was reported as stepping with one leg. The message names the motion
  ("the run limps").
- **The head is held steady in a strip of pictures.** It was placed by the middle of its outline,
  and a redrawn outline changes from picture to picture (a tuft of hair more on one side). Each
  frame is now moved up to two pixels sideways to where its head best matches the first frame's,
  when that is a clear gain. On this project's hero: in the walk south three of seven frames
  were one pixel aside (26% of the head differed from the first frame's; 4% after), the walk
  west six, the walk east two; the walk south's change from frame to frame went from 15, 36,
  13, 12, 32, 34, 16, 11% to 15, 19, 16, 18, 23, 24, 13, 11%. Held steady, the walk east shows
  a second repeated picture (frame 3) that the offset had hidden. Runs, anchored on the
  figure's middle, are placed as before. `--no-steady` turns it off.
- **Half a cycle of pictures makes a whole one** (`frames --mirror-half`, `mirror_half` in Lua and
  the MCP tool): the other half is added as the pictures' mirror images about the anchor. For a
  walk towards or away from the viewer, where an image model draws the same leg forward in both
  steps. With the first four pictures of this project's hero's walk south and of its walk north,
  mirrored, the check finds nothing (it reported three pairs of frames with the same leg in
  each), and the feet alternate in the motion sheet; the same for the knight from two pictures.
  What a figure has on one side only changes sides with every step: on the hero, hair spikes
  and a belt strap (looked at enlarged). In the dialog it is a box to tick (seen on the test PC
  with nightly `419f8db`). The game's sheet
  was not rebuilt.
- **Strips of pictures: the walk checks see front views, and say when they cannot check.** What a
  strip's figure is was taken from its first frame alone, and a front view was known only by legs
  that touch. So a walk whose first picture stands on one foot, or whose legs are apart, passed
  with its legs unchecked. Now two feet in any frame make it a two-legged figure, and the view
  is told from the head (alike left and right: front or back), or with `--view front|side`
  (command line, `view` in Lua and the MCP tool, **Seen from** in the dialog). Where the
  view cannot be told, or no frame shows two feet, the strip's notes say what was not checked.
  Found on the first walk generated and aligned in one go on the test PC: all four pictures
  lifted the same leg and nothing said so. The check now reports it, and reports the same for
  this project's hero: walk south and walk north show the same leg forward in six of eight
  pictures (looked at; true), which had passed since they were made.
- **The cut removes a rim that is a mix of the background and the outline**, which is what a
  dark outline on white or on a key colour leaves (a hairline, seen on the first pictures on
  white and magenta). Pictures on dark backgrounds come out as before; 72 earlier pictures on
  grey lose 0.4% of their pixels (median), grey sheets 1.6 to 2.6%, their outlines whole on the
  six looked at.
- **A picture that repeats the one before it is reported.** In a strip made of separate drawings
  (`frames`, Frames from Pictures, `ace.frames_to_strip`, the MCP tool) the check now says "Frame 6
  hardly differs from frame 5; the motion pauses there" when 4% or less of the figure changes.
  Measured on the eight walk and run strips made from this project's generated pictures: four of
  the 64 pictures were the one before drawn again (1 to 2% changed; every other step 9% and
  more), in walk east, walk north and twice in run north, and nothing had said so. The check now
  names exactly those four. For animations moved by the rig, frames equal to the one before are
  counted (`ClipCheck::heldFrames`) and not reported: the 21 px test knight's walk has two, and
  whether that reads as a pause was not judged. The top-part message now counts frames from one,
  as the timeline does.
- Frames from Pictures names the picture a refusal is about and selects it in the list
  ("scene.png (picture 3): no flat background…"; it said "frame 3", seen on the test PC beside a
  list of file names). Seen on the test PC with nightly `ed1ce81`. The dialog now lists what the
  check found before its notes: its text has four lines before it scrolls, and "the walk limps"
  lay below them (seen on the test PC with nightly `419f8db`). Counts in three check messages read "2 pairs of
  frames" and "1 frame", not "2 pair(s)" and "1 frame(s)".
- **Motion sheet** for reviews (`.claude/skills/animation-quality/scripts/motion_sheet.py`): one
  picture of an animation for a reviewer who cannot play it: the frames enlarged, what changed
  from each frame to the next, and where the feet touch the ground, frame by frame. It is how the
  repeated pictures above were found. The review skill asks for it before a verdict.
- **Generated pictures to a sprite strip, without AI** (`core/FrameStrip.h`). An image model draws
  one frame per picture, wherever and at whatever size it likes. `acestudio-cli frames
  <picture.png>... --out <folder> [--height H] [--cell WxH] [--anchor head|centre] [--action walk]`
  cuts each picture off its flat background, brings all to one scale, stands the feet on one row
  and puts the head (or the figure's middle) on the cell's middle column, so every strip of a
  character shares one pivot. It writes the strip, a GIF to watch and JSON (cell, ground row, what
  the cut found per picture, the animation checks). `acestudio-cli cutout <picture.png> --out
  <png>` does the cut alone, for props. Also `ace.frames_to_strip` and `ace.cutout` in Lua, and
  the MCP tools `frames_to_strip` and `picture_cutout`.
  - The cut measures its tolerance from the background's own noise, so an outline close to the
    background colour stays (black on black, which the old border cut with tolerance 24 ate); it
    does not run through hairline gaps in an outline; it drops stray specks; and where a picture
    has a blended rim around its subject (and the background is not dark) it trims up to 2 px of
    it, which otherwise shows as a pale halo.
  - A gap that shows the background and a drawn part of the same colour cannot be told apart, so
    such patches are left in, counted and reported. `--key` cuts them out when the background is
    a colour the subject does not contain.
  - Pictures without a flat background are refused with the reason; a subject that touches the
    picture's edge is reported.
  - The rules come from 198 generated pictures of a real game project (190 cut, 8 refused, none
    crashed); the strips match the sheet that hand-written scripts made from the same pictures to
    within a pixel. Numbers and limits: `docs/research/frames-to-strip-2026-12.md`. Run on this
    machine's build of the core and the CLI; the Lua functions are tested; the MCP tools are
    compiled by CI and not exercised. On the test PC (nightly `32eb484`) `frames` made, from eight
    of those pictures, the same strip pixel for pixel as this machine's build.
  - In the app: **Animation › Frames from Pictures…** (add the pictures, set the figure's height,
    watch the strip play, open it as a document or export it). The work runs off the UI thread.
    Run on the test PC through this session's control of it (nightly `32eb484`, eight walk
    pictures: added, played, opened as a document, saved); its owner has not used it. Not tried
    there: Export Strip, Move Up and Down, Remove, the two cut options and Colours.
  - The dialog can add a strip to the open document (**Add to “name”**, one undo step, the
    strip's name as the tag), and has a **Cell** choice for it: the smallest that fits, the open
    document's, or one set by hand. **Open as Document** now makes the document the command line
    makes (`frames --project`), so strips from either go together. Run on the test PC the same
    way: a run strip added to the walk document gave 16 frames under two tags on one layer; a
    name the document already had was refused with the reason; Undo and Redo took the eight
    frames out and put them back in one step. The saved project exported from the command line
    there as a sheet with Godot and Unity files, which were not opened in an engine.
- `acestudio-cli frames --project <file.acestudio> [--tag NAME] [--append]` puts the strip into a
  project as frames under a tag, so a character's strips (one per direction and motion, built with
  one `--cell`) become one project that `export --format sheet --engines godot,unity` turns into a
  sheet, a Godot SpriteFrames file and Unity animation files. An existing project is only touched
  with `--append` (add) or `--force` (start again); a strip with another cell or a tag that is
  taken is refused. With `--margin 0` the feet stand on the cell's bottom edge, which is the
  bottom-centre pivot those exports write. Run on 64 real generated pictures (walk and run, four
  directions): one project with eight tags, a 640 x 672 sheet, the feet on the same row in all 64
  cells. The MCP tool `frames_to_strip` takes `project`, `tag` and `append` (compiled by CI, not
  exercised). The dialog does not have this step yet; in Lua, `doc:add_frame`, `doc:set_cel`
  and `doc:add_tag` do it by hand.
- Drawn shadows: `frames` and `cutout` find a shadow drawn onto the background (a darker shade
  of the background's own colour that lies open to it), say that it was left in, and remove it
  with `--shadow` (Lua `shadow = true`, MCP `shadow`, a tick box in the dialog). Run over 190
  real generated pictures: found in 14 (17 with `--key`); 15 of those 17 are drawn shadows, all
  looked at; two are mistakes, a grey rock without an outline on a grey background and a scene
  with a pale border. That is why it is an option and not the default. Not looked for on dark
  backgrounds.
- Tests: the end-to-end model download test no longer guesses a port and waits a fixed time for
  its local server (it failed once on CI with "connection refused"); the server takes a free
  port and reports it.
- Fixed before anyone installed it: the sheet cut of the entry below (nightlies `f615e34` to
  `e804c59`) left a pale rim around every subject of grey sheets, which the old cut had not.
  Found by cutting five real grey sheets with the build before and after. The sheet cut now
  uses the tolerance the sheet's own border shows, as before, together with the new protection
  against hairline gaps, and a blended rim is trimmed where a picture has one. Grey sheets come
  out as they did (within 0.9% in pixels, looked at side by side); black sheets keep 3.9 to 4.2%
  more, their outlines. The same rule now trims the rim of single pictures that are not reduced.
- Sheets on a black background keep their outlines. Cutting a generated sheet into its subjects
  (`slice --cells`, the generator's pose sheets) now uses the same cut as `frames`. On a real
  seven-pose sheet on black, the old cut removed the dark outline all around each figure and ran
  through hairline gaps into the belt; the new one keeps both (14,759 px more over the seven
  figures, 4.1%; cut by the build before and the build after). The AI animation dialog's "remove background" uses it too (CI-built, not run). One
  consequence: a band of the background's colour narrower than 5 px that crosses a figure is now
  taken as drawn and stays; before, it was cut as a gap.
- Animation check: frames that are separate drawings (`Clip::redrawn`, set by `frames`) are no
  longer compared pixel for pixel by the head check, which reported the head as lost in every
  strip of generated frames. A close colour now counts there, and a head that really is missing
  is still reported.
- `acestudio-cli animate` writes a GIF beside every strip (`<name>_<action>.gif`, named as
  `preview` in the JSON), so a clip can be watched and not only looked at frame by frame. When a
  walk, run or sprint does not step (legs barely move, or only slide), it now says so in plain
  words and names what does work: drawn poses joined with `cycle`, or frames redrawn with
  `ai generate --reference`. `--json` carries the same lines in `advice`. The app's Animate
  Sprite dialog shows the same advice under the preview (CI-built, not run on the PC).
- Animation check: a walk, run or sprint of a two-legged sprite whose legs barely move is now
  reported ("The legs barely move ..."). Found on a real 68 px character: the generated front
  walk shifted its feet by a pixel or two and passed every existing check. The measure is the
  share of the leg area whose outline changes between any two frames; four hand-finished walks
  and three runs of that character measured 0.37 to 0.58, the weak walk 0.25; the limit is 0.30.
  This reports the weak walk; it does not make the walk better.
- `acestudio-cli ai generate` can use FLUX.2 klein and its reference images, which until now only
  the app could: `--reference ref.png` (up to four, in order) and `--model flux2-klein-4b`.
  klein is chosen when a reference is given; its default is 4 steps. Options klein cannot honour
  (`--negative`, `--tileable`, `--init`) are refused with the reason rather than ignored, and a
  LoRA made for another model is refused. Mistakes in the request are reported before any model
  is looked for. Not built locally into a real generation: the request checks are covered by
  `cli_smoke`; an end-to-end run with the model needs the test PC.

### Fixed
- **Frames from Pictures** and the **Effect Generator** were higher than the test PC's screen
  (1536 × 864, 816 px above the taskbar), so their buttons lay under the taskbar: they needed
  822 and 919 px. Seen on the first run of nightly `32eb484` there; the Effect Generator's
  options added since `b5f9e9b`, the last nightly run there, had not been seen on a screen. Both
  now have
  their options two to a row, and open no larger than the screen: 660 and 752 px on the test PC
  (nightly `d3100ff`, window sizes read from Windows, buttons seen). The Effect Generator's
  preview is at least 320 px high instead of 400 and takes the rest of the height. In Frames
  from Pictures the text on what the cut found has four lines and scrolls.
- The UI audit measures the least height every dialog's layout allows, so this is caught in CI.
  It runs offscreen, where the two dialogs measured 12 to 15% more than on the PC; its limit of
  770 px stands for 690 px on a 1366 × 768 screen by those two measurements alone.
- "8 frame(s)", "3 file(s)" and "16 color(s)" read "8 frames", "3 files" and "16 colours" (six
  texts; compiled by CI, the first seen on the test PC).
- A crash while the app closed with a document open: a closing view told the AI service, already
  deleted, that drawing had stopped. Found by the UI audit's crash report
  (`AiService::setDrawing`); the connections now go with the AI service.
- Background threads (Home page thumbnails, Library scans, MCP scripts) are waited for (up to
  5 s; 20 s in the UI audit) before the app shuts down, so none runs on while it is torn down.
  This did not end the UI audit's occasional crash at exit (see KNOWN_ISSUES); the audit now
  prints a crash report with a stack trace when it happens.
- In-betweens of a bobbing figure (a run) no longer have holes inside the shape (dark specks in
  hair or clothes): enclosed gaps that neither key has are filled with the colour their pixels
  voted for. Gaps drawn in the keys stay open.
- Short-legged characters (walk, run and BVH retargets) no longer show thin slivers of leg left
  behind between the boots: a boot now leans with its stride (each row slides a little more than
  the one above) instead of jumping sideways, and a narrow strip of shadow between the legs moves
  with the nearest leg rather than staying with the body.
- Cutting a generated sheet (`slice --cells`, and sheets in the generator) no longer removes dark
  clothes with a black background or pale ones with a white background: how close a colour must be
  to the background is now measured from the sheet's border instead of being fixed. Pieces of one
  cell that touch are one sprite, and `slice --cells` no longer writes two sprites of one cell to
  the same file (the second is named `_2`).
- Animate Sprite: a big-headed side-view character with short legs was read as an object and its
  walk floated. Its legs are now found (the split between the legs may start above a staggered or
  treaded sole, and a figure taller than wide needs it for a ninth of its height, not a sixth).
  Legs shorter than a quarter of the height walk with each boot as one rigid piece that slides and
  lifts, instead of being cut at a knee, which tore the boot.
- Scrolling a page no longer changes a drop-down, number box or slider under the pointer.
- Clean 32 px sprites were scored 0 as "noise".
- Model downloads refuse non-HTTPS URLs (except to this machine) and no longer send an access
  token to a different host after a redirect.
- Upgrading from 0.9.x removes the leftover licensing files (EULA.txt, trial.json, licence.key)
  and the TrialStartMs registry value.
- `acestudio-mcp --http` no longer runs without authentication. It reads the bearer token from
  `ACESTUDIO_MCP_TOKEN` or `--token-file`, or generates a random 256-bit token and saves it in
  `mcp-http-token` in the user data folder. `--token` warns that the token is visible in the
  process list; `--no-auth` is for tests only.
- The app bridge between AceStudio and acestudio-mcp checks that the process at the other end
  belongs to the same user, so another user who takes the bridge's name first cannot receive
  document requests or Lua code.
- AI jobs are refused when a path in them points outside AceStudio's AI folders, the model
  folder or the job's own folder (inputs may also be files you chose). The AI worker also
  refuses relative paths and `..` in job paths.
- Setting up the AI runtime no longer lets one pip run search both the PyTorch index and PyPI.
  torch comes from download.pytorch.org alone (`--no-deps`); its dependencies and every other
  package then come from PyPI in separate runs.
- Dock tab labels (Layers, AI Studio, Palette, Preview, Properties) followed the text size up
  but not back down; they now follow every change.
- The UI audit (`--ui-audit`, `ACESTUDIO_UI_SHOTS`) waits for a page's fade-in before checking and
  capturing it; Home, AI Studio, Characters and other pages were captured blank.
- Wing flap: the wing no longer covers the dragon's head (the body is drawn over the wings), never
  folds to a single edge-on row and never hangs upside down below its root; a lowered wing keeps at
  least 42 % of its height and spreads sideways, so the silhouette area varies far less (about 8 %
  instead of 20 % on the 128 px benchmark dragon).
- Walk and run: a front-facing figure holding a shield or a sword is recognised as seen from the
  front (the legs decide, not the whole sprite), so it steps in place instead of scissoring its legs
  together; arms and held items move as rigid blocks instead of being sheared into steps.
- Fire effect: flame tips are no longer cut off flat at the top of the canvas (the flame is
  fitted under row 1); the flame splits into separate tongues at the top instead of one
  teardrop; it changes at an irregular rate (each tongue's rise surges and slows, the fire
  breathes in gusts); no lone pale pixels on the dark rim and no torn-off single pixels.
  Logs and stones stay untouched, colours stay the sprite's own, and the loop is now exactly
  seamless (the noise cells fit the rise period).
- Animation checks (`checkClip`) now report ping-pong cycles (poses played forwards then
  backwards) and a top part (head, horns, wing tip) losing over 40% of its pixels, as
  `anim_qa.py` does. Wing flaps lost their 70% size-change exemption and use the 8% limit of
  the animation standard, so the current row-fold flap is reported as failing until the part
  rig lands (ADR-ANIM-001).

### Added
- **Effect Generator: pixel effects made by code** (Animation › Effect Generator;
  `acestudio-cli fx list|render`; MCP `pixel_fx_list`, `pixel_fx`). 234 effects in 11 categories
  (explosions, fire, magic, ice, lightning, water, weather and nature, combat, pickups, emotes, sci-fi), with no AI
  model and no source image. Each frame moves particles, snaps them to whole pixels, colours them
  from a six-colour ramp and fades them by dropping pixels in an ordered pattern, so alpha stays
  0 or 255 and no colour is invented. Choose the size (16-256 px), length, speed, one of 15 colour
  ramps, the glow (dithered, soft or none), mirroring (effects that travel point right), a turn in quarter turns (`--angle 90|180|270`, so a fireball or a slash can point up or down; pixels move, none change) and a seed; the same seed gives the same animation.
  **Dark outline** (`--outline`) draws a one-pixel dark line around shapes of four or more joined pixels, so light effects
  (slash, snow, lightning) read on a light background; lone sparks, fading pixels and the glow are left alone, and it adds one colour.
  **Layers:** `explosion+shockwave` draws up to four effects on one canvas, back to front (the dialog's *On top of it* list adds one);
  the first gives the size, length and speed, each keeps its own colours, and the result loops only if every layer does.
  **Play backwards** (`--reverse`) reverses the frames, so a burst gathers into a point.
  Under the preview: Pause/Play, a frame slider, and a backdrop choice (dark, light, grey, checkerboard) for judging an effect
  on the kind of background the game has (CI-built; not yet run on the test PC).
  A saved sheet is one row of frames while that is at most 4096 px wide; a longer effect wraps onto more rows, and the
  JSON gives each frame's rectangle with `columns` and `rows` (a 120-frame, 256 px effect was 30,720 px wide before,
  wider than engines and graphics cards accept).
  The dialog has a search box and **Export…** (strip PNG + GIF + JSON, the same writer as the
  command line); Lua scripts get `ace.pixel_fx_list()`, `ace.pixel_fx_palettes()` and
  `ace.pixel_fx(id, options)`. Looping effects close seamlessly; one-shots end empty. Checked on the test PC with nightlies
  `17a4e77` and `0e2a334`: the dialog lists the effects, the preview plays, Mirror flips it, Open as
  Animation makes a 12-frame tagged document, and the colour list (with swatches), the glow list,
  New Variation and a typed size all change the preview. Checked again with nightly `b5f9e9b`:
  the search box narrows the list ("fireball" leaves Fireball and Explosion), Turn › Quarter turn left points the fireball up, and
  Export… saved `fireball.png`, `.gif` and `.json` (angle 270) into the chosen folder; from the command line
  there, `--angle 270` works, `--angle 45` is refused, and a 40-frame, 128 px effect saves as a 4096 x 256 sheet.
- **Editable rigs saved with the project** (Rig panel; Animation › Auto-Rig Current Layer;
  `acestudio-cli rig show|auto|pose`). A rig is a tree of bones, the layers each bone moves, and
  two-bone IK chains, with joint limits and locks; every edit is one undo step. Auto-rig cuts a
  sprite with legs into part layers (body, thigh, shin, foot, arms) in a new group, with bones and
  leg IK, and hides the original layer. Pose the bones (turns, root move, IK reach), see them on the
  canvas, and bake the pose into a frame: the parts of a chosen rest frame are moved and turned
  pixel-art safe (whole pixels, RotSprite, no new colours), so baking again never compounds. Saved
  as schema 4 only when a document has a rig (ADR-ANIM-004, `docs/project-format.md`).
- **Rig keys with curves** (Rig panel › Keys; `acestudio-cli rig key|unkey|rest|bake`). Key a pose
  on a frame with a linear, eased, stepped or Bezier curve; the frames in between are eased, and
  Bake Keys draws them all from the rest frame in one undo step. Keys and the rest frame are saved
  in the rig (rig version 2; a rig without keys is still written as version 1) and follow frames
  that are inserted, moved or deleted.
- **Motion onto a saved rig** (ADR-ANIM-002 section 3.3): `acestudio-cli rig motion <project>
  <motion.bvh|.glb|.gltf|preset:NAME> --out <project>` turns a 3D motion into keys on the project's
  rig, one per sampled frame (frames are added at the end as needed), which can be edited like any
  other key and baked (`--bake` bakes them at once). Auto-rig names are matched (body, legs, arms),
  as are bones named after skeleton joints (`LThigh`, ...); `--bones "rig bone=Joint"` pairs any
  other. IK chains put the feet where the motion's feet are, scaled to the rig, never below its
  ground. Same timing, view and `--map` options as `retarget`. Arms keep their drawn pose and turn
  by how much the motion's arms turn (a sprite drawn with raised daggers keeps them raised);
  `--absolute-arms` points them where the motion's arms point instead.
- **Wing rigs take motion**: `rig motion` on a rig made with `rig auto --as wings` now keys the
  wing bones from the motion's own wing bones (`preset:wingbeat`: beat and fold) or its arms
  (`preset:flap`: beat only), instead of refusing. Core: `mocap::wingSource`.
- **Direction sets from scripts**: Lua gains `ace.directions(views, motion, opts)`: a motion in
  eight, four or named directions, each on the nearest drawn view (or its mirror), as the
  `directions` command makes them, and `ace.turn_clip(views, from, to)` for a turn on the spot.
- **Arm boxes from scripts and AI tools**: `doc:auto_rig` takes `arms = {{x, y, w, h}, ...}` and
  the MCP `rig_edit` tool takes `arms`, as `rig auto --arms` does.
- **IK with stretched bones no longer stops short**: with a stretched upper bone the solve could
  settle on a straight leg just short of a target a bent leg reaches; it now starts again from
  bent poses and keeps the nearest.
- **Rigged flyers get a tail**: `rig auto --as wings` cuts the tail into a part on its own bone
  and `rig motion` moves it: by the motion's own tail when it has one, else a small wave with the
  beat.
- **No hole under a rigged wing**: auto-rig keeps a copy of each wing's root in the body part, so
  a wing lifted off the back leaves no gap.
- **Rigged wings crease**: `rig auto --as wings` gives each wing a tip bone its part bends with,
  and `rig motion` creases the wing there as the motion's wing folds (gently; the rest is still
  drawn shorter).
- **Motion Studio**: two **Wing joints** boxes pick the motion's joints the wings start at
  (what `--wings A,B` does).
- **Rig panel**: **Bends with** also lists bones further down the chain, and changing it keeps
  the part's blend width.
- **Rigged fish bend**: `rig auto --as fins` now gives the body a spine (`body`, `spine 1`, ...)
  that the body part bends along, and `rig motion` runs the motion's wave down it as well as
  moving the fins.
- **Parts bend along a chain of bones**: `rig skin --bone` (and MCP `rig_edit` skin, Lua
  `set_rig`) now takes a bone further down than a child: the part bends at every joint on the way
  (a tail, a spine). Bends across a single joint are drawn exactly as before. Such rigs are saved
  as rig version 5.
- **Wing joints by hand**: `retarget` and `rig motion` take `--wings JointA,JointB` (Lua
  `wings = {"JointA", "JointB"}`, MCP `wings`): the two joints a skeleton's wings start at, for
  skeletons whose wing joints are not named wing. The wings then beat, fold and sweep with those
  chains instead of passing for arms. With `retarget` it means `--body flyer` unless a body is given.
- **Fin rigs take motion**: `rig motion` on a rig made with `rig auto --as fins` now keys the
  tail fin from the end of the motion's spine and the other fins from its fin joints
  (`preset:swim`), instead of finding nothing to match. (The body was rigid then; see "Rigged
  fish bend".) Core:
  `mocap::swimSource`.
- **Fins foreshorten**: with `retarget --body swimmer`, a fin whose joint swings toward or away
  from the viewer is drawn shorter there (down to half its length), and a note says by how much.
- **Rig panel: Length**: the Pose group has a Length box (10 to 400%) for the selected bone's
  stretch, next to Turn; keys set from the panel carry it.
- **IK with stretched bones**: an IK chain now reaches its target when its bones, or a bone above
  them, are stretched in the pose (it solved for the unstretched lengths before, so the foot
  missed). Poses without stretch solve exactly as before.
- **Automatic body from the motion**: `retarget` without `--body` (also Lua's `ace.retarget` and
  Motion Studio's Automatic) now animates the sprite as a flyer when the motion's skeleton has wing
  bones and as a swimmer when it has no legs, and says so in a note; before, both needed `--body`.
  Humanoid and legged motions choose as before. Core: `mocap::autoBody`.
- **Six legs**: motions whose skeleton stands on six (or eight) legs are read: `retarget --body
  quadruped` and `rig motion` pair a six-legged sprite's or auto-rig's legs with the motion's hind,
  middle and front pairs from the back forward. On four drawn legs the middle pairs are left out;
  a four-legged motion still drives six drawn legs. New built-in preset `hex-walk` (an insect's
  alternating tripod, 0.6 s loop).
- **Wing bones**: `retarget --body flyer` now reads a skeleton's own wings (two chains of joints
  named wing) instead of needing humanoid arms; the drawn wings then also fold on the way up and
  sweep. A winged four-legged skeleton is no longer refused. New built-in preset `wingbeat` (a
  bird's skeleton, 0.6 s loop); presets say `winged` in Lua's `ace.motion_presets()`.
- **Fins follow the body's bend**: on a swimming fish (Animate's swim and `retarget --body
  swimmer`) each fin's columns now move with the body's columns next to them instead of the fin
  riding in one piece, which showed a thin line under the goldfish's belly as the tail lifted.
- **Fins paddle on motion-driven fish**: with `retarget --body swimmer`, a motion's fin joints
  (off the spine, named fin, flipper, pectoral, pelvic or dorsal) turn the sprite's other fins
  about their roots. The `swim` preset gains two pectoral fins that paddle in turn and a dorsal
  fin. Motions without fin joints leave the fins riding the body, as before.
- **Sideways tail and head swing on four-legged rigs**: `rig motion` now draws a rig's head,
  neck and tail shorter while the motion swings them toward or away from the viewer, and says by
  how much. Poses gain a per-bone `stretch` (the bone's length as drawn times a factor; its parts
  and children follow): `rig pose|key --stretch "tail=0.7"`, Lua
  `{stretch = {tail = 0.7}}`, MCP `stretch`. Rigs whose keys use it are saved as rig version 4
  (others keep their lower version).
- **Fish swim to a 3D motion**: `retarget fish.png preset:swim --body swimmer` (Lua and MCP
  `body = "swimmer"`, **Fish** in Motion Studio's Body box) bends a fish-like side view with the
  motion's spine and turns its tail fin. New built-in preset `swim` (a fish skeleton, a wave down
  the spine, 0.8 s loop); presets now say `swimmer` in Lua's `ace.motion_presets()`.
- **Thin legs under a long body are found**: a foot need only be a twelfth of the sprite's
  smaller side, not of its width, so a long tail or neck no longer hides thin legs and the
  animal auto-rigs and animates as four-legged.
- **Long necks and tails bend**: auto-rig gives a long neck or tail of a four-legged side view a
  second bone from its middle on (`neck` and `head`, `tail` and `tail tip`) and bends the part
  across the joint; `rig motion` makes the tail's tip trail the tail and keeps the head half
  level as the neck nods.
- **`rig motion` in Lua and MCP**: `doc:rig_motion("preset:quad-walk", {facing = "left", legs =
  {[0] = "hind-near"}, bake = true})` keys a motion onto a document's rig and returns the keyed
  frames and what drives each bone; the MCP tool `rig_motion` runs the command line's `rig motion`
  with every option (`facing`, `legs`, `bones`, `bake`, camera and timing).
- **Four-legged rigs have a head and a tail**: auto-rig cuts the head and the tail of a
  four-legged side view out of the body into parts of their own, on bones from where they leave
  the body, and `rig motion` nods the head and swings the tail with a four-legged motion's head
  and tail. The head bone also tells which way the animal faces.
- **Four-legged `rig motion` and wings, refined**: feet now keep their drawn angle to the ground
  instead of tilting with the leg; `--facing left|right` overrides the facing read from the art and
  `--legs "0=hind-near,1=hind-far,..."` pairs the rig's legs with the motion's by hand. Retargeted
  wings wave a thin tail with the stroke, as Animate's flap does, and Motion Studio has a wing line
  and uses a selection in the document as the wings.
- **`rig motion` takes four-legged motion**: on a four-legged sprite rigged with auto-rig, a
  four-legged motion (such as `quad-walk`) becomes pose keys: hind legs follow the motion's hind
  legs and front legs its front legs, the back pitches with the motion, and the body rises and
  sinks. The rig's facing comes from its art (the head end), and the legs are scaled by their
  straight reach so a stiff-legged drawing is not made to crouch.
- **Wings take 3D motion**: `retarget --body flyer` puts a humanoid motion's arms on a winged
  sprite drawn from the side. Each wing turns about its shoulder as the matching arm rises and
  falls (the wing as drawn is the top of the stroke), the hand end trails as the elbow bends, the
  far wing swings a little less, and the body rises and sinks with the hips. A new built-in
  preset, `flap`, beats the arms like wings twice a second. `--wing-line` sets where the wings
  start, as in Animate. Lua (`body = "flyer"`, `wing_line`), the MCP `motion_retarget` tool and
  Motion Studio's new Body box take it too.
- **Retargeting from scripts and AI tools**: Lua gains `ace.retarget(sprite, motion, opts)` (the
  posed frames, durations and notes, from a preset or a BVH/glTF file) and `ace.motion_presets()`;
  the MCP server gains `motion_presets`, `motion_retarget` and `motion_directions`, which run the
  CLI's `motion list`, `retarget` and `directions`.
- **Four-legged bodies move with the motion**: the back now rocks with the motion (the front and
  back of the body rise and sink with the source's shoulders and hips), and the drawn head and
  tail bend up and down with the source's head and tail. Head and tail are found by shape, like
  the legs: the end furthest forward and the end furthest behind the hind legs. The body bends
  column by column in whole pixels, so its colours and outline stay as drawn. The `quad-walk`
  preset now nods its head and lifts its tail.
- **Motion Studio is a dockable panel** (ADR-ANIM-002): **Animation › Motion Studio** now opens a
  panel instead of a dialog that blocked the window. It opens floating the first time and docks
  like the other panels (Window › Motion Studio shows or hides it). **Use Current Sprite** puts
  the loaded motion on another sprite or frame without reloading the motion or resetting the
  camera, and Open as Document keeps the panel open. Playback stops while the panel is hidden.
- **Parts that bend across a joint** (ADR-ANIM-004): a part layer bound to one bone can also
  follow a child of that bone (`rig skin <project> --layer L --bone CHILD [--blend PX]`), so a
  one-piece arm or leg bends smoothly at the elbow or knee instead of turning rigidly. Pixels
  before the joint follow the parent bone, pixels past it the child, and a band either side of the
  joint mixes the two. Drawn with the same 8x Scale2x sampling as turned parts, so only the
  sprite's colours appear; at rest, or when both bones turn together, the part is drawn exactly as
  a rigid one. Rigs that use this are saved as rig version 3 (others stay as they were). In the
  Rig panel, Bends with sets it for the current layer, and the parts list marks bent parts.
- **Four-legged motion** (ADR-ANIM-002 section 3.5): `retarget` puts a four-legged motion on a
  four-legged sprite (`--body auto`, the default, picks this for sprites read as four-legged; also
  in Motion Studio and `directions`). The motion's legs are found by shape, not by name: chains of
  joints that reach the floor, front and back told apart by which way the body travels or where
  the head is. Each drawn leg follows the source leg at its end (hind or front) and side (near or
  far), measured from where the foot is drawn, and the body rises and sinks with the motion. A
  built-in `quad-walk` preset (a four-beat walk) was added to the motion library.
- **Direction sets** (ADR-ANIM-002 section 3.4): `acestudio-cli directions <views folder>
  <motion|preset:NAME> --out <project>` plays a motion in 8 (or 4, or listed) directions from the
  views you drew, PNGs named by view (`s`, `se`, `e`, ... or `front`, `right`, `back-left`, ...).
  Each direction uses the nearest drawn view, or the mirror of the opposite side's view, and the
  motion is seen from that direction; a direction more than 30 degrees from every drawn view is
  flagged so the missing view can be drawn. The result is one project with a tag per direction
  (`walk_s`, `walk_se`, ...), every direction standing on one ground row; `--turn-clip s,n` adds a
  turn on the spot that cuts between the drawn views. `retarget` takes the drawn turn of its
  sprite from the direction set (`RetargetOptions::drawnTurn`) instead of guessing front or side.
- **Arm boxes for auto-rig** (`acestudio-cli rig auto --arms "x,y,w,h;x,y,w,h"`): arms the
  silhouette analysis misses (it looks only beside the legs) can be marked as boxes; every pixel
  inside a box becomes that arm's part, turning about where the box meets the body.
- **Motion library** (ADR-ANIM-002 stage 3b). Six built-in motions made by code, so none carries
  a licence: idle, walk, run (loops) and jump, attack, hurt (played once). Motion Studio has a
  Library row (pick a preset, Save as Preset…, Remove); saved presets are BVH files in
  `<user data>/motions`, and saving a glTF/GLB animation converts it to BVH.
  `acestudio-cli retarget <sprite> preset:walk` uses a preset; `acestudio-cli motion list | export |
  save | remove` manages the library (`--library <folder>` for another one). BVH can now be written
  as well as read (`motion export`).
- **Lua and MCP for rigs, vector shapes and the palette lock.** Lua: `doc:rig()`, `set_rig`,
  `auto_rig`, `pose_rig`, `key_rig`, `unkey_rig`, `bake_rig`, `vector_shapes`, `set_vector_shapes`,
  `rasterize_vectors`, `palette_locked`, `lock_palette`, `off_palette`, `conform_palette`
  (docs/lua-api.md); `doc:layers()` entries carry the layer `id`. MCP: `rig_show`, `rig_edit`,
  `vector_show`, `vector_edit`, `palette_show`, `palette_edit`.
- **Palette lock** (ADR-ANIM-006; Palette panel › Lock palette, Conform; `acestudio-cli palette`).
  A locked project refuses palette edits and snaps painted, pasted, imported, generated and vector
  pixels to the palette in any colour mode; Conform snaps existing cels in one undo step and
  `palette check` reports off-palette pixels. Saved as a document extension, no new schema.
- **Vector shapes** (ADR-ANIM-005; Tools panel › Keep as vector shape; `acestudio-cli vector`).
  Lines, rectangles, ellipses, auto-closed polygons and Bezier curves can be kept as shapes on the
  cel with solid, dashed or dotted strokes of any width and solid or gradient fills (ordered-dithered
  by default), drawn pixel-perfectly. Shapes follow frames and layers and undo as one step; Layer ›
  Rasterize Vector Shapes keeps the pixels. Saved as schema 5 only when a document has shapes.
- **Auto-rig wings and fins:** flyers get a body bone and a bone per wing, fish a body bone, a tail
  fin and fin bones (the cuts the animator already uses). Choose Legs, Wings or Fins in the Rig
  panel or with `rig auto --as`.
- **Drag bones on the canvas:** a bone's tip turns it, an IK chain's tip reaches, a root's joint
  moves the figure, and Ctrl+drag edits the rest bones.
- **In-betweens for pixel art** (Animation › Generate In-betweens…, and `acestudio-cli inbetween
  key1.png key2.png ... --out folder`). New frames between drawn key frames: each pixel of a key
  finds where it went in the next and is moved part of the way, so colours are never blended, the
  palette is kept and edges stay hard. 1 to 7 in-betweens per pair, optional loop, durations split
  from each key or fixed, and an area check that flags in-betweens whose pose changes too much
  (ADR-ANIM-003). In the app it works on the current layer across the selected frames as one undo
  step; other layers hold their key's picture.
- **A walk from drawn poses** (`acestudio-cli cycle pose1.png pose2.png ... --out folder`). A sheet of
  drawn walk poses usually cannot be played as it is: every pose is a drawing of its own. `cycle`
  uses one pose's head and upper body in every frame, puts each pose's drawn legs under it on one
  ground line, and orders the poses into stand, step, stand, other step. It writes a strip PNG, a
  GIF and a JSON file. Front and side views are told apart; `--view`, `--order` and `--master`
  override what it works out. Not yet in the app's dialogs.
- The clip checks report a walk whose legs only slide (each foot the same drawing in every frame,
  on figures of 96 px and more) and a front-view walk that steps with the same leg twice.
- Motion Studio (Animation > Motion Studio): load a BVH motion and see it in 3D (drag to turn and tilt,
  wheel to zoom) beside the sprite it drives. Turn, tilt, roll, view presets and perspective set how the
  motion is seen; the art is never turned, and a camera far from the drawn view is flagged.
  Retargeting moves positions, not rotations: the feet follow the projected ankles (scaled to the
  sprite's own leg length), knees come from IK, planted feet stay on their own ground row, the body
  leans with the spine and the arms point where the source arms point. Bones are found by name (CMU,
  Mixamo, 3ds Max, Daz, Unreal, Blender) or by the skeleton's shape. `acestudio-cli retarget` does the
  same headless and writes the source skeleton beside the result. Two-legged sprites only for now;
  FBX must be exported to glTF or BVH first. See docs/agents/ADR-ANIM-002-motion-studio.md.
- Motion Studio and `acestudio-cli retarget` read glTF 2.0 animations (`.glb` and `.gltf`), e.g.
  Mixamo characters exported from Blender. The first skin is the skeleton; translation, rotation and
  scale channels (linear, step and cubic-spline) are sampled at 30 fps, and the transforms above
  the skeleton (an Armature's scale and turn) are kept, so the 3D poses match the file. A file with
  several animations asks which one (`--animation <index|name>` in the CLI). Files are treated as
  untrusted: size and count limits, bounds checks on every accessor, no URL or out-of-folder
  buffers, and files that require extensions are refused with a clear message.
- Development: the AceStudio agent organization for Claude Code (`.claude/`, `CLAUDE.md`,
  `docs/agents/`): 28 specialist agents, 8 skills, a secret-blocking write hook.

- Settings › Privacy: **Disable all network access** (model downloads and runtime setup refused in
  the app and the CLI; the AI worker refuses every non-local connection and name lookup, proxies
  off), a plain list of every connection AceStudio can make, and where settings, models, AI job
  files and logs are kept, each with an Open button.
- Fish swim like fish: the body bends sideways as a wave travels to the tail,
  seen from the side as foreshortening (whole columns crowd together, nothing
  is resampled) with a small up-and-down wave for the slightly-from-above game
  camera; the tail fin trails a tenth of a beat. Four styles: eel
  (anguilliform, whole body), most fish (subcarangiform, rear half),
  deep-bodied fish (carangiform, rear third), tuna and sharks (thunniform,
  stiff body, fast tail). The style comes from the build or the name
  (`eel`, `tuna`, `piranha` ...); water creatures are told by name too, since
  fins often read as feet. Animate dialog: Swimming; CLI: `--swim`.
- **Performance and resources.**
  - Resource profiles (Eco, Balanced, Performance) in Settings › Generation, with collapsible
    advanced limits: CPU threads, priority, GPU busy share, idle release, background-removal
    model kept on the GPU, holding AI jobs while you draw.
  - Pause All AI Jobs and a compact monitor in the status bar: active model, job and its
    running time, CPU, GPU, VRAM and RAM.
  - Speed optimisations (on by default, can be turned off): small pixel sprites are generated at
    512 px where the pixel-art LoRA was trained, and switching styles no longer reloads klein.
  - Every AI job reports its time, CPU time, peak memory and VRAM, and per-stage timings.
  - AI Studio › Benchmark…: fixed cases and seeds, original versus optimised pipeline,
    with a JSON and Markdown report and every image and animation.
  - Measured on an RTX 4070 Laptop (8 GB): a pixel sprite after the first in 9–11 s instead of
    26–31 s, a four-item asset pack in 40 s instead of 113 s, at the same quality score.
- **Animation.**
  - Procedural effects without AI: fire, water, plant sway, flags, smoke and magic pulse, in
    the sprite's own colours, looping seamlessly. In Animate Sprite (Method), the CLI
    (`effect`) and MCP (`sprite_effect`).
  - Animate Sprite suggests a method from the sprite's name and pixels; you can pick another.
    Preview speed control.
  - Walk and run keep the standing foot planted and swing the arms. Front views with touching
    legs walk instead of rocking.
  - Automatic checks for single-frame flicker and floating feet.
- **Swimmers.** Animate Sprite detects footless, wider-than-tall subjects (fish) and which way
  they face. Their idle, swim and dash bend the body with a wave from head to tail; idle and
  swim have 12 frames.
- **Character Pack can turn by rotation** (fish, birds, ships). The side view is pointed nose
  up, down and diagonally with a palette-safe RotSprite rotation, so no AI views are needed.
  The dialog also asks which way the image faces, and has a Swimming action set.
- **Ten workspaces** on a left rail: Home, AI Studio, Characters, Animation, World, Library,
  Pixel Editor, Export, Connect and Settings.
  - Charcoal dark theme with a light theme, and electric blue (#0A6CF5) sampled from the logo.
  - Motion that honours Reduced motion and the Windows animation setting.
  - The unmodified logo on the app, .ico, installer, shortcuts, splash, About and Home.
- **AI Studio, a single generator** for 20 asset types, 6 styles and 5 perspectives.
  - Quality presets, palettes, transparency and up to four reference images, each with a
    role: character, style, palette, environment, creature, equipment, animation or
    composition.
  - Every result is checked automatically.
  - Backends: FLUX.2 [klein] 4B (Apache-2.0, FP8 + offload for 8 GB GPUs) and SDXL with
    Pixel Art XL.
- **Game styles.** Profiles are measured from reference images without AI: palette, pixel
  scale, outline, shading depth, light direction, saturation, value and detail.
  - Lock Game Style at three strengths.
  - Every result is scored against the locked style.
- **Animate Sprite**, without AI. One still sprite becomes 23 actions (idle, walk, run,
  sprint, jump, fall, land, three attacks, dodge, roll, dash, block, hurt, death, cast, swim,
  fly, wing flap, climb, sit, sleep) plus custom motion.
  - The motion fits the subject: two legs, four legs, blob or object.
  - Frames use only the sprite's colours.
  - Each clip is checked for size drift, jumps and loop seams.
  - Also available as `acestudio-cli animate` and the `sprite_animate` MCP tool.
- **Character Pack.** From one generated side view, the other views are generated (front,
  back, diagonals; left views mirrored) and every view is animated, for 2, 4 or 8 directions.
- **Bestiary sheets.** Grids from 3×3 to 7×7, or custom, generated as one sheet and cut into
  creatures, or one creature per generation. Both report time per creature. An idle can be
  added to each creature.
- **Asset packs.** Dungeon, Forest, Sci-fi and Town templates, an item family in five tiers,
  or your own list. Optionally saved to a folder with a manifest.
- **Pet to Pixel:** a photo becomes a sprite.
- **World Builder map canvas.**
  - Tile layers, props, collision, lights with a lighting preview, and parallax backgrounds
    with a camera preview.
  - Saved as `.acemap`; exported to Tiled `.tmx` with a collision object layer and a preview
    PNG.
  - Command line: `acestudio-cli map info|render|export`.
- **`acestudio-cli connect`** registers acestudio-mcp with Claude Code, Claude Desktop, Codex,
  Cursor, OpenCode or VS Code.
  - It merges into the client's own configuration file and keeps a backup.
  - Connect › AI Assistants › Add for Me does the same.
- **MCP tools:** `sprite_animate`, `sheet_cut`, `map_info` and `map_export`, for 22 in all.
- **Phaser and GameMaker** sprite-sheet exports. Phaser was checked in Phaser 3.90.0 and
  4.2.1 (headless Chromium).
- **`acestudio-cli slice --cells CxR`** cuts AI-generated sheets whose spacing is uneven.

### Changed
- **Animate Sprite uses a part rig** (ADR-ANIM-001) for flap, fly, swim, dash, walk, run and
  sprint. The sprite is cut into parts, which move and turn without blur or new colours and keep
  the pixels other parts hid:
  - wings, body and head end;
  - body columns, tail fin and fins;
  - thigh, shin and foot per leg.

  The far wing is drawn behind the body and trails the near one, and the head is never covered. A
  fish keeps its length while it bends. A planted foot stays on its row and moves back at one
  speed, and the knee comes from two-bone IK. Sprites the rig cannot read fall back to the
  previous renderers. The flap no longer has its own area limit in the clip checks. A side-on
  biped's shoulders and pelvis shift against each other, and a dragon's tail waves with its tip
  trailing. The clip checks also report frames that mirror the one before and parts that pop
  through each other.
- **Personal use — no licence key, trial or activation.** Saving, exporting and every write
  command work from the first start, with no time limit. Removed: Help › Licence…, the
  status-bar licence button, `acestudio-cli licence`, the `acestudio-licence` key tool, the
  Monocypher dependency and the installer's EULA page. Exit code 7 is no longer used and stays
  unassigned. A `licence.key` or `trial.json` left by 0.9.0 is ignored, not deleted. Model
  licences are unchanged: each model is still downloaded only after its licence is accepted.

### Fixed
- Sprite sheets exported for Phaser named their frames "name 0", which Phaser's
  `createFromAseprite` cannot find, so no animation got frames. They are now named "0",
  "1", …. Found by running Phaser.

## [0.9.0] — 2026-11-01 — Phase 8: commercial polish (unreleased)

### Added
- **Licensing.** Offline licence keys signed with Ed25519 (Monocypher 4.0.3), and a 14-day
  trial with everything enabled.
  - After the trial, projects still open and render, and autosave and recovery keep working;
    saving and exporting need a key. This applies to the app, the CLI (exit code 7), Lua and
    MCP.
  - **Help › Licence…** and a status-bar button. The dialog says when a build uses the public
    development key.
  - `acestudio-licence` (not shipped) makes key pairs and issues keys.
- **Windows installer** (Inno Setup).
  - Installs per user, without an administrator prompt, and opens `.acestudio` files with
    AceStudio.
  - Ships the licence texts, the user guide, the privacy policy and an EULA (a draft for
    legal review).
  - **Bundled Python 3.12.10** (checked against python.org's SHA-256) with pip, so the AI
    features no longer need a separate Python install.
  - CI installs it silently, runs the CLI and AI setup from the install folder, uninstalls
    it, and checks that user data is kept.
- **Accessibility.**
  - Every control has a screen-reader name and can be reached with Tab. `AceStudio --ui-audit`
    checks this on every window that the 136 menu commands open: 689 controls, 0 unnamed.
  - **View › Theme › High Contrast**, which also follows Windows' high-contrast mode, and
    **View › Text Size** (100–200%).
- **Help › User Guide** and **Help › Privacy** (`docs/user-guide.md`, `PRIVACY.md`).
- **Regression suite.**
  - Projects saved by 0.1.0, 0.5.0 and 0.8.1, each built from its own commit, must open and
    render pixel-identically.
  - Golden renders cover every blend mode, the adjustments, masks, clipping, onion skin and
    the packed sprite sheet with its JSON.
  - Benchmarks cover project save and load, PNG, GIF, APNG and WebP, sprite sheets and the
    autosave snapshot, and CI fails when one exceeds its performance budget.
- **Fuzzing**: libFuzzer targets with ASan and UBSan for every untrusted input (projects, PNG,
  GIF, APNG, WebP, palettes, licence keys, Lua, MCP).
- **SECURITY.md**: threat model, findings and residual risks.

### Changed
- **Faster.**
  - Blend loops are specialised per mode: full composites take about 35% less time, with
    output bit-identical on 36 million random samples.
  - Project cels are compressed and decompressed on all cores, and moved rather than copied
    on load. A 160-cel 1024² project loads 3× faster, even on 2 cores.
  - **Image pixels are copy-on-write**, so copies of documents (undo, scripts, autosave) cost
    nothing until something changes. Strokes on large layers are 2× faster.
- **Autosave runs in the background**: the editor no longer pauses while a large document is
  written to its recovery file. On the 2-vCPU VM that pause was 1.1–1.3 s for a 160-cel 1024²
  project; the UI thread now spends 0.01 ms.
- **GIF import uses AceStudio's own decoder**, which matches Pillow pixel for pixel. stb_image
  is built for PNG only.
- **AI worker**: the Hugging Face libraries run offline with telemetry off; models are local.
- **AI setup keeps a working environment** that was made from another supported Python,
  instead of rebuilding it and losing installed packages.

### Fixed
- **Security.**
  - MCP: malformed parameters, or a bad `Content-Length`, ended the server.
  - The HTTP bearer token is now compared in constant time.
  - GIF, WebP and APNG imports could ask for gigabytes; they are now limited to 1 GB of
    decoded pixels.
  - stb_image's GIF loader had a heap use-after-free; it is no longer used.
  - A GIF frame larger than its screen reserved 4 GB.
- **Keyboard Shortcuts dialog crashed** after the menus were rebuilt, for example after
  changing the theme. The UI audit found it.
- **Windows**: `NOMINMAX` for the code that includes `windows.h`.

## [0.8.1] — 2026-11-01 — Phase 7 pass: limits removed (unreleased)

### Added
- **MCP, full protocol surface.** Conformance 0.2.0-alpha.12 passes every scenario
  (228/228; 2026-07-28 150/150, 2025-11-25 80/80, 2025-06-18 56/56), with no baseline.
  - Multi round-trip input (2026-07-28): `input_required` with `inputRequests` and an
    HMAC-signed `requestState` bound to the request; retries carry `inputResponses`.
  - Server-to-client requests in the legacy era: elicitation, sampling and roots, over stdio
    and over HTTP (SSE, with the client's answer POSTed back).
  - Writing tools ask before replacing a file (elicitation), in both eras.
  - Resources (`acestudio://docs/lua-api`, the app's open document and its frame PNG),
    resource templates for project files and frames, prompts (`autotile_terrain`,
    `export_for_engine`, `lua_script`) and completions.
  - `subscriptions/listen` (2026-07-28) and resource subscriptions (legacy). The app pushes
    a change notification when its document changes, also when another program edits it.
  - The tasks extension (`io.modelcontextprotocol/tasks`). AI generation, `tileset_generate`
    and `export_animation` run as tasks for clients that support them: `tasks/get` polls them,
    `tasks/update` answers their questions (partial answers allowed), and `tasks/cancel`
    stops them. Progress shows as the task's status message.
  - New `app_documents` tool. `app_document` and `app_run_lua` take any open tab, not only
    the current one. A failed script's output comes back with the error.
  - HTTP: `--token` bearer authentication (or `ACESTUDIO_MCP_TOKEN`), chunked request bodies,
    `x-mcp-header` parameter headers, and `Mcp-Name` checks for `tasks/*`.
- **Lua:**
  - The memory limit now covers images and documents, not only the Lua heap. A huge
    image is refused before it is allocated, and unreachable images are collected first.
  - `require` loads `.lua` modules from the allowed folders, in the same sandbox, with
    caching and cycle detection.
  - New document API: `set_layer` (name, visibility, lock, opacity, blend), `remove_layer`,
    `remove_frame`, `palette` and `set_palette`. `layers()` also reports `locked` and `blend`.
  - **Scripts › Run Script** is no longer modal; you can keep working while a script runs. A
    result is not applied if the document was edited or closed meanwhile.
  - `acestudio-cli run --json` keeps a failed script's output.
- **Engines:**
  - Unity Rule Tiles (`.asset`, 2D Tilemap Extras) for Blob47 and Cardinal16 levels, and a
    plain Tile for the base.
  - Multi-page atlases write `<stem>_N.png` pages with a Unity `.meta` each, from the app and
    the CLI.
  - Tiled `.tsx` with tile animations for untrimmed grid sprite sheets.

- **MCP tasks outlive the server.** Each task is also kept in `<user data>/mcp-tasks`
  (`--task-dir`, or `--no-task-files` for memory only):
  - A restarted server, or a second acestudio-mcp sharing the folder, still answers `tasks/get`
    with the status and result. A task whose server stopped mid-way reads as failed, with a
    message, instead of being unknown.
  - Another acestudio-mcp can answer (`tasks/update`) or cancel a task; the server running it
    picks the request up within a second.
  - When a stdio client goes away, the server finishes its running tasks (up to their TTL)
    before it exits, so the results are kept.
  - Expired task files are removed.
- **Task status notifications.** A `subscriptions/listen` stream that asks for `tasks` gets
  `notifications/tasks` (the DetailedTask) on every status change.
- **Unity tiles without packages, for every scheme.** Exports now include AceStudio's own
  scripts (`AceStudioAutoTile.cs`, `AceStudioWangSet.cs`, `AceStudioDualGrid.cs`, one copy per
  project):
  - Blob47 and Cardinal16 levels get an AceStudioAutoTile `.asset`.
  - Wang16 levels get an AceStudioWangSet `.asset` (16 corner tiles plus terrain and ground
    tiles to paint with) for the AceStudioDualGrid component. That component draws the dual grid
    as AceStudio does and updates as you paint.
  - Rule Tiles for 2D Tilemap Extras are now an option: `unity-rule-tiles`, or **+ Rule Tiles**
    in the Tileset dialog.

### Testing
- Unity 6000.6.7f1 (test PC) paints the fixture map with every kind of tile, and all 1780
  cells match AceStudio's placement: AceStudio autotiles and Rule Tiles for Blob47 and
  Cardinal16, and the Wang16 dual grid, both as painted and after a rebuild. No console
  warnings.
- Claude Code 2.1.316 loads the printed setup and reports the server as connected. Codex
  0.166.0 reads the printed `config.toml` (`codex mcp list/get`); starting a Codex session
  needs a sign-in, which was not done.

## [0.8.0] — 2026-11-01 — Phase 7: developer integrations (unreleased)

### Added
- **Engine export (Godot 4, Unity, Tiled)** from one shared writer
  (`core/AssetFiles`) used by the app, the CLI, Lua and MCP:
  - Godot: SpriteFrames `.tres` (one animation per tag), TileSet `.tres`
    with terrain sets and peering bits for every scheme, and StyleBoxTexture
    `.tres` per stretchable UI element.
  - Unity: TextureImporter `.meta` files with sprites, 9-slice borders,
    pivots and stable GUIDs, plus AnimationClip `.anim` files per tag.
  - Tiled: `.tsx` tilesets with Wang sets.
  - Nothing is overwritten without permission.
- **App:** Godot / Unity / Tiled checkboxes in the sprite-sheet Export,
  Tileset, UI Kit and Atlas dialogs. Existing files are listed and confirmed
  once, and exporter notes (limits) are shown.
- **CLI:**
  - New commands: `tileset`, `seams` (exit 3 on seams), `tileset-template`,
    `atlas`, `slice` and `uikit`.
  - `export --engines` and `ai generate --tileable`.
  - `run` for Lua scripts (exit 6 when a script fails).
- **Lua 5.4.9 scripting** (sol2 3.3.0), sandboxed:
  - No `io`, `package` or `debug`; text-only `load`; only `os.time`, `os.clock`
    and `os.date`.
  - Memory and time limits, and cancel. `pcall` cannot swallow these stops.
  - Files only inside the allowed folders.
  - The `ace` API covers images, documents (layers, cels, frames, tags,
    export) and every asset tool. See `docs/lua-api.md`.
  - **Scripts menu:** run a script on the open document as one undo step (rolled
    back if it fails); a scripts folder with an example; output console with Cancel.
- **acestudio-mcp**, a dual-era MCP server:
  - Protocol 2026-07-28: `server/discover`, the per-request `_meta` envelope,
    `UnsupportedProtocolVersion` (-32022) with the supported list,
    `resultType` and `serverInfo` stamps, `ttlMs` / `cacheScope`, and a
    deterministic `tools/list`.
  - Legacy versions: 2025-11-25, 2025-06-18, 2025-03-26 and 2024-11-05 through
    `initialize`, with `ping` and `logging/setLevel`.
  - Transports: stdio, and Streamable HTTP on loopback. HTTP checks Host and
    Origin (DNS rebinding), validates the 2026 headers (-32020), keeps
    sessions for legacy clients, streams tool calls as SSE with progress and
    log notifications, and cancels when the client disconnects.
  - 17 tools:
    - Projects: `document_new`, `document_info`, `render_frame` (returns a PNG)
      and `export_animation`.
    - Asset tools: `tileset_generate`, `tileset_check_seams`, `atlas_pack`,
      `sprites_slice` and `uikit_generate`.
    - Lua: `run_lua`.
    - Local AI: `ai_status`, `ai_generate_image`, `ai_remove_background` and
      `ai_upscale`.
    - The running app: `app_document`, `app_run_lua` and `app_open_file`.
  - File access is limited to the `--root` folders.
- **Live app bridge:** a per-user local socket (a named pipe on Windows).
  Scripts run on a copy and are applied as one undo step; they are refused
  if the user edited the document meanwhile. Turn it off with **Scripts ›
  Allow AI Assistants**.
- **Client setups:** **Scripts › Set Up AI Assistants** and `acestudio-mcp
  --print-config` give ready-to-paste setups for Claude Code, Cursor, VS Code
  and Codex, checked against each client's current docs.

### Testing
- Godot: Godot 4.6.2 loads every exported resource and paints the fixture
  map with its own terrain tools; every cell matches AceStudio for Blob47 and
  Cardinal16 (`tests/engine`).
- MCP:
  - Conformance suite 0.1.16: every scenario passes except features the server
    does not offer, which are listed with reasons in
    `tests/mcp/conformance-baseline.yml`.
  - The official Python SDK 2.3.0 (auto, 2026-07-28 and legacy modes) and
    TypeScript SDK 1.32.2 pass over stdio and HTTP.
  - Windows CI runs all of these against the packaged build, plus the app
    bridge over a real named pipe.

## [0.7.0] — 2026-10-31 — Phase 6: environment and asset tools (unreleased)

### Added
- **Assets menu** (replaces the disabled Tilesets menu).
- **Tileset Generator:** two textures (from the document, a file, or SDXL with tileable
  generation) become a complete autotile set: 8-neighbour blob (47), Wang corners / dual grid
  (16) or 4-neighbour (16). Roundness, edge noise, outline and seed controls; live preview map,
  tileset view and seam check; export PNG + base PNG + JSON.
- **Terrain Sandbox:** paint terrain with the generated set and see the autotiled map live;
  export the map image.
- **New Tileset Template** and **Check Tileset Seams** for hand-drawn sets.
- **Parallax Background:** layers with scroll factors, animated preview, seam/gap checks, Make
  Seamless, Clear Sky, SDXL layers with horizontal wrap, PNG + JSON export.
- **UI Kit Generator:** 19 themed elements with 9-slice metadata, a stretch test, colours from
  the document palette, atlas + JSON export.
- **Smart Slicer:** sprites by connected regions or grid; JSON, PNGs or a new animation.
- **Pack Sprite Atlas:** deterministic MaxRects packing of files or document frames with trim,
  duplicate merging, extrusion, power-of-two and multiple pages; TexturePacker-style JSON.
- **Worker:** `tileable` parameter (`none`/`x`/`xy`) for SDXL generation using circular padding
  in the UNet and VAE.

### Added — Phase 6 review pass
- **Terrain levels:** a base and up to three terrains (e.g. dirt, grass, rock, snow) drawn as
  layers; upper levels are sets with a transparent base. The sandbox paints levels; export writes
  one set per level and a `_terrain.json` describing the draw order.
- **Texture size up to 4×4 tiles:** each tile gets one variant per position in the texture
  (cell `x mod n, y mod n`), so large textures keep their detail without seams.
- **Atlas rotation** (optional): sprites turned 90° clockwise where that packs tighter, with
  `"rotated": true` in the JSON.
- **Slicer:** click the picture to pick the background colour; **Remove Background (AI)** for
  sprites on busy backgrounds; a frame around the sheet no longer swallows every sprite.
- **Parallax:** Clear Sky modes (flat colour, follow gradient, every matching pixel), BiRefNet
  background removal, and Undo for layer edits.

### Added — second review pass
- **Clear Sky › Sky against ground** (the new default): the top row seeds the sky and the bottom
  row the ground, and each pixel joins the side it reaches across the smallest colour step. It
  handles banded, palette-reduced skies with no tolerance and wraps for repeating layers.
- **AI cut-out refinement** (slicer and parallax): hard pixel-art edges in the original colours,
  dropped parts that differ from the local background come back, background gaps the mask
  filled in (between legs) open again.
- **Parallax AI cut-out on a wrapped copy**, so a repeating layer still repeats afterwards.
- **Sandbox Margins:** neighbouring cells never differ by more than one level, so grass painted
  on water gets a ring of sand; the sample and Random maps follow the same rule.
- Clear Sky says how much it cleared and suggests the AI cut-out when that is little.

### Changed
- The seam check judges each edge pixel by pixel: most of the edge must jump more than the image
  changes beside it, or form a line along it. Outline corners, ragged edges and noisy textures
  no longer count as seams (the earlier check flagged 1 of 1536 pairs on a real SDXL set).
- Previews scale large images down instead of cutting them off.
- Return in a spin or combo box no longer presses a dialog button.

### Verified
- Real SDXL on the RTX 4070 Laptop: seamless grass and dirt textures (72 s cold, 41 s warm),
  a 47-tile set with 0 seams, and two parallax layers (43 s and 42 s).
- Review pass: four 2×2-tile textures (dirt, grass, rock, snow, about 40 s each) as a
  three-level Wang set, 0 seams in 1536 pairs; BiRefNet cut a generated castle layer out in
  9.6 s and found all 4 knights on a noisy gradient sheet in 11.4 s.

## [0.6.0] — 2026-10-31 — Phase 5: advanced AI generation (unreleased)

### Added
- **Characters** (AI Studio › Characters…): reusable profiles with a name, description,
  negative prompt, sprite size, seed, style and reference strength, facing, palette (from the
  document or from the reference images) and up to four reference images. They are stored as
  `.acechar` files in the data folder.
- **Pose skeletons:** an 18-point body skeleton, procedural idle, walk, run and jump cycles,
  and a pose editor. Drag joints, right-click to hide one, pick presets or cycle phases, and
  mirror.
- **Generate Animation** (AI Studio › Generate Animation…) runs generate, evaluate, correct
  and commit:
  - Each frame is one pose-conditioned SDXL job. All frames share the character's seed,
    prompt, palette and reference images, and one fixed framing box.
  - Each frame is scored against frame 1 for ground line, height, palette distance, colour
    mix and silhouette.
  - **Auto-Correct** fixes the ground line, height and off-palette colours. **Regenerate
    Flagged** retries the rest with a new seed.
  - **Commit** adds the frames as a new layer and tag in one undo step. A blank document is
    filled from frame 1, a document with content gets the action appended after its last
    frame, and a size mismatch opens a new document.
- **Pose ControlNet** (xinsir OpenPose SDXL, Apache-2.0, 2.50 GB) and **IP-Adapter Plus**
  reference images (h94, Apache-2.0, with the OpenCLIP ViT-H/14 encoder, 3.38 GB). Both are
  optional downloads in the Models dialog, pinned by SHA-256.

### Added — Phase 5 review pass
- **Pose-aware checks.** Each frame is judged against what its pose asks for: a jump frame
  may leave the ground and a crouch may be shorter. Auto-Correct moves frames to where their
  pose expects them. Before, it pinned jump frames to the floor.
- **Facing check.** It compares where colours sit left and right of the figure, such as a
  cape behind or a sword in front. A frame drawn facing the other way is flagged, and
  Auto-Correct mirrors it back.
- **Identity check.** Every frame, frame 1 included, is compared with the character's
  reference images. A frame 1 that is a different character is flagged for regeneration.
- **Live preview in Generate Animation:** the frame being generated shows its in-progress
  image.
- **Precision option** in Generate Animation: Auto (FP8 weights on GPUs under 10 GB) or Full.
- **One AceStudio per data folder.** Opening a file while AceStudio runs sends it to the open
  window. `--new-instance` starts another one anyway.

### Fixed
- **Colour checks silently off.** With no palette on the character, which is the default,
  the colour checks did nothing. They now use a palette-free perceptual colour profile. On
  real frames, the same character scores ≤ 0.31 and other subjects ≥ 0.41; the thresholds
  are 0.36 and 0.38.
- **Cancelling while a model loads** now waits for the load to finish (up to 3 minutes)
  instead of restarting the worker, so the model stays loaded for the next job.
- **Regenerated frames are cropped with the same framing box** as the rest, even after a
  pose edit.
- **AI panel:** the prompt comes first and the other settings sit under a collapsible
  Options. Scrolling no longer changes the dropdown or spin box under the mouse.
- **Single pixel-art sprites** ask SDXL for one centred object instead of a sheet of items.
- **Crash when cancelling Generate Animation jobs.** Cancelling changed the dialog's job list
  while the dialog was still going through it.
- **Jump animations:**
  - Raised hands and head left the image; cycles are now fitted inside it.
  - Floor lines drawn under an airborne character are removed.
  - Auto-Correct never cuts off part of a figure.
  - Shape checks allow for how much the poses themselves change.
  - Frames with the same pose share one generation.
- **Generate Animation:** frames Auto-Correct cannot fix can be regenerated, and the dialog
  says why they are still flagged.
- **Cancel during a step** stops immediately, without decoding the interrupted image. A cancel
  during a slow full-precision step waits for that step instead of restarting the worker.
- **ControlNet on 8 GB GPUs.** Under model CPU offload, Diffusers keeps the ControlNet on the
  GPU next to the UNet. About 7.5 GB of FP16 weights spilled into shared memory, measured at
  ~30 s per step on the RTX 4070 Laptop. On GPUs under 10 GB, the UNet and ControlNet weights
  are now stored in FP8 and computed in FP16: ~1 s per step, ~48 s per finished frame.
- Cancelling a queued AI job now reaches the UI. Before, the queue and the animation dialog
  kept showing it as queued.
- The queue's progress bar shows the percentage only, with the step text in its tooltip. Long
  messages used to wrap and clip.

## [0.5.1] — 2026-10-31 — Phases 1–4 completed (unreleased)

### Added — known-issue fixes
- **Free Transform** (Edit › Free Transform, Ctrl+T): handles scale about the centre (Shift
  keeps proportions), a knob rotates (Shift: 15° steps), and dragging inside moves. Enter
  applies RotSprite, keeps pixels past the canvas and records one undo step.
- **Linked cels:** frames of a layer can share one cel (timeline context menu › Link / Unlink
  Cels). Painting, transforms, undo, frame moves and deletes, layer duplicate and delete, and
  merge-down all keep them in sync. Schema 3 stores each group's PNG once.
- **Frame selections with gaps** (Ctrl-click): delete, durations and linking work on any
  selection.
- **Levels** and **Curves** adjustment layers, with a curve editor and live preview. Schema 3
  is used only when a file contains them.
- **Mask editing tint:** areas the mask hides are shown in red while editing the mask.
- **Workspaces** (Window › Workspaces): Painting, Animation, AI and Minimal presets, plus
  saved, applied and deleted layouts of your own.
- **Image › Fit Canvas to Content** brings pixels past the canvas into view.
- **Upscale › All frames** upscales a whole animation in one job, keeping durations.
- **Live generation preview** with the optional TAESD-XL decoder (MIT, 10 MB, pinned).
- The CPU memory check for ONNX models fails early with a clear message instead of the
  worker being killed.
- SDXL is fully pinned: SHA-256 for all 18 files.

### Added — Phase 2c editor
- **Tools:** Curve (C; line, then two control points), Polygon (P; click points, close on the
  first point, double-click or Enter), Clone Stamp (S; Alt-click sets an aligned source),
  Move (V; drag the selection, Alt copies, arrow keys nudge, Shift = 10 px).
- **Brushes and inks:** custom brush tips (Edit › Brush Tips: new from selection, import and
  export PNG up to 256 px, optional tip colours); Simple / Blend (src-over) / Shading ink. Shading steps
  each pixel once per stroke along the palette ramp between the primary and secondary colours.
- **Layer masks** (Layer › Layer Mask: add, add from selection, edit with Ctrl+\, disable,
  apply, delete); **clipping masks** (Ctrl+Alt+G); **adjustment layers** (Brightness/Contrast,
  Hue/Saturation, Invert, Posterize, Threshold) with a live preview dialog.
- **Tiled mode** (View › Tiled Mode): painting wraps around the chosen edges, and the canvas
  shows dimmed neighbouring tiles.
- **Adobe .ase palettes:** read RGB, CMYK, LAB and Gray swatches and groups; write RGB.
- Selections are part of the undo history and follow canvas transforms.
- Duplicating a group copies its whole subtree; Merge Down bakes masks, clipping and
  adjustments.
- Project schema 2 (masks, clipping, adjustment layers, tile mode). Files that use none of
  these features are still written as schema 1.

### Added — editor, animation and AI
- **Timeline multi-frame selection** (Shift/Ctrl-click): duplicate, delete, move (Alt+←/→ or
  drag) and set durations for a block of frames, each as one undo step.
- Export dialogs remember their options per export kind, and the last folder for unsaved
  documents.
- Preview dock draws the canvas checkerboard behind transparent pixels.
- Rotate Layer (RotSprite) **Expand to fit** (on by default): corners are no longer clipped.
- Inserting an image larger than the canvas offers **Expand Canvas** or **Keep Canvas Size**.
  Pixels outside the canvas stay on the layer, and the whole insertion is one undo step.
- Generate: Pixel Art XL **strength** (0–200 %) and on/off are remembered. Changing the
  strength does not reload SDXL.
- Generate: **Frame the subject** (on by default) crops to the subject before reducing to the
  canvas, so small subjects keep more detail (plain backgrounds only).
- AI status messages say where a job ran (CUDA / DirectML / CPU) and how long it took.
- Core: `UndoStack::mark/squash` (group commands into one step), `Editor::addImageLayer`,
  `Editor::removeFrames/duplicateFrames/moveFrames`, `renderOnionSkin` with a composite
  provider.

### Changed
- Compositing of large areas runs on several threads (horizontal bands). The output is identical; on
  a 2-vCPU VM, 1024²×20 layers takes 67 ms instead of 115 ms, and the speed-up grows with cores.
- Onion-skin ghosts are cached; painting on the current frame no longer recomposites them.
- The Preview dock no longer composites while hidden behind another tab.
- Windows package: the Visual C++ runtime DLLs ship next to the executables (app-local), so
  the app starts on PCs without the VC++ redistributable. CI fails if a shipped binary
  imports a runtime DLL that is not packaged.
- CI builds Windows against **Qt 6.12.0** (aqtinstall pinned to the commit that supports the
  Qt 6.11+ repository layout).
- Layer actions are compact icon buttons; clicking a slider track jumps to the click point;
  the Log uses the platform fixed-width font. Tools, Palette and Properties docks scroll on
  short screens instead of clipping their controls.

### Fixed
- Painting on a layer whose pixels reached past the canvas dropped those pixels.
- Moving a selection took two undo steps (pixels, then outline).
- The Layers panel's Merge button stayed enabled when nothing could be merged.
- New adjustment types could produce a garbled layer name; a compile-time check now covers it.
- Intermittent crash when a layer row was edited (the Layers panel rebuilt itself inside the
  tree's own signal handler); rebuilds are now deferred.
- Layer transforms dropped pixels that lay outside the canvas.
- Delete in mask-edit mode cleared layer pixels instead of hiding them through the mask.
- AI results were added on the frame that was current when the job finished instead of the
  frame it was started from, and took two undo steps.
- Mask, Merge Down and Adjustment Settings menu items were enabled when they could not apply.
- Tool option drop-downs widened the Tools dock when switching tools.
- MSVC build of the shading ink (C4244 on Windows' 32-bit `long`).

## [0.5.0] — 2026-10-30 — Phase 4 AI infrastructure (unreleased)

### Added
- **AI Studio** dock and menu: Generate (SDXL text-to-image / image-to-image, optional Pixel
  Art XL LoRA, pixel-art mode that downsamples to the canvas and limits to the document
  palette), Remove Background (BiRefNet, optional hard edges), Upscale ×4 (Real-ESRGAN). Results
  arrive as new layers or new documents; existing pixels are never overwritten.
- Job queue with progress, cancel and error details.
- **Set Up AI Runtime**: creates a private Python environment and installs pinned package
  profiles (ONNX for background removal; PyTorch + Diffusers with CUDA or CPU).
- **Models** dialog: licence, size and install state of every catalogued model; downloads
  require accepting the licence, resume after interruption and are verified with SHA-256.
- `acestudio-cli ai status | setup | models | download | remove-bg | upscale | generate`.
- Core: `Subprocess` (Windows job objects, POSIX pipes), `WorkerSupervisor` (handshake,
  queue, cancel, crash restart policy), `ModelCatalog`/`ModelStore`, `userLocalDataDir`,
  `executableDir`.
- Python worker (`ai_worker/`): protocol server, tasks, own RRDBNet implementation for the
  official Real-ESRGAN weights, test suite.

### Added (verified on Windows with an RTX 4070 Laptop GPU)
- NVIDIA driver detection; with R580+ drivers the CUDA profile installs PyTorch 2.14.1+cu130 and
  swaps ONNX Runtime to onnxruntime-gpu 1.31.1, so BiRefNet runs on CUDA (2.6 s warm vs ~16 s
  on the CPU). Older drivers keep PyTorch cu126.
- ONNX sessions are cached in the worker; each ONNX job logs its provider and session/run
  times; every job's wall time is logged when it finishes.
- SDXL Base 1.0 and Pixel Art XL files pinned to Hugging Face commits with verified sizes and
  SHA-256 for the weights.

### Fixed
- "Pixel art for this canvas" was unticked whenever a session started without a document.
- Tab in the prompt box typed a tab character instead of moving to the next field.
- Windows: the AI worker's device check ("checking GPU…") could hang indefinitely. Any query
  of the protocol stdin handle from another thread (library imports on the probe thread)
  waits behind the main thread's blocking read. The worker now reads the protocol from a
  private descriptor and points fd 0 at the null device.
- The CUDA runtime profile silently installed the CPU-only PyTorch from PyPI (no torch
  2.15.0 build exists on the cu128 index). Pinned to `torch==2.14.1+cu126` (the local label
  forces the CUDA build or a clear failure), and the install now checks that the imported
  torch reports a CUDA version.
- Log panel follows new lines even when it was hidden behind another tab when they arrived.
- AI Studio: the Generate / Remove Background / Upscale buttons sit below the tab pages instead
  of inside their scroll areas, so they stay visible on short screens.
- Windows: AI runtime installs hung with no output. pip inherited the worker's protocol stdin,
  which the worker's main thread is blocked reading, and stalled at startup. pip now gets an
  empty stdin.
- ONNX models (BiRefNet, ONNX upscalers) fall back when the GPU provider fails at run time:
  fewer graph fusions first, then the CPU; the working choice is remembered for the worker's
  lifetime and logged as a warning. DirectML sessions now use the settings its documentation
  requires (no memory pattern, sequential execution).
- 32-bit Python is detected: Set Up skips it in favour of a 64-bit interpreter and, if it is the
  only one, says the 64-bit build is needed instead of starting an install that cannot succeed.
- Log lines below warning level could stay in the buffer indefinitely; the log now flushes on
  warnings and at least once a second.

## [0.4.0] — 2026-10-29 — Phase 3 animation (unreleased)

### Added
- Timeline: drag frames to reorder (or Alt+← / Alt+→, or the right-click menu); set the
  duration of one frame or all frames; tag ranges tinted in their colour; Tags… button.
- Animation › Tags (Ctrl+Alt+T): add, edit and remove tags (name, range, colour, direction,
  repeat). All tag edits are undoable.
- Playback follows the tag under the playhead: forward, reverse, ping-pong, finite repeats.
- Onion skin (F3) with configurable frames before/after, opacity, red/blue tint and wrap
  (Animation › Onion Skin Settings…), remembered across sessions.
- Preview dock: loops the tag at the playhead, all frames or a chosen tag at 1–32× zoom while
  you keep editing.
- File › Export Animation: Sprite Sheet (layouts, padding, spacing, trim, merge duplicates,
  power-of-two, scale, Aseprite JSON hash/array), Animated GIF, Animated PNG, Animated WebP,
  PNG Sequence. Asks before replacing any existing file.
- CLI `export` command for every format (`--format sheet|gif|apng|webp|png`).
- Core: `AnimationPlayer`, `renderOnionSkin`, `buildSpriteSheet`, `spriteSheetJson`, GIF
  encoder (own LZW) and decoder, APNG encoder/decoder, WebP via libwebp 1.6.0,
  `writeSpriteSheet`, `writeAnimation`, `exportPngSequence`.

## [0.3.0] — 2026-10-29 — Phase 2b (unreleased)

### Added
- Image menu: canvas size with anchor, crop to selection, flip/rotate canvas; flip, rotate 90°,
  RotSprite rotation (any angle) and nearest-neighbour scale for the current layer, honouring
  the selection and optionally all frames; outline generation.
- Tools: lasso select (Q), magic wand (W), gradient (D) — linear/radial, ordered-dither or
  smooth; brush dither density.
- Selections are now arbitrary masks with add/subtract/intersect (Shift/Alt/Shift+Alt) and
  Invert Selection (Ctrl+Shift+I); outline drawn along pixel edges.
- Palette Load/Save (.gpl, .pal, .hex, .txt) and "From Image" (median cut).
- Colour mode conversion: RGBA, indexed (nearest or ordered dither), grayscale.
- Edit › Keyboard Shortcuts: every menu action can be rebound; conflicts are refused;
  overrides persist in settings. Startup logs any clashing shortcuts.

### Fixed
- Shift+letter shortcuts could trigger the plain-letter tool (Shift+G opened the paint bucket);
  gradient moved to D and layer flips to Ctrl+Alt+H / Ctrl+Alt+V.
- Windows: files open in another program could not be read (found by the first Windows CI run).

## [0.2.0] — 2026-10-29 — Phase 2a core editor (unreleased)

### Added
- Undo/redo for every edit (`UndoStack`, `Editor`): exact round-trip, slider-drag merging,
  500-step / 512 MiB limits, clean-state tracking for the modified indicator.
- Drawing (`Raster`, `Paint`): pencil with pixel-perfect mode, eraser, line, rectangle and
  ellipse (outline/filled, Shift = square/circle), paint bucket (contiguous/global, tolerance),
  eyedropper (Alt for temporary), rectangle selection, brush size/shape, mirror painting,
  alpha lock, indexed/grayscale colour constraints. Each stroke is one undo step storing only
  the changed rectangle.
- Layer editing: add, group, rename, reorder, duplicate, merge down, delete, visibility,
  opacity, blend mode, lock, transparency lock.
- Frame editing: insert, duplicate, delete, duration.
- Palette editing and colour picking (left = primary, right = secondary).
- PNG import (new project or new layer) and current-frame PNG export.
- Autosave to recovery files and crash-recovery prompt on next launch.
- Tools dock, Edit/Layer/Tools menus, single-key tool shortcuts, `X` swap colours, `[`/`]` brush size.
- `acestudio_bench` micro-benchmarks.

### Changed
- Groups now composite in isolation (W3C group semantics) instead of multiplying opacity.
- Integer fast path for normal blending; canvas recomposites only the dirty region while painting.

### Fixed
- Welcome page version text was nearly invisible in the dark theme.

## [0.1.0] — 2026-10-29 — Phase 1 foundation (unreleased)

### Added
- `acestudio_core` (Qt-free): RGBA8 images, W3C blend modes, palettes (≤256), document model
  with layers, groups, frames, cels, animation tags and extension metadata; flattening.
- `.acestudio` project format v1: ZIP + JSON + PNG cels, CRC verification, size limits,
  schema versioning, verify-before-write, atomic save with `.bak` backup.
- Atomic file writes with flush-to-disk on Windows and POSIX.
- Typed, versioned settings with corrupt-file quarantine and newer-schema protection.
- Rotating, thread-safe logger with live listener.
- `acestudio-cli`: `version`, `new`, `info`, `validate`, `render`; `--json` output; documented
  exit codes; never overwrites without `--force`.
- Qt 6 desktop shell: welcome page, multi-document tabs, dockable Layers/Properties/Palette/
  Timeline/Log panels, dark/light themes, pixel-exact canvas with integer zoom, grid,
  cursor-anchored zoom and panning, frame playback honouring per-frame durations, recent
  projects, persisted layout, drag-and-drop open, unsaved-changes prompts.
- Build: CMake ≥ 3.25, pinned dependencies, strict warnings, CMake presets, Qt license guard.
- Tests: 39 Catch2 unit tests + 1 CLI end-to-end test.
- CI workflow for Linux (core) and Windows (MSVC + Qt 6.12).
- Docs: architecture/ADRs, project format spec, research notes, license audit, roadmap.
