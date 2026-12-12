---
name: animation-quality
description: Evaluate an AceStudio animation (sprite sheet, frame folder or GIF) for anatomy, depth, motion quality, temporal stability and loop continuity, producing a PASS/FAIL review with frame-referenced evidence. Use whenever an animation is produced, changed, or reported as looking wrong (dragon wings, fish swimming, walking, fire/effects).
---

# Animation Quality Review

Metrics find candidates; **eyes decide**. A review is never complete without looking at the frames, and
at how they follow each other: a strip shows that each frame is clean, not how it moves.

## 1. Collect
- The exported sheet/GIF and its frame metadata (Aseprite/Phaser JSON or Godot `.tres`), frame size, intended FPS, whether it should loop, creature type, and the reference sprite if any.

## 2. Run the metrics (stdlib Python, no installs)
```bash
python -I .claude/skills/animation-quality/scripts/anim_qa.py <sheet.png> --json <sheet.json> --report <out.json>
python -I .claude/skills/animation-quality/scripts/anim_qa.py <sheet.png> --grid 8x1
python -I .claude/skills/animation-quality/scripts/anim_qa.py <fire.gif> --kind effect
```
Exit code 1 means warnings were raised. Metrics reported:
| Metric | Catches |
|---|---|
| `area_cv` | proportion drift, growing/shrinking/missing parts (body only) |
| `component_counts` changing | detached or missing limbs/wings/fins |
| `centroid_jitter_px` | registration jitter in in-place cycles |
| `palette_union` vs `palette_frame0` | palette drift between frames |
| `semi_alpha` | non-binary alpha in pixel art |
| `loop_seam_ratio` | pop when looping (last→first change vs typical change) |
| near-zero `consecutive_diff` | held/duplicate frames |
| horizontal-mirror pairs | abrupt sprite flipping on direction change |
| `static_frac` | parts that never move (e.g. a frozen far wing) |
| identical area+palette with motion | whole-sprite warp/translation instead of articulation |
| `diff_irregularity` (effects) | low value = mechanical, periodic flicker |
| `pingpong` (frame i == frame n-i for every pair) | palindromic cycle that reverses instead of following through; reports unique poses |
| `top_region` presence (body) | top-most part of frame 0 (head, crest, wing tip) losing >40% of its pixels: squashed, hidden or cut off |

Self-tests: `python -I .claude/skills/animation-quality/scripts/test_anim_qa.py -v`.

## 3. Look at the motion
A reviewer who cannot play a GIF makes a motion sheet and reads it with the Read tool:
```bash
python -I .claude/skills/animation-quality/scripts/motion_sheet.py <sheet.png> --grid 8x1
python -I .claude/skills/animation-quality/scripts/motion_sheet.py <sheet.png> --json <sheet.json> --out <review.png>
python -I .claude/skills/animation-quality/scripts/motion_sheet.py <effect.gif> --no-loop
```
It writes `<name>_motion.png` and prints, per frame, where the feet are and how much changed.
- **Row 1**: every frame enlarged, with a line at the ground.
- **Row 2**: what changed from the frame before (green new, red gone, yellow recoloured, dim the same).
  A frame that is all dim repeats the one before: the motion pauses. Steps of very different size
  (36%, 13%, 12%, 32%) are uneven timing. Change in one small spot only is a part moving alone.
- **Row 3**: the feet, one bar per frame from top to bottom. An upright white band is a planted
  foot, a slanted one a foot that slides, an empty bar a frame in the air.

For frames an image model drew one by one, colours within 64 count as the same (the script notices
and says so). The first real use (eight strips of generated pictures, 2026-12) found four repeated
pictures that the metrics and a frame-by-frame look had passed.

No verdict of PASS without a motion sheet looked at (or the animation watched playing); say which.
Self-tests: `python -I .claude/skills/animation-quality/scripts/test_motion_sheet.py -v`.

## 4. Look at the frames
Use the Read tool on the sheet and on enlarged crops (nearest-neighbor ×4). Check frame by frame:
1. **Anatomy** — same body parts in every frame, attached, proportions constant.
2. **Articulation** — motion through joints (shoulder→elbow→wrist; spine wave; hip→knee→ankle), not rotating/stretching the whole image.
3. **Depth** — far limbs/wings/fins behind the body, near ones in front; no part cuts through the torso.
4. **Motion** — arcs, ease-in/out, anticipation, follow-through, overlapping action (tail, hair, fins lag).
5. **Weight/contact** — feet planted during contact (no sliding); body heave responds to wingbeats/steps.
6. **Turns** — direction changes go through intermediate poses, never a 1-frame mirror.
7. **Loop** — last→first frame is a normal step.
8. **Pixel art** — grid, palette, outlines and clusters stable; no shimmer on rigid areas.

Creature-specific checklists: see `docs/agents/ANIMATION_STANDARDS.md` (dragon, fish, humanoid/quadruped, fire).

## 5. Report
```
Animation: <file>  Frames: <n> @ <fps>  Type: <creature/effect>
Metrics: <key numbers + warnings>
Motion: <motion sheet path, or "watched playing">: <pauses, uneven steps, sliding feet, or none>
Verdict: PASS | FAIL
Defects:
  - F<frame>[ (x,y)]: <what is wrong> → owner: <agent>  fix: <specific request>
Evidence: <paths to report JSON / crops>
Not checked: <anything skipped and why>
```
