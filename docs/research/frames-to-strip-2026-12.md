# Generated pictures to a sprite strip: what the rules are and where they come from

December 2026. Belongs to `core/include/acestudio/core/FrameStrip.h`, `acestudio-cli frames` and
`acestudio-cli cutout`.

## Why

[The walk failure](walk-animation-failure-2026-11.md) ended with a walk that worked: every frame
redrawn by FLUX.2 klein from reference frames. The generator returns one picture per frame, 1024
px square, the figure wherever and at whatever size it drew it, on a flat background. Turning
those pictures into a strip that plays took scripts written outside AceStudio (cut, scale, align).
This is that work as a part of AceStudio, with its rules measured rather than guessed.

## What was measured

198 generated pictures from one game project: a hero in walk and run frames for eight directions,
four villagers and three creatures on black; about forty props and buildings on grey; a few sheets,
textures and scenes. Nearly all from FLUX.2 klein, some from SDXL. The pictures are the user's and
are not in this repository; the tests draw their own.

| Question | Finding | Rule |
|---|---|---|
| How flat is a "flat" background? | On pictures with one, 99% of the border lies within 4 of the border's median colour (largest channel difference), all of it within 8. On textures and scenes 0 to 24% of the border lies within 8; on the flattest picture with a subject touching the border, 83%. | Background colour: the median of a 4 px border band. No flat background: less than half the border within 8 of it; refused. |
| What tolerance? | A hero on black: the cut removes 80.4% of the picture at tolerance 3 and 82.0% at 24. The 1.6% between is the dark outline, 8% of the figure. This is finding 6 of the walk note. | Tolerance: the border's own noise (99th percentile) + 2, between 3 and 12. Came out as 3 to 7 on 188 pictures, 9 or 10 on two. A larger value is the caller's choice. |
| Does a plain border flood hold? | No. On the hero it ran through gaps one pixel wide in the outline into the black shirt and belt: 10,301 px in one frame. | The background is followed only through openings wider than 4 px (every 5 x 5 block of background colour connected to the border). |
| Would a narrower limit do? | No. Following openings of 3 px and wider would have removed 8,101 px inside the standing hero (2,789 px in the side view): the black lines between jacket panels and around the belt, which are 3 to 4 px wide. | The limit stays at 5 px. The price: a real gap under 5 px wide stays as a sliver of the background's colour. |
| Can a gap be told from a drawn part of the same colour? | No. Patches of the background colour inside the figures (five and more a frame, looked at in four frames) differ from the background by 0.1 to 2.6 levels in mean, most by about 1, with a spread of 0.8 to 1.4 against the background's 0.7. The grey between fence rails (30,078 px) and under a well's roof (64,350 px) differs by 1.2 and 0.5. | They are left in and counted, and the result says so. `key` (the background is a colour the subject does not contain) cuts them out, 64 px and larger at 1024 px. With `key` the flood also follows hairline gaps. |
| How large is a stray speck? | 142 pictures cut: the largest stray piece was 0.18% of the main piece. The smallest real detached part (petals around a creature) was 0.39%. | Pieces under 1/400 of the largest are dropped. |
| Why a pale rim? | Props on grey showed a pale line around them at the measured tolerance: the generator blends the edge into the background over a pixel or two. At tolerance 24 the rim was gone, but 24 eats outlines on black. On the 190 pictures, 62 to 99% of the subject's boundary is within 24 of the background colour (one scene 30%, one shop front 53%); on hard-edged art it is none. | Where 40% or more of the boundary is that close and the background is not dark, up to 2 px at the edge are removed where they are within 24 of the background colour. On a dark background the rim is dark, reads as outline, and is left. |
| Does it match the hand-built sheet? | 64 frames (walk and run, four directions each) against the sheet the scripts made: silhouettes overlap 85 to 99%, positions differ by at most one pixel, the feet stand on the same row in every frame. | - |
| Does the head check hold for redrawn frames? | No. `topRegionPresence` compares pixels exactly; redrawn frames never match, so it reported the head as lost in every strip. With a colour tolerance of 64 the heads in 80 frames were found to 72% and more; a head painted over in the trousers' colour to 12% and less. | Strips set `Clip::redrawn`; `checkClip` then uses tolerance 64 and reports a head as lost under 40% found. |

All 198 pictures were then run through `acestudio-cli cutout`: 190 were cut, 8 refused for having
no flat background (three textures, three ground pictures, a shop front and a crowded prop
sheet), none crashed. Eight 1024 px pictures become a strip in 0.6 s on two cores.

## Sheets

The sheet cut (`gen::extractGrid`: `slice --cells`, the generator's pose sheets) used a plain border
flood with a tolerance of 8 to 28 measured from the sheet's border. On a real sheet of seven poses
on black it removed the dark outline around every figure and ran into the belt.

The first replacement (the cut above, with its tighter tolerance and no trim) fixed the black
sheet and broke grey ones: five real grey sheets, cut by the build before and after, kept a pale
rim around every subject. It was in three nightlies and on no PC.

What it is now: the gap protection of the cut above, the tolerance the sheet's own border shows
(as before), and the rim rule above. Eight real sheets cut by the old build and this one, the
same number of subjects in each:

| Sheets | Opaque pixels against the old cut | Looked at |
|---|---|---|
| 5 on grey | -0.9% to +0.3% | four subjects side by side: no rim, no visible difference |
| 3 on black | +3.9% to +4.2% | outlines kept, no figure cut open |

White sheets, which the generator's own prompts ask for, were not available.

## What the strip does

- One scale for all frames: the figure of the reference frame (the median height, or a named
  frame) becomes `height` pixels; `fitEach` scales each frame on its own.
- Reduction is an area average over opaque pixels only, with exact integer arithmetic, so the same
  pictures give the same pixels on every compiler. A pixel is opaque when at least half of it was.
- The feet (each frame's lowest row) stand `margin` pixels above the cell's bottom edge.
- The head, taken as the middle of what the top 42% of the figure holds, sits on the cell's middle
  column; or the middle of the whole figure, for a run that leans. Because the anchor is always the
  middle column, strips of different widths share one pivot.

## Drawn shadows

Generated props often stand on a shadow painted onto the background. It is a darker shade of the
background's own colour (every channel the background's times one factor between 0.70 and 0.985,
within 6 levels), it lies open to the background (at least 8 of its pixels border it directly)
and it is at least 0.3% of the subject. Over the 190 pictures that could be cut:

| | Pictures flagged | Drawn shadows | Mistakes |
|---|---|---|---|
| default cut | 14 | 14 | 0 |
| with `--key` | 17 | 15 | 2: a grey rock without an outline on a grey background (part of the rock would go), and a scene with a pale border |

All 17 were looked at with what would be removed marked. Two earlier versions of the rule were
dropped on the way: "within 3 px of the background" also took grey stone behind its outline (a
stone wall, a stone base), and "at least 1% of the subject" missed the shadows of large buildings.
Ten of the props were then cut with `--shadow --key` and looked at: the shadows are gone and the
subjects whole. The characters were all on black, where a shadow cannot be darker than the
background and is not looked for, so they say nothing about mistakes on figures.

Because a grey subject on a grey background can be taken for a shadow, the shadow is reported and
left in, and removed only with `--shadow`.

## From strips to a game asset

`frames --project` puts a strip into a project as frames under a tag; strips with one cell go
into one project, and the existing sheet export writes the sheet and the engine files. Run on 64
of the pictures (walk and run, four directions, eight pictures each): one project with eight
tags, a sheet of 640 x 672 px, a Godot SpriteFrames file with eight animations and eight Unity
animation files. The lowest opaque row is row 83 in all 64 cells. The files were not opened in
Godot or Unity.

## Straight from the generator (2026-12-20)

The first run in one go, on the test PC (nightly `816de90`, RTX 4070 Laptop, FLUX.2 klein 4B,
4 steps, 768 x 768, about 65 s a picture including loading the model): one knight on white
(`ai generate`), four walk poses and two on magenta with that picture as `--reference`, then
`frames` and `cutout` there. The strip made on the PC was, pixel for pixel, the one this
machine's build of that day made from the same pictures.

What worked: the model kept the character (armour, scarf, face, proportions) in all six
pictures; every picture was cut (white #FDFFFE with tolerance 4; the model's magenta is a dark
pink, #C7047E, tolerance 9 to 10); the four frames came out at one size on one ground row.

What it showed:

| Finding | Measured | Now |
|---|---|---|
| A hairline stayed around the figure on white and on magenta. | The rim is one pixel that is a mix of the background and the black outline, not close to the background: on white 34% of the boundary was within 24 of it and 69% within 96; on magenta 4% and 51%. The rule looked for "within 24". | A boundary pixel is also rim when it lies on the line between the background's colour and the pixel behind it, no more than four fifths of the way, and the two are at least 64 apart. Seen at native size: the hairline is gone on both, the outline whole. The 190 earlier pictures: those on dark backgrounds come out as before (118 are unchanged), 72 on grey lose 0.4% of their pixels (median; 1.3% at most), looked at on three. Grey sheets lose 1.6 to 2.6%, looked at on three subjects. |
| All four pictures lift the same leg, and the walk passed. The prompts said left and right; the model drew one. | The strip took what the figure is from its first frame, which stands on one foot: "not a body with two legs", so no leg was checked. | From all frames: two feet in any frame make it a two-legged figure. The check now says "The legs barely move" (26%) and "The same leg steps in frames half a cycle apart (2 pairs)". |
| The same check had never run on the hero either. | A front view was only known by legs that touch, and the hero's are apart. | The view is told from the head (below). The hero's walk south and north then show the same fault: six of eight pictures with the same leg forward, in both. Looked at in enlarged leg bands: true. |

**The view from the head.** Of the top 42% of the figure, the share that is alike left and right
(same place mirrored, colours within 48), median over the frames:

| | Strips | Alike |
|---|---|---|
| Front and back | knight walk, hero walk south and north, hero run south and north | 92, 70, 88, 52, 59% |
| Side | hero walk and run, west and east | 45, 46, 41, 43% |

60% and more is taken as front or back, 48% and less as side. Between them (the two runs, whose
heads lean) the strip says that it could not tell and what was not checked; `--view` tells it.
Two characters are a thin basis for the two numbers.

**The other step as a mirror image.** Nothing was tried to make the model draw the other leg.
Instead `frames --mirror-half` takes the pictures of half a cycle and adds their mirror images
about the anchor as the other half. The hero's walk south and north from their first four
pictures, and the knight's walk from two: no finding from the check, feet alternating in the
motion sheet, and frame-to-frame change the same in both halves (walk north: 33, 32, 9, 14 and
33, 32, 9, 12%). What is on one side only changes sides with every step (the hero's hair spikes
and belt strap, looked at enlarged). The pictures were not generated again.

## Runs towards the viewer (2026-12-21)

The hero's run south and north show no frame with two feet apart, so the strip called them "not
a body with two legs" and no leg was checked; the view was undecided as well (52 and 59%). A
told view now makes a walk's or run's figure one with legs. With `--view front`: the same leg
steps in three pairs of frames (run south) and four (run north). Looked at for the run south in
enlarged leg bands: frames half a cycle apart show the same leg forward. Leg-band overlap of frames half a cycle apart,
run south: as they are 0.72, 0.83, 0.72; mirrored 0.41, 0.45, 0.47.

Made from the first four pictures with `--mirror-half` both pass, once the check compared the
mirrored step about the right line. It mirrored about the middle of the head; a run is held by
the middle of the figure and leans, so its mirrored half was reported as one leg stepping (one
pair, run south). The check now takes the best overlap over the head's middle, the figure's
middle and the lines between, two pixels to either side. The walks' findings stay as they were
(three pairs each as generated, none mirrored).

So all four of the hero's front and back cycles were generated with one leg forward throughout.

## A steady head (2026-12-21)

The head was placed by the middle of what the top 42% of the figure holds. That is the middle of
an outline, and the model draws the outline anew each time. Compared with the first frame's head
(pixels there in one and not the other, or more than 64 apart in colour, of those either has):

| Strip | Share of the head that differs from frame 1's, frames 2 to 8 | The same, each frame moved to its best place within two pixels |
|---|---|---|
| walk south | 26, 11, 25, 3, 27, 8, 3% | 4, 11, 5, 3, 4, 8, 3% (three frames moved one pixel) |
| walk west | 21, 9, 36, 27, 16, 32, 33% | 5, 9, 22, 19, 11, 18, 8% (six frames moved one pixel) |
| walk east | 24, 27, 25, 6, 8, 21, 11% | 24, 20, 25, 6, 8, 6, 11% (two frames) |
| walk north | 19, 18, 21, 4, 17, 17, 3% | unchanged: no place within two pixels is a clear gain |

`buildStrip` now does this (a move is made when it leaves a quarter fewer differing pixels and
three points of the head fewer). The walk south's frame-to-frame change evened out, from 15, 36,
13, 12, 32, 34, 16, 11% to 15, 19, 16, 18, 23, 24, 13, 11%. In the walk east frame 3 turned out
to repeat frame 2 (2% changed, where the offset had made it 27%): a fifth repeated picture.
Runs are anchored on the figure's middle and are not touched: their heads lean and differ by
half from the first frame's whatever the place. Not looked at playing; the numbers and the
change maps are what was seen.

## Repeated pictures

Looking at the eight strips in a motion sheet (the review skill's `motion_sheet.py`: the frames,
what changed from each to the next, and where the feet touch the ground) showed what the strips
themselves and the checks had not: four of the 64 pictures repeat the picture before them. The
generator, asked for the pose between two key poses, drew one of the two again (twice the one
before, twice the one after).

| Strip | Share of the figure that changes from frame to frame, % (colours within 64 the same) |
|---|---|
| walk south | 15, 36, 13, 12, 32, 34, 16, 11 |
| walk west | 43, 39, 17, 38, 15, 17, 40, 39 |
| walk east | 26, 40, 27, 24, 41, **2**, 43, 33 |
| walk north | 9, 32, 9, 14, 31, 33, **1**, 19 |
| run south | 49, 49, 44, 52, 28, 30, 32, 39 |
| run west | 47, 49, 30, 32, 49, 49, 35, 24 |
| run east | 39, 50, 13, 32, 39, 40, 56, 11 |
| run north | 48, 63, **1**, 42, 41, 51, 44, **1** |

The first number of a row is frame 1 against the last frame. `checkClip` now reports a frame of
which 4% or less changes (between the 2% of a repeat and the 9% of the smallest real step), for
strips of separate drawings; on these strips it names those four frames and no other. The uneven
steps (12% next to 36%) are not checked: no measurement here says how uneven a walk may be.

## What it does not do

- **White and a key colour were measured on seven pictures of one figure** (see "Straight from
  the generator" above); black and grey on 198.
- **One character.** The frame alignment and the head check were measured on one chibi hero. The
  42% head band suits its proportions; a tall figure with raised arms would be anchored on its arms.
- **A background with a gradient or a vignette** is not one colour: such a picture is refused, or
  cut along the gradient. `ai remove-bg` (BiRefNet) is the tool for it.
- **A drawn shadow is only removed when asked** (`--shadow`), see above for why.
- **A jump loses its height:** every frame stands on the ground row.
- **A scene with a dark or plain border** can pass as a picture with a flat background and come
  out barely cut. The result says when the subject touches the picture's edge.
- **The dialog has not been used by its owner.** On 12 December 2026 it was run on the test PC
  through this session's control of the PC (nightlies `32eb484` and `d3100ff`): eight walk
  pictures added, played, opened as a document, a run strip added to it, saved. The first run
  showed what no test here could: the dialog was higher than the screen (822 px on 816), its
  buttons under the taskbar. The command line there made the same strip, pixel for pixel, as
  this machine's build.
- Not yet on pictures made by `ai generate --reference` in one go: the 198 pictures were
  generated earlier by the same model through a script.
