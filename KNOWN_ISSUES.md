# Known Issues and Limitations

Current as of 0.10.0. Everything that could be fixed in code for Phases 1–8 has been fixed and
tested; what remains below needs hardware we have not had, is a limit of a third-party
component or file format, or is a deliberate design choice. Nothing is listed as done that has
not been run.

## Front-view walks of detailed small characters barely step (found 2026-11-29)

`animate --action walk` on a 68 px front-facing character (a real game hero) shifts the feet by a
pixel or two and bobs the body; it does not read as walking. The side view of the same character
steps properly. Since 2026-11-30 the animation check reports it ("The legs barely move"), so it is
no longer passed silently, but the walk itself is not improved. What worked for that character was
redrawing each frame with FLUX.2 klein from reference frames (now possible from the command line
with `ai generate --reference`) and generating the in-betweens from neighbouring pairs. Since
2026-12-11 `acestudio-cli frames` turns those pictures into an aligned strip.

## Generated pictures to a strip (`frames`, `cutout`; added 2026-12-11)

- Measured on 198 pictures with black and grey backgrounds (one game project, one hero), and on
  seven with white and magenta backgrounds (one knight, generated on the test PC on 20 December).
  The model's "magenta" came out as a dark pink (#C7047E).
- A gap and a drawn part of the background's colour look the same. Patches of that colour inside
  the subject are left in and reported; `--key` cuts them out. On black, `--key` would also cut
  out a black shirt.
- Narrow gaps stay. The background is followed only through openings wider than 4 px, so that a
  hairline gap in an outline does not empty what lies behind it (on one real frame a narrower
  limit would have emptied 8,101 px of drawn lines). A real gap under 5 px wide therefore stays
  as a sliver of the background's colour, in `frames`, `cutout` and, since 2026-12-11, in sheets
  cut with `slice --cells`. `--key` cuts them where the background is a key colour.
- A blended rim wider than 2 px leaves traces at full size (seen on a well's roof); `--edge 3` or
  more takes them. On dark backgrounds the rim is left on purpose: it is dark and reads as
  outline, and real outlines are as close to the background as a rim is.
- A drawn shadow is found and reported, and removed only with `--shadow`, because a grey rock
  without an outline on a grey background fits the same description (one such mistake and one
  scene among 17 pictures flagged). On dark backgrounds shadows are not looked for.
- A background with a gradient or a vignette is refused or cut badly: use `ai remove-bg`.
- The hero's walk south and walk north limp: of their eight pictures, six show the same leg
  forward and one the other (frames half a cycle apart should mirror each other). The check
  reports it since 20 December ("The same leg steps in frames half a cycle apart (3 pairs)");
  until then the strips passed, because a front view was only recognised by legs that touch. The
  pictures were not generated again; `frames --mirror-half` with the first four pictures of each
  makes cycles that pass, and the game's sheet was not rebuilt with them. The hero's run south
  and north have the same fault (three and four pairs of frames) and pass when made from their
  first four pictures, mirrored. Without `--view front` the check does not judge these two runs:
  no frame of them shows two feet apart, and the strip's notes now say that the legs were not
  checked. Side views are not checked for this at all.
- `--mirror-half` mirrors about each frame's anchor, so what the figure has on one side only
  (a sword hand, a parting, a strap) changes sides with every step. It suits front and back
  views; for side views it is meaningless and is not refused. In the dialog it is a box to tick
  (seen on the test PC with `419f8db`: ticked, the knight's four pictures became eight frames
  and the two findings went).
- The head is held steady against the first frame, sideways only and by two pixels at most, and
  only with the head as the anchor: a run (anchored on the figure's middle) is placed as before,
  and in the hero's walk north nothing was moved although its heads differ by up to 21% from the
  first frame's. Measured on the hero's four walks only. `--no-steady` (`steady = false` in Lua)
  turns it off; the dialog and the MCP tool have no switch for it.
- From where a figure is seen is told from its head, on nine strips of two characters (front and
  back 52 to 92% alike left and right, sides 41 to 46%); between 48 and 60% the strip says it
  could not tell. `--view` tells it on the command line, in Lua and in the MCP tool, **Seen from**
  in the dialog (there on the test PC with `419f8db`; choosing from it was not tried).
- The rim rule takes a drawn light outline on a light background for a blended rim and trims it
  (one or two pixels); `--edge 0` keeps it.
- The eight walk and run strips made from the generated hero pictures have five repeated
  pictures (walk east frames 3 and 6, walk north frame 7, run north frames 3 and 8; walk east's
  frame 3 showed only once the head was held steady): an in-between
  picture came out the same as the key pose before or after it. The check reports them; the pictures have to be
  generated again or left out, which was not done. The steps of those strips are also uneven
  (walk south changes 36, 13, 12, 32, 34, 16, 11 and 15% of the figure from frame to frame);
  nothing checks that.
- Every frame stands on the ground row, so a jump loses its height.
- The head is taken as the top 42% of the figure, which suits a chibi hero; a tall figure with
  raised arms would be anchored on its arms (`--anchor centre` avoids that).
- Joining several strips into one document: `frames --project ... --append` on the command line,
  **Add to “name”** in the dialog (tried on the test PC, see below). The dialog has no margin
  setting (it is 1 px), so a project made on the command line with `--margin 0` and a strip added
  in the dialog stand one row apart: the dialog's text names the row the feet stand on. In Lua it
  is done by hand with `doc:add_frame`, `doc:set_cel` and `doc:add_tag`.
- On the test PC (12 December 2026, nightlies `32eb484` and `d3100ff`, through this session's
  control of the PC; its owner has not used the dialog): `frames` on the command line, and in
  **Animation › Frames from Pictures…** adding eight pictures, the preview, Cell, Open as
  Document, Add to “name”, its refusal of a tag that exists, Undo and Redo, and saving. On
  20 December (`816de90`, seven pictures drawn by a script for the purpose): a picture without a
  flat background refused with the reason, Remove, Move Up and Down, the two cut options (the
  notes about enclosed background and a drawn shadow went, and so did the shadow), Colours set
  to 3 (the pictures have three colours, so nothing to see), Export Strip and its question before
  replacing files; the exported strip is, pixel for pixel, the one this machine's command line
  makes from the same pictures and options. On 21 December (`ed1ce81`): the refusal names the
  picture and selects it; with the knight's four generated pictures and Motion set to Walk the
  dialog shows both findings ("The legs barely move", "The same leg steps"), the second only
  after scrolling its four lines (checks are listed first from the next build on); the command
  line there reports the same and passes the walk made with `--mirror-half`. With `419f8db`,
  later that day: the dialog with its new row fits the screen and lists the findings first.
  Not tried there:
  Flip, the repeated-picture message, a walk whose view cannot be told. The MCP tools are
  compiled by CI and not exercised. Pictures went from `ai generate --reference` into `frames`
  on the PC on 20 December (docs/research/frames-to-strip-2026-12.md).
- Dialogs on small screens: the UI audit's limit is calibrated on two dialogs only, and it
  measures the least height, not the height a dialog opens at. The three dialogs that ask for
  more than 690 px (Frames from Pictures, Effect Generator, Tileset Generator) open no larger
  than the screen they open on; the Tileset Generator's part of that is compiled by CI and was
  not looked at. No dialog was looked at on a screen smaller than the test PC's.

## Effect Generator on the test PC (29 November 2026)

- Unsigned nightly installers are sometimes blocked on the test PC: `20136a1` was removed from
  Downloads right after it was downloaded (twice), and running `8e01080` was refused with "access
  is denied". This looks like the PC's security software acting on a new, unsigned file; it was
  not bypassed. `17a4e77`, `0e2a334` and `b5f9e9b` installed normally the same way.
  `8fcc452` (the Dark outline option) was blocked too: the hash matched the release, running it was
  refused with "access is denied" and the file was removed from Downloads. The PC is on `b5f9e9b`,
  `4d916df` (pause, frame slider, backdrop) was blocked the same way. So the Dark outline checkbox and
  the preview's Pause, slider and Backdrop are CI-built but have not been run on the PC.
  `808c32e` was run by hand on the PC and did not replace the installed files. `ec13b1a`
  (2026-11-30: `ai generate --reference`, the "legs barely move" check) downloaded with a matching
  hash and was refused with "access is denied" when run; the file stayed in Downloads. The PC is
  still on `b5f9e9b`, so nothing since then (layered effects, play backwards, klein from the
  command line) has run there. `8b34f24` (the GIF beside every strip, the advice when a walk does
  not step) matched its hash, and when it was run nothing was installed and the file was gone from
  Downloads afterwards. `32eb484` (2026-12-12: everything under "Generated pictures to a strip",
  with the Frames from Pictures dialog) was downloaded into `Downloads\AceStudio-nightly\`, its
  size and SHA-256 matched the release, AceStudio was not running, and running it was refused
  with "access is denied"; the file stayed where it was. Nothing further was tried. Norton 360 is
  the PC's active antivirus (Windows Defender is off). The PC is still on `b5f9e9b`, whose
  command line has no `frames`, so none of that work has run there. Seven of the last ten
  nightlies have been blocked: signing the installer, or an exclusion the owner sets in their
  security software, is what would end this.
  Later that day the owner ran an installer by hand. It was the older file of the same name in
  `Downloads` (`808c32e`, 29 November), not the one in `Downloads\AceStudio-nightly\`. After
  that the `32eb484` installer in that folder started when it was run again, and installed;
  so did `d3100ff` and `816de90`. What changed on the PC is not known.
  `629ddbe` (20 December: the repeated-picture check, the Tileset Generator's opening size) was
  refused the same way: downloaded into `Downloads\AceStudio-nightly\`, size and SHA-256 as the
  release's, AceStudio not running, "access is denied" when run, the file left where it was,
  nothing further tried. Each of the two blocked installers was refused within a minute of its
  download; on 12 December the same file ran two hours later. `ed1ce81`, downloaded and run
  the same way two hours after `629ddbe` was refused, installed; `570773e`, an hour after that,
  was refused (the attempt hung for some minutes first). Three installers in three hours, all
  from this repository's CI and with matching SHA-256: refused, installed, refused. Why is not
  known; nothing was retried. `419f8db`, an hour later, installed. The PC is on `419f8db`.
- Not tried on the PC: the Export "replace?" question, and a sheet that wraps (only through the
  command line there, not through the dialog).

## Needs hardware or machines not yet available (Phase 9 test matrix)
- **Clean Windows install:** the package ships the Visual C++ runtime DLLs next to the
  executables, and CI fails if any shipped binary imports a runtime DLL that is not packaged.
  Starting it on a Windows install that has never had the redistributable has not been tried.
- **Per-monitor DPI:** 150% and 200% scaling were checked (Linux, `QT_SCALE_FACTOR`), and the
  test PC runs the app at its own scaling. Dragging the window between monitors with different
  scaling has not been tried.
- **GPUs other than the test PC's:** everything AI was verified on one RTX 4070 Laptop (8 GB,
  driver 621.01).
  - SDXL at 1024², 30 steps, with model CPU offload: ~34 s warm, 50–56 s cold.
  - Animation frames (SDXL + pose ControlNet, optional IP-Adapter, FP8 weight storage, 28
    steps, background removal included): 46–56 s per frame warm, ~73–84 s for the first.
  - BiRefNet on CUDA: 2.6 s warm.
  - Real-ESRGAN 512→2048: 3.1 s.

  12 GB+ NVIDIA cards (SDXL resident), AMD/Intel GPUs on DirectML, NVIDIA drivers older than
  R580 (PyTorch cu126 path) and the CPU-only PyTorch profile have not been installed on a
  Windows PC. The Models dialog's VRAM figures are estimates and say so.
- **Real-display frame rate** on Windows is not measured, only compositing times (see below).

## Limits of third-party components and formats
- **Motion import:** BVH and glTF/GLB animations are read. FBX (proprietary SDK) is not planned:
  export it to glTF or BVH from Blender. glTF files that require an extension (Draco, mesh
  quantization, ...) and sparse accessors are refused; morph-target weights are ignored. A glTF
  animation is sampled at 30 fps by default. Humanoid motion goes onto two-legged sprites only.
- **Motion Studio** has not been opened on a PC yet (built by CI, opened by the UI audit). It
  retargets on the UI thread: about 50 ms for a 250 px sprite, so very large sprites will lag
  while dragging the camera. A camera far from the drawn view only changes the motion, not the art.
- **In-betweens** (Animation › Generate In-betweens…): the core is tested; the dialog has not been
  opened on a PC yet (built by CI, opened by the UI audit). In-betweens cannot show what neither
  key shows, so big pose changes tear; the area check flags many such frames but not all (a limb
  can move without changing the area). Touching parts of the same colour can swap pixels; keep
  separate parts on separate layers. The work holds a second copy of the document while it runs.
- **Motion onto a saved rig** (`rig motion`, ADR-ANIM-002 section 3.3): tested locally and in CI (core
  and CLI smoke test); Lua (`doc:rig_motion`, tested locally) and MCP (`rig_motion`, which runs the CLI; compiled,
  not called by a test) offer it too; there is no button for it in the app yet. Bones
  turn to point the way the projected skeleton points, so a limb seen end-on (a front-view walk's
  legs) barely moves and holds its last direction. Side-view legs numbered 0 and 1 are taken as
  near and far; if they come out swapped, pair them with `--bones`. A wing rig (`rig auto --as wings`) is keyed
  from the motion's wings (since 2026-11-21): its own wing bones (`preset:wingbeat`), else its
  arms (`preset:flap`); the wings beat about their shoulders and, with own wing bones, are drawn
  shorter as they fold. Tested locally on the dragon fixture, and its baked frames were looked at.
  Each wing falls toward the tail, except one drawn pointing forward more than up, which falls on
  its own side; on the dragon that makes its near wing go the other way from `retarget --body
  flyer`. A wing of 16 px or more now gets a tip bone from its middle that its part bends with, and
  folding creases it there (since 2026-11-21): gently, at most 34 degrees, because a wide wing
  pinches when bent further; the rest of the fold is still drawn as shortening. Looked at once on
  the dragon fixture: the wings stay in one piece and curve a little, it is not a sharp wrist.
  Wing rigs made before have no tip bone and only shorten (auto-rig again). The body part
  also keeps a copy of each wing's root (the wing's pixels below the wing line that rest on the
  body) under the wing, so a wing lifted off the back no longer leaves a hole there (seen on the
  dragon before, gone after; looked at once). A wing turned far forward can still uncover the
  copy, which then shows as a patch of wing colour on the back. The thin end of the body away from the head is cut into a `tail` part on its own
  bone (a long one bends at a `tail tip` bone), and `rig motion` moves it (since 2026-11-21): by the rise and
  fall of the motion's tail (a joint named tail, as `preset:wingbeat` has) when it has one, else
  by a small made-up wave with the beat, as the flight animator's is. A tail that only swings
  sideways in the motion counts as none. The tail turns as one or two stiff pieces where the animator moves it column
  by column. Looked at once on the dragon fixture. A flyer whose head side is not found gets no
  tail. No sweep. Fins and other non-humanoid rigs
  match nothing and are refused. Frames added for the keys are empty until baked.
- **Motion Studio panel** (ADR-ANIM-002): compiled and opened by the CI UI audit only; it has not
  been used on a PC since it became a dock. The panel does not follow the open document by
  itself: press Use Current Sprite after switching sprites or frames. Its controls no longer have
  Alt-key mnemonics (they would clash with the menu bar when docked), like the other panels.
- **Parts that bend across a joint** (`rig skin`, ADR-ANIM-004): a part follows its own bone and one
  child, or (since 2026-11-21) every bone on the way down to a bone further below (a tail, a
  spine; at most 16 joints, saved as rig version 5, which older AceStudio versions refuse to
  open). There is no painted weight map: each split is a straight line through the joint halfway
  between the two bones' directions, so the chain should run along the part and its joints should
  not sit closer together than the part is thick. A chain was tested locally on a striped strip
  on four bones (curled each way and in an S: one piece, no holes) and those were looked at; on
  real art it has only been seen on one fish (the fish57 fixture's body on two spine bones). The
  rig panel's Bends with box lists the bones further down too ("tail 3 (through 3 joints)") and
  keeps the part's blend width when the bone is changed; that panel code is compiled by CI only,
  nobody has clicked it. The bend is a linear blend, so a very sharp
  bend (past about 120 degrees) pinches the inside of the joint. Command line, the MCP
  `rig_edit` tool, Lua (`doc:rig()` / `set_rig` carry it in the rig's `skins`) and the rig panel's
  Bends with box (compiled and audited by CI; no Qt test drives it). Auto-rig makes
  one bent part only, a fish's body along its spine; legs, arms and tails are still cut into a
  separate part for each bone.
- **Sideways head and tail swing on a rig** (`rig motion`, since 2026-11-20): a four-legged rig's
  "head", "neck" and "tail" bones are drawn shorter while the motion points them toward or away
  from the viewer (a pose's new per-bone `stretch`, rig version 4). Tested locally on a drawn
  animal with a wide tail wag, and a baked wag was looked at. It only shortens: nothing shows
  which way the part points (toward or away look the same), no far side of a head is drawn, and
  the part does not pass in front of or behind the body. Changes under 2% are left out, so the
  `quad-walk` preset's head does not change and its tail shortens by 8% at most on the test
  animal. A loop's most side-on moment counts as the drawn length, a one-shot's first frame. IK
  reaches its target with stretched bones (since 2026-11-21; it ignored stretch before): tested
  locally on a two-bone leg with either bone, both, or the bone above stretched. A stretched
  upper bone bends the reach out of round, so the search can settle on a straight leg just short
  of a target a more bent leg reaches; it then starts again with the lower bone turned either way
  and keeps the nearest result (found when the Linux build failed that test). Very near the edge
  of reach the knee can end on the other side from the chain's bend (42 of 13,884 reached targets
  in a local scan). The rig
  panel's **Length** box sets a bone's stretch (since 2026-11-21): that panel code is compiled by
  CI only; no Qt test drives it and it has not been tried by hand.
  `retarget --body quadruped` (no rig) does not do this.
- **Four-legged motion** (`retarget --body quadruped`, ADR-ANIM-002 section 3.5): tested on a
  drawn test dog and the `quad-walk` preset only, not on captured animal motion. The legs, the body's
  height, the back's pitch and the head's and tail's rise and fall follow the motion (since
  2026-11-18); with `retarget`, sideways swings of the head and tail, and a head turning to look, are not shown
  (a side view cannot show them without art drawn for it; `rig motion` shows a sideways swing as
  shortening, see below), and the head and tail bend only up and
  down by moving columns, so a long neck or tail held at a steep angle shears rather than turns. Four, six or eight legs reaching the floor are read (since 2026-11-21; any other count is
  refused, as is a winged skeleton without wing joints): the two furthest back are the hind pair,
  the two furthest forward the front pair, those between are middle pairs. With more than four
  legs drawn (sprite or auto-rig) the drawn legs are paired from the back forward by where they
  stand; on four drawn legs the middle pairs are left out, and a four-legged motion on six drawn
  legs drives them by halves (a note says which). Six legs are tested with the built-in `hex-walk`
  preset on a blocky drawn ant only (looked at too): no captured insect or spider motion. Eight
  legs are tested only with a made-up skeleton (the six-legged one with a pair added) on a blocky
  eight-legged sprite, by a test: not looked at, and not on a rig. A middle leg's knee bends the way the nearer end's does,
  and legs splayed out to the sides (a spider seen from above) are not shown: the view is a side
  view. `--body auto` and Motion Studio treat a six-legged sprite as four-legged; legs cannot be paired by hand yet, and Motion Studio's bone table lists humanoid bones
  only. Sprites must be drawn from the side with their legs apart. `rig motion` takes four-legged
  motion on an auto-rigged four-legged sprite (since 2026-11-18; tested on the test dog): the legs,
  the back's pitch and the body's height become keys. Auto-rig cuts the head and the tail of a
  four-legged side view into parts of their own (since 2026-11-18), and the motion nods the head
  and raises and lowers the tail; a short end is a rigid part turned at one joint, and the joint
  can show a notch when it turns far. A long end (at least 8 px and 2.5 times its mean thickness)
  gets a second bone from its middle on ("neck" then "head", "tail" then "tail tip") and bends
  across that joint (since 2026-11-18): the tail's tip repeats the tail's swing 0.15 of the cycle
  later, the head turns half-way back against the neck. That is one bend, not a curve through
  several joints, and it is tested on a drawn test animal only (rectangles; no generated sprite).
  A long neck with a big head can fail the thickness test and stay rigid. Feet must be at least a twelfth
  of the sprite's smaller side (since 2026-11-20; before, of its width, so a long tail made thin
  legs vanish); legs thinner than that are still not found. The cut follows the
  body's outline (where the belly line ends, and what rises above the back next to it), tested on
  the test dog only; an end smaller than 2% of the body stays on the body. Feet keep their drawn
  angle to the ground. Legs are paired by position (behind or ahead of the middle of the legs, then the first
  numbered as the near one); `--legs "0=hind-near,..."` pairs them by hand, and `--bones` pairs
  are refused for four-legged motion. The facing is read from the head bone auto-rig cut (else
  from the highest body art); `--facing left|right` overrides it. Lua and MCP take `facing` and `legs` too; the app does not.
- **Wings from a 3D motion** (`retarget --body flyer`, ADR-ANIM-002 section 3.7): a humanoid
  motion's arms beat a winged side view's wings (each wing turns about its shoulder as its arm
  rises and falls, the hand end bends with the elbow, the body rises and sinks with the hips).
  Tested on a test dragon with its wings selected and checked by eye on the 128 px golden dragon
  with the built-in `flap` and `wingbeat` presets only; no captured bird or bat motion has been
  tried. A skeleton's own wing bones are read (since 2026-11-21): the two longest chains of joints
  with "wing" in their names drive the wings, whatever else the skeleton has (four legs
  included), and then the drawn wings also fold (drawn shorter) and sweep (lean toward the head or
  tail). Wing bones named otherwise (humerus, radius, finger...) are not found: such a skeleton
  is read by its arms if it has any, else refused, as is a four-legged motion without wing
  joints. Folding only shortens the wing along its drawn length (at most to 55%): the wing does
  not crease at its wrist. Sweep shows only on a wing drawn upright from its shoulder; one drawn
  out to the side (the golden dragon's) does not lean, and a note says so. Without a joint named
  head, which way the skeleton faces is a guess (a note says so) and the sweep may be the wrong
  way round. Twist is not read. The wings are found as in Animate's flap (the part above
  the wing line, 45% of the height unless `--wing-line` or Lua's `wing_line` says otherwise); when
  the head reaches above that line it turns with the wing, so lower the line. Motion Studio takes a
  wing line and, when the wings were selected in the document before Use Current Sprite, uses the
  selection as the wings (compiled by CI; no Qt test drives it); the command line, Lua and MCP take
  a wing line only. `--body auto` (and Motion Studio's Automatic) picks wings only when the motion's skeleton has two chains of joints named wing (since 2026-11-21): a humanoid motion such as `flap` still needs `--body flyer`. A skeleton whose wing joints have other names passes for one with arms (no folding or sweep) unless the two joints its wings start at are given (`--wings JointA,JointB`, since 2026-11-21; Lua and MCP `wings`; Motion Studio's two Wing joints boxes, compiled by CI only, nobody has clicked them); wings are not found by shape. With a humanoid motion's arms the wing stroke is up and down only: no
  forward sweep, twist or folding. The tail waves with the stroke as in Animate's flap (a thin tail
  behind the body only; the golden dragon's thick tail is not found as one).
- **Fish from a 3D motion** (`retarget --body swimmer`, since 2026-11-20): the motion's spine (the
  chain from a joint named head to one named tail, else the skeleton's longest chain) bends the
  body column by column and turns the tail fin; `preset:swim` is a fish skeleton made for it.
  Tested locally on a drawn fish and looked at on the goldfish fixture. `--body auto` picks it only when the motion's skeleton has no legs at all (since 2026-11-21;
  the sprite's shape is not asked, so a legless motion on a sprite that is no fish is still tried
  as one): a humanoid motion on a fish needs `--body swimmer`. `directions` keeps the old rule
  (by the sprite's legs only). The other fins paddle with the motion's fin joints (since 2026-11-20): joints off the
  spine named fin, flipper, pectoral, pelvic or dorsal, as `preset:swim` has; a drawn fin takes
  the nearest joint of its kind (on the back, or lower), so a left and a right fin drawn apart
  are not told apart (pairing them by side was tried on 2026-11-21 and dropped: the fin finder
  also returns stray pieces, so the pairs came out arbitrary), and with no such joint (or one that does not move) the fins only ride the
  body. A fin turns about its root by at most 0.35 rad. A fin whose joint swings toward or away from
  the viewer is drawn shorter along its length (since 2026-11-21; down to half, against its
  longest moment in a loop or a one-shot's first frame, and a note says by how much): tested
  locally on a drawn fish with a made-up sideways fin swing, not looked at, and `preset:swim`'s
  fins do not swing that way. Tested
  locally on a drawn fish; looked at on the goldfish. A fin now bends with the body's columns
  under it (since 2026-11-21), in Animate's swim too: it used to ride in one piece, which left a
  thin line past the goldfish's belly while the tail lifted. The sprite must be a side view; the camera only changes the source
  skeleton's picture. A skeleton with no head and tail names is guessed (the stiller end is the
  head), and a humanoid motion bends a fish by its head-to-foot chain, which rarely looks like
  swimming. The wave is read in one plane only (the one the spine moves in more). `rig motion`
  on an auto-rig made with `--as fins` (since 2026-11-21) turns the tail fin, paddles the other
  fins and bends the body: auto-rig now gives a fish a spine from the head to the tail stalk
  (`body`, `spine 1`, ...: two to five bones by the body's length against its height) and the
  body part bends along it. The bend turns pixels where `retarget --body swimmer` only shifts
  columns, so dithered shading on the body smears a little in the bent frames (seen on the fish57
  fixture: two spine bones, looked at once); for the cleanest pixels use the retarget, for
  editable keys the rig. Fish rigs saved before this have one rigid body bone and are keyed as
  before (auto-rig again for a spine). Tested locally on a drawn fish. The Motion Studio choice (Fish) is compiled
  by CI; no Qt test drives it.
- **Direction sets** (`directions`, ADR-ANIM-002 section 3.4): CLI, core, MCP (`motion_directions`) and Lua
  (`ace.directions` and `ace.turn_clip`, which return the clips); no app page yet. The art is chosen, never turned or drawn: a direction with no view drawn near it
  shows the nearest view with the motion seen from the new direction, and is flagged. Mirrored
  views swap the character's left and right (a sword hand, a shield); draw that side or use
  `--no-mirror`. Views are read from file names only (no reference-view slots in a project yet).
  The turn clip cuts between drawn views; nothing in between is drawn. Retarget reads each view's
  legs as front or side, so three-quarter art moves like the nearer of the two.
- **Arm boxes for auto-rig** (`rig auto --arms`): CLI, core, Lua (`auto_rig`'s `arms`) and MCP
  (`rig_edit`'s `arms`); no way to draw the boxes in the app yet. The MCP option is not covered by a test. A box takes every pixel inside it, so torso or cape pixels in the box
  move with the arm; keep boxes tight. The arm turns about where its pixels touch the body outside
  the box, which is the shoulder only when the box is cut at the shoulder.
- **The UI audit sometimes crashes at exit (Windows CI only).** After every command has run and
  the report is written, the app occasionally ends in an access violation while it shuts down
  (seen on 2026-11-17 and 2026-11-18 after the "exiting" step). Waiting for the background
  thumbnail, library and MCP threads before exit did not stop it, so the cause is still unknown.
  The audit now installs a crash report (`app/src/selftest/CrashReport.*`) that prints the
  exception, the thread and a symbolised stack into the test output, and MSVC builds write a PDB
  for it. On 2026-11-18 that report named the cause: a document view destroyed during shutdown
  told the AI service (already deleted) that drawing had stopped
  (`AiService::setDrawing`). Those connections now belong to the AI service, so they go with it;
  this would also have hit a user quitting with a document open. Whether this was the only cause
  is shown only by later CI runs.
- **Motion library** (ADR-ANIM-002 stage 3b): the presets, BVH writing and the saved-preset folder
  are tested locally and in CI, and the CLI is covered by the CLI smoke test; the Motion Studio
  Library row is built by CI only and has not been used on a PC. The presets are simple and
  procedural (no capture data), so they look mechanical next to real mocap. Sprites drawn from the
  front never rise off the ground in a retarget (the jump moves the arms and legs but not the
  height); side-view sprites do. Lua has `ace.retarget` and `ace.motion_presets` (tested); the MCP tools `motion_presets`, `motion_retarget` and
  `motion_directions` run the CLI commands and are compiled, not called by a test.
- **MCP tools for rigs, vector shapes and the palette lock** run the CLI commands that the CLI smoke
  test covers, but no test calls the tools themselves yet.
- **Palette lock** (ADR-ANIM-006): the core is tested; painting, saving, the CLI and the Palette
  panel controls are checked by CI only and have not been used on a PC. Merge Down with blend
  modes, smooth transforms and effects are not snapped; use Conform after them. The colour picker
  still lets you choose any colour, which is snapped when painted.
- **Vector shapes** (ADR-ANIM-005): the core and CLI are tested; the tool options are built by CI
  and opened by the UI audit but have not been drawn with on a PC. A shape cannot be selected or
  edited after it is drawn (undo, `vector clear` or rasterise instead), the Curve tool makes one
  Bezier segment per shape (no multi-anchor pen yet), and painting by hand on a cel with shapes is
  lost at the next shape added unless the cel is rasterised first. Linked cels cannot hold shapes.
- **Rigs** (Rig panel, Animation › Auto-Rig Current Layer, `acestudio-cli rig`): the core and CLI
  are tested; the panel and the bone overlay are built by CI and opened by the UI audit but have not
  been used on a PC, and bone dragging on the canvas has not been tried by hand. While dragging is
  on, a paint stroke that starts within 7 screen pixels of a joint or tip grabs the bone instead
  (turn **Drag bones on the canvas** off to paint there). Auto-rig handles bodies with legs (two or four), wings (cut below the wing line, so legs stay in
  the body) and fish (the body bends along a spine; see the fin-rig entry); blobs and objects are refused and must be
  rigged by hand, and arms are only rigged where the silhouette analysis finds them. Every other auto-rigged part is rigid on one bone (bend one across a joint with `rig skin`). Pose keys with curves are saved
  in the rig, but an unkeyed working pose lives in the panel until it is keyed or baked, and moving
  to another frame of a keyed rig replaces it with that frame's keyed pose. There is no curve editor
  (custom Bezier points only through `rig key --curve bezier:…`), and keys are not drawn on the
  Timeline. Baking keys runs on the UI thread. Auto-rig runs on the UI thread
  (fast for sprites; a very large layer pauses the window briefly). Projects with a rig need
  schema 4 (this version or later).
- **ONNX Runtime DirectML:** onnxruntime-directml 1.24.4 fails inside a fused node when running
  BiRefNet on the test PC. AceStudio falls back to fewer fusions, then to the CPU (~16 s per
  image). NVIDIA GPUs with driver R580+ use CUDA instead.
- **BiRefNet on the CPU needs about 6.5 GB of free RAM.** The ONNX export has a fixed 1024×1024
  input; a smaller input fails inside the graph. AceStudio checks free memory, including
  container limits, before a CPU run. If too little is free, the job fails within seconds and
  says how much is needed, instead of the worker being killed. The 12 GB figure for BiRefNet
  General is an estimate.
- **Python:** the installer bundles Python 3.12, so nothing needs installing. Without it (a
  build from source, or a deleted `python` folder) AceStudio looks for a 64-bit Python
  3.10–3.14; ONNX Runtime publishes no Windows wheels for 3.15 yet, and none for 32-bit. An
  AI environment already made from another supported Python is kept, not rebuilt.
- **Small canvases and SDXL:** generation runs near 1024² and is reduced with nearest neighbour.
  At 64×64 that is a 16× reduction, twice Pixel Art XL's ~8× pixel size, so results are coarse;
  128×128 fits best. "Frame the subject" helps when the background is plain.
- **FP8 weight storage (Precision: Auto)** is used for pose-controlled generation on GPUs under
  10 GB, so the UNet and ControlNet fit in VRAM.
  - Speed, measured on the 8 GB test PC at 10 steps: FP8 ~20 s per frame, Full 505 s, because
    full precision spills into shared memory.
  - Quality: with the same seed and pose the two give different images (PSNR 13 dB). Both are
    clean knights of similar quality, so FP8 changes which image a seed gives without
    visibly degrading it.
  - Seeds do not carry over between precision modes.
- **SDXL ignores some prompt words.** It sometimes adds a floor, a floor shadow or scenery even
  when asked for a plain background. AceStudio now asks for "isolated on a plain white
  background" and adds floor and scenery terms to the negative prompt. A floor drawn beneath
  an airborne character is removed before the checks. A floor touching the feet stays and
  counts as part of the figure.
- **Real-ESRGAN** smears small pixel art; that is how the model works. Use Image › Scale for
  pixel art.
- **GIF export:**
  - At most 256 colours per frame (median-cut reduction beyond 255).
  - 1-bit transparency: alpha below 128 becomes transparent.
  - Durations in 10 ms steps, minimum 20 ms; browsers treat shorter delays as 100 ms.

  Use APNG or WebP for exact output.

## Design choices (documented behaviour, not defects)
- **Compositing runs on the CPU.** Large areas are split across threads with identical output.
  On the 2-vCPU test VM, a full 1024×1024 × 20-layer recomposite with mixed blend modes takes
  34–44 ms in 0.9.0 (58–68 ms before the blend loops were specialised per mode). Strokes
  recomposite only their dirty region (0.07 ms for 32×32). A GPU compositor would have to
  reproduce every blend mode, mask, clip and adjustment exactly; these numbers do not justify
  that cost. `bench/perf_budgets.json` fails CI if they grow several-fold.
- **Live generation preview** needs the optional 10 MB TAESD-XL model (MIT; Models dialog).
  Without it, generation shows progress only. Generate Animation shows the preview on the
  frame being generated.
- **What the animation checks can and cannot see:**
  - Each frame is checked against its own pose: ground line and height (so a jump may leave
    the ground), facing, shape continuity with its neighbours (relaxed by as much as the poses
    themselves differ), and colour profile.
  - The colour profile is compared with frame 1 and with the character's reference images.
    It uses 12 hues × 3 lightness levels and 4 greys. On real frames of one character it
    measured ≤ 0.31, and ≥ 0.41 for other subjects and recoloured copies; the thresholds are
    0.36 and 0.38.
  - It is a colour check, not face or identity recognition: a different knight in the same
    colours passes. Reference images (IP-Adapter) are what keep the identity; the check
    catches drift.
  - Between very different poses (a crouch and the top of a jump overlap 12%) the shape check
    allows almost any shape. There, only the colour and identity checks protect against a
    wrong drawing.
- **Cancelling generation:**
  - Between steps (FP8, ~1 s each) a cancel takes effect at the next step.
  - Loading SDXL and importing PyTorch cannot be interrupted. A cancel then waits for the load
    to finish (up to 3 minutes), so the model stays loaded. Measured: it cancelled about 40 s
    later and the next job skipped the load.
  - Full-precision steps on an 8 GB GPU take 25–45 s and are waited for the same way.
- **Identical poses share one job.** A jump's rise and fall use the same poses, so a 6-frame
  jump runs 4 SDXL jobs; the repeated frames are pixel-identical.
- **One AceStudio per data folder.** Opening a file while AceStudio runs sends it to the open
  window. `--new-instance` starts another window anyway; two windows then share settings, and
  the last one closed wins.
- **Committing an animation** fills a blank document from frame 1. Into a document with
  content, it appends the frames after the last one with their own tag. To place frames
  elsewhere, move the block in the timeline afterwards.
- **AI job folders** (inputs, raw 1024² outputs, previews) are kept for 7 days, then removed at
  start-up.
- **Free Transform** scales about the box centre. Shift keeps proportions and dragging past the
  centre flips. The preview uses fast nearest-neighbour rotation; the applied result uses
  RotSprite.
- **Linked cels** link pixel cels only; layer masks stay per frame. Duplicating frames creates
  independent copies, and duplicating a layer keeps its links.
- **Frame selections with gaps** can be deleted, re-timed and linked. Moving, dragging and
  duplicating need a continuous block, and the timeline says so.
- **Tags may overlap.** Playback, export defaults and the timeline tint use the first tag that
  contains the frame.
- **Layer transforms skip frames where the layer has no pixels.** Transforming an empty layer
  reports "The layer is empty".
- Onion-skin ghosts are cached. The first display after a structural change composites each
  ghost frame once (about 100 ms for one ghost each side at 1024² × 20 layers on the VM).
- **Saving large projects** PNG-compresses every cel, about 10 ms per 1024² cel per core
  (miniz deflates the whole cel even when it is mostly empty). Cels are compressed on all
  cores: 160 such cels take 1.3 s to save and 0.5 s to load on the 2-vCPU VM. Autosave writes
  to recovery files in the background.

## Phase 6 asset tools (design limits)
- Up to three terrains over a base, and textures of up to 4×4 tiles. Engines without per-cell
  variants (most autotile rule systems) use phase variant 0 or need the documented
  `x mod phases, y mod phases` rule. With Margins off in the sandbox, a level painted straight
  onto a much lower one shows its edge with no level in between (Margins is on by default).
- AI background removal (slicer, parallax) is BiRefNet followed by `refineCutout`, which gives
  hard pixel-art edges, brings back dropped parts that differ from the local background and
  opens background gaps the mask filled in. A sprite part with the same colour as the
  background next to it cannot be told apart from it.
- Clear Sky "Sky against ground" needs ground at the bottom of the layer. A scene whose bottom
  is mist that fades into the sky (one PC castle layer) keeps its sky; the dialog then says how
  little it cleared and suggests the AI cut-out, which handled that layer.
- Texture results depend on the prompt: SDXL with Pixel Art XL drew "lush green grass" as bushes
  on pale stone in three PC runs, while "dense short green grass lawn, solid green" gave a plain
  grass texture, so that is now the default.
- The atlas packer rotates only by 90° clockwise (TexturePacker's convention), never flips.

## Phase 7 integrations (design limits)

### MCP server
- No SSE stream resumption (`Last-Event-ID`). It is optional in 2025-11-25 and removed in
  2026-07-28. A dropped HTTP stream cancels its tool call (tasks keep running; poll them).
- A task cannot continue in another process: if the server that runs it is killed, the task
  reads as failed (its result is kept when it finished first).
- Each tool call starts `acestudio-cli`, so the CLI and the server never disagree. That costs
  a median of 2.8 ms per `info` call on the Linux build machine; Windows was not timed
  separately.
- Scripts from `app_run_lua` run on a copy, and their result is not applied if the user edits
  the document meanwhile; the tool then says so.
- Client setups: Claude Code 2.1.316 was run and connects to the server; Codex 0.166.0 reads
  the setup, but a Codex session (which needs a sign-in) was not started. Cursor and VS Code
  were not run; their setups follow their documentation (October 2026).

### Lua
- No network, processes or native modules. Files and `require`d modules only through the
  `ace` API and inside the allowed folders.
- In the app, Run Script works on a copy of the document; its result is dropped if you edit
  the document while it runs (run it again to apply it).

### Engine export
- Unity: the tiles use phase variant 0 only, and Tile Palettes are not generated. The optional
  Rule Tiles need 2D Tilemap Extras and cover Blob47 and Cardinal16 only; Wang16 uses
  AceStudio's dual grid. AceStudio's tile scripts use only Unity's built-in Tilemap module;
  they were checked in a project that also had Tilemap Extras installed.
- Tiled: sprite sheets get a `.tsx` with tile animations only when untrimmed and on a grid
  (horizontal, vertical or grid layout). The `.tsx` files were checked by tests, not loaded in
  Tiled itself.
- Godot keeps an isolated single cell empty in corner (Wang) mode. That is Godot's own
  behaviour, reproduced in `tests/engine`.

## Phase 8 commercial polish (limits)

### Installer and distribution
- The installer and executables are **not code-signed**. Seen on the test PC: SmartScreen
  blocks the installer ("Windows protected your PC") until the user picks More info › Run
  anyway. A code-signing certificate is required before release.
- The interactive install (wizard pages) was exercised on the test PC only up to the EULA
  page (removed in 0.10.0); the full install, AI setup and uninstall were tested silently in CI.
- Per-user install only by default; an all-users install is possible from the command line
  (`/ALLUSERS`) but was not tested.
- Nightly installers are attached to a GitHub release, public while the repository is.
- PRIVACY.md is a draft for legal review.

### Accessibility
- The UI audit checks that every control has an accessible name and can be reached with Tab,
  on every window the menus open. It does not prove the result is pleasant with a screen
  reader: NVDA and Narrator were not run.
- The canvas itself is a picture; drawing needs a pointer. Everything else (menus, panels,
  dialogs, timeline, layers) works from the keyboard.

### Regression suite
- Projects from 0.1.0 render differently where groups have content: 0.2.0 changed group
  compositing on purpose (isolated groups). The compat test allows exactly that.
- Performance budgets are ceilings several times the measured times, chosen so slow CI
  runners do not fail; they catch large regressions, not small ones.

## 0.10.0 premium studio: unresolved

These are the issues still open after the 0.10.0 work. Each was found by running the feature,
or is a case that has not been run yet.

- **FLUX.2 [klein] on the test PC** (RTX 4070 Laptop, 8 GB):
  - Speed: 3.6–3.8 s per step at 1024² and 2.1–2.4 s at 512², with a peak of 4.4 GB.
  - Verified: HD generation, the Character Pack's front and back views, and style matching
    (goblin 87 %, sword 71 %).
  - The pixel-art LoRA gave pure noise at adapter weight 1.0, because it is an rsLoRA with
    alpha 128. It now runs at 0.05; that fix has not been re-run on the PC.
  - The 7×7 bestiary works on the PC: 49 whole creatures in 192 s, made as six 3×3 sheets.
    Several brutes still look alike.
  - Not yet measured on the PC:
    - the grid-versus-staged benchmark;
    - Pet to Pixel.
  - At Medium, a style's reference image leaks its subject: a goblin took the knight's
    armour and red cape.
- **Animate Sprite moves parts rigidly.** It cannot draw new poses (a turn, a weapon drawn in
  another position). The router points those actions (cast, attack 2, climb) to the AI pipeline.
  - Walk and run now keep the standing foot on the ground (the leg stretches a pixel or two) and
    swing the arms found beside the body. Measured on a 32×48 test knight: before, the sprite
    was read as an object and rocked, with the feet 1 px off the ground in 6 of 8 frames; after,
    a biped with both feet planted in every frame. Not yet seen on generated sprites on the PC.
  - Arms are found only beside the legs (left of the left leg, right of the right one). An arm
    drawn in front of the body moves with the body. A wide coat or bulky armour wider than the
    legs can be taken for arms; the swing is small (0.6 × the leg swing).
  - Front views whose legs touch are split at the middle and step in turn instead of swinging.
  - A three-quarter stance (the far foot a row or two higher) is a biped; each foot keeps its
    own ground line. First seen on a generated 64 px rogue (benchmark run 1), which had
    rocked as an object. Under a long cloak a few hem pixels move with the legs.
  - **Part rig (ADR-ANIM-001):** flap, fly, swim, dash, walk, run and
    sprint now cut the sprite into parts that move and turn on their own. Implemented and tested
    with a local build on synthetic sprites and four golden sprites (dragon, fish, rogue, knight).
    Not yet seen in the app on the PC.
    - Wings: each wing turns about its shoulder. A far wing (found when the two wings are apart or
      can be split) is drawn behind the body and trails the near one. When no wing is found, the
      older flap is used. The wing finder is a heuristic; on a sprite whose wing and head share
      colours, select the wings first.
    - Fish: the body bends without losing length, the tail fin beats and foreshortens, and the
      fins paddle. There is still no turn clip (it needs other views).
    - Legs: each leg has a thigh, shin and foot, with the knee placed by IK. The planted foot
      stays on its row and moves back at one speed. Side-on bipeds twist at the shoulders and pelvis by a pixel or
      so (front views and four-legged bodies do not), and idle uses the older rig.
    - Nothing of the rig is saved in the project (no schema change), and there is no part painter yet.
    - Older note, from before the part rig: on a generated HD dragon (test PC), the old default
      span folded the head and neck in with the wings.
  - Selecting the wings first (the selection becomes the wing mask) gives exact control.
  - Sprites larger than 320 px are previewed from a reduced copy; the checks shown are the
    preview's. Opening or exporting renders at full size, which takes a few seconds for an
    HD sprite with many actions.
  - Generating flap keyframes with AI is not built. There is no 2D bone editor or IK for
    user-placed bones; the rig is measured from the silhouette.
- **Procedural effects:** fire was reviewed on two generated campfires on the PC. Water, sway,
  flag, smoke and pulse were reviewed on synthetic sprites only.
- **The animation router** decides fire from pixels only with a bright core taller than wide;
  other effects need a hint in the name (an imported file's name counts). Without a name, a
  tree or a flag gets body motion until the method is changed.
- **Performance work (0.10.0)** was measured on the test PC only (RTX 4070 Laptop, 8 GB, 32 GB
  RAM, Balanced): see `docs/devlog/2026-11.md`. Not measured: Eco and Performance profiles,
  SDXL, HD sizes, other GPUs. System RAM was full during the first model load (klein with CPU
  offload); machines with 16 GB have not been tried.
- **GameMaker export** follows GameMaker's `_stripN` import convention. It has not been
  imported into GameMaker, which is not available here.
- **Phaser export** was checked in Phaser 3.90.0 and 4.2.1 (headless Chromium) for loading,
  animation frames, durations and looping. It was not checked in a shipped Phaser game.
- **World Builder.**
  - Maps are exported to Tiled `.tmx`; there is no direct Godot TileMapLayer or Unity
    Tilemap scene export yet. The `.tmx` was checked structurally (unit tests, Python TOML
    and XML parsing; a PC-made level re-rendered from the TMX alone matches the preview) and has
    not been opened in Tiled itself.
  - The map canvas re-renders the whole map on every edit. That is fine for typical levels
    (a few thousand cells) and slow for maps near the 4096×4096 limit.
  - The Terrain tool paints blob-47 and cardinal-16 sheets from the Tileset Generator (it
    reads the sheet's `.json`). Wang-16 (dual-grid) sheets are not supported in the map yet.
- **Claude Code over MCP (Test F)** has not run on the test PC: this session cannot type into
  a terminal there. The MCP tools are covered by CI.
- **Uninstall (Test G)** ran on the test PC twice: projects, settings and models were kept, and the
  reinstall worked. With AceStudio open, the uninstaller asks to close it (seen on nightly-3f6e18d).
- **`connect claude --global`** prints the `claude mcp add` command instead of editing
  `~/.claude.json`, because Claude Code rewrites that file itself while running.
- **The VS Code and Claude Desktop user-wide paths** are the documented defaults (`%APPDATA%`).
  Portable or Insiders installs keep their settings elsewhere.
- **Acceptance tests A–G:** see `docs/devlog/2026-11.md` for what was run and with what
  result. Anything needing klein on the GPU is still open.

## 2026-11-08 agent work: implemented, CI-verified, not yet run on the test PC
Everything below is merged into main and passes CI (Linux GCC and Windows MSVC builds plus tests).
None of it has been run in the installed app on the test PC or with the real AI models.
- **Security** (SECURITY.md findings 8–11):
  - MCP HTTP always uses a token.
  - The app bridge checks that the process at the other end belongs to the same user.
  - AI job paths are confined.
  - torch and PyPI packages are installed in separate runs.
  - The new pip install flow has not run against the real PyTorch index.
  - A relative `ai.modelDirectory` setting is now refused.
- **AI worker speed and memory** (`bench/ai_worker_bench.md`): the expected gains are estimates until that benchmark is run on the GPU. The changes are:
  - the ONNX Runtime CUDA memory is capped;
  - FLUX.2 klein loads in stages, so RAM peaks lower;
  - models are unloaded after an idle time;
  - a job that runs out of GPU memory is retried once;
  - Real-ESRGAN is cached;
  - preview images are written in the background.
- **Animation:** the re-audit (`docs/agents/AUDIT_2026-11-08-animation.md`) still rates dragon,
  fish, fire and walk as **failing** the standard. The following fixes landed after it:
  - fire flames are no longer clipped at the top, split into tongues and flicker irregularly;
  - the dragon flap keeps the head visible;
  - front-view walk is detected even with a shield, and held items are no longer sheared;
  - the app's checks now report ping-pong clips and a head covered by a part, and flaps no longer have the 70 % allowance.
  
  These fixes were checked by tests and Python ports only, not re-rendered on the PC. The part rig
  (ADR-ANIM-001, see above) now adds separate fins and wing depth. Fish turning still needs views.
- **UI:** dock tab labels now follow the text size back down. The `--ui-audit` screenshots wait
  for each page's fade-in. Screen readers are still not tested.
- **Remote GPU:** design only (`docs/agents/CLOUD_GPU_DESIGN.md`). Nothing has been built or provisioned.

## Planned in later phases
- Plugin API (Phase 8 or later). Profiling of BiRefNet on CUDA: part of its 2.6 s is CPU
  pre/post-processing. FP16 weights, I/O binding and GPU-side resizing are to be measured in
  the Phase 8 profiling pass.
