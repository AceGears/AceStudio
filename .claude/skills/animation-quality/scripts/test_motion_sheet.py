"""Self-tests for motion_sheet.py (stdlib unittest, synthetic images only).

Run:  python -I .claude/skills/animation-quality/scripts/test_motion_sheet.py -v
"""
from __future__ import annotations

import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import motion_sheet  # noqa: E402
from imgio import Image, read_png  # noqa: E402

CLEAR = (0, 0, 0, 0)
BODY = (200, 60, 40, 255)
BOOT = (40, 40, 60, 255)


def blank(w=20, h=20):
    return Image(w, h, [CLEAR] * (w * h))


def rect(img, x, y, w, h, c):
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            img.px[yy * img.w + xx] = c
    return img


def walker(left, right):
    """A body with two boots on the bottom rows, at the given columns."""
    img = blank()
    rect(img, 6, 4, 8, 10, BODY)
    rect(img, left, 14, 3, 4, BOOT)
    rect(img, right, 14, 3, 4, BOOT)
    return img


class WritePng(unittest.TestCase):
    def test_what_is_written_reads_back_the_same(self):
        img = walker(5, 12)
        img.px[0] = (1, 2, 3, 128)
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "a.png")
            motion_sheet.write_png(path, img)
            back = read_png(path)
        self.assertEqual((back.w, back.h), (img.w, img.h))
        self.assertEqual(back.px, img.px)


class Change(unittest.TestCase):
    def test_a_boot_that_moves_two_columns_appears_and_goes(self):
        a, b = walker(5, 12), walker(7, 12)
        kinds = motion_sheet.change(a, b)
        # The left boot is 3 wide and 4 high: two columns leave on its left (5, 6)
        # and two are new on its right. Column 8 and 9 lie under no body row.
        self.assertEqual(kinds.count(motion_sheet.GONE), 2 * 4)
        self.assertEqual(kinds.count(motion_sheet.NEW), 2 * 4)
        self.assertEqual(kinds.count(motion_sheet.RECOLOURED), 0)

    def test_a_pixel_that_changes_colour_is_told_from_one_that_moves(self):
        a, b = walker(5, 12), walker(5, 12)
        b.px[5 * b.w + 8] = (10, 200, 10, 255)
        kinds = motion_sheet.change(a, b)
        self.assertEqual(kinds.count(motion_sheet.RECOLOURED), 1)
        self.assertEqual(kinds.count(motion_sheet.NEW) + kinds.count(motion_sheet.GONE), 0)

    def test_a_tolerance_takes_small_colour_differences_as_the_same(self):
        a, b = walker(5, 12), walker(5, 12)
        b.px[5 * b.w + 8] = (BODY[0] - 30, BODY[1] + 30, BODY[2], 255)    # redrawn: a little off
        b.px[5 * b.w + 9] = (BODY[0] - 100, BODY[1], BODY[2], 255)        # a different colour
        self.assertEqual(motion_sheet.change(a, b).count(motion_sheet.RECOLOURED), 2)
        self.assertEqual(motion_sheet.change(a, b, tolerance=64).count(motion_sheet.RECOLOURED), 1)

    def test_frames_of_different_sizes_are_refused(self):
        with self.assertRaises(ValueError):
            motion_sheet.change(blank(8, 8), blank(9, 8))


def redraw(img, by):
    """The same figure with every colour a little off, as an image model redraws it."""
    return Image(img.w, img.h, [(p[0] + by, p[1] - by, p[2] + by, p[3]) if p[3] else p for p in img.px])


class Redrawn(unittest.TestCase):
    def test_frames_drawn_anew_are_told_from_frames_that_share_their_pixels(self):
        shared = [walker(5, 12), walker(7, 12), walker(5, 12)]
        anew = [walker(5, 12), redraw(walker(7, 12), 9), redraw(walker(5, 12), -7)]
        self.assertFalse(motion_sheet.redrawn(shared))
        self.assertTrue(motion_sheet.redrawn(anew))

    def test_the_command_line_says_so_and_stops_calling_every_pixel_changed(self):
        frames = [walker(5, 12), redraw(walker(7, 12), 9), redraw(walker(5, 12), -7)]
        strip = Image(60, 20, [CLEAR] * (60 * 20))
        for i, f in enumerate(frames):
            for y in range(20):
                for x in range(20):
                    strip.px[y * 60 + i * 20 + x] = f.get(x, y)
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, "walk.png")
            motion_sheet.write_png(src, strip)
            lines = []
            self.assertEqual(motion_sheet.main([src, "--grid", "3x1"], print_fn=lines.append), 0)
            exact = []
            self.assertEqual(motion_sheet.main([src, "--grid", "3x1", "--tolerance", "0"], print_fn=exact.append), 0)
        text = "\n".join(lines)
        self.assertIn("drawn anew", text)
        # The boot moved two columns: 16 of the 112 pixels the two frames cover, not all of them.
        self.assertIn("F1: feet 7-9, 12-14  changed 14%", text)
        self.assertIn("F1: feet 7-9, 12-14  changed 100%", "\n".join(exact))


class Feet(unittest.TestCase):
    def test_the_ground_is_the_lowest_row_any_frame_reaches(self):
        frames = [walker(5, 12), walker(5, 12)]
        rect(frames[1], 5, 18, 3, 1, BOOT)   # one frame reaches a row lower
        self.assertEqual(motion_sheet.ground_row(frames), 18)

    def test_planted_feet_keep_their_columns_and_sliding_feet_do_not(self):
        planted = [walker(5, 12), walker(5, 12), walker(5, 12)]
        sliding = [walker(4, 11), walker(5, 12), walker(6, 13)]
        self.assertEqual(motion_sheet.feet(planted), [[(5, 7), (12, 14)]] * 3)
        self.assertEqual(motion_sheet.feet(sliding), [[(4, 6), (11, 13)], [(5, 7), (12, 14)], [(6, 8), (13, 15)]])

    def test_a_frame_whose_feet_leave_the_ground_has_none_there(self):
        up = blank()
        rect(up, 6, 2, 8, 10, BODY)          # the whole figure four rows higher, no boots
        self.assertEqual(motion_sheet.feet([walker(5, 12), up]), [[(5, 7), (12, 14)], []])


class Sheet(unittest.TestCase):
    def test_the_sheet_holds_every_frame_enlarged_with_its_change_and_the_feet(self):
        frames = [walker(5, 12), walker(7, 12), walker(5, 12)]
        sheet, layout = motion_sheet.render(frames, scale=3, loop=True)
        self.assertEqual(len(layout["frames"]), 3)
        self.assertEqual(len(layout["changes"]), 3)
        x, y = layout["frames"][1]
        # The body's top-left pixel (6, 4) of frame 1, three times enlarged.
        for dx in range(3):
            for dy in range(3):
                self.assertEqual(sheet.get(x + 6 * 3 + dx, y + 4 * 3 + dy), BODY)
        cx, cy = layout["changes"][1]
        self.assertEqual(sheet.get(cx + 8 * 3, cy + 15 * 3), motion_sheet.COLOURS[motion_sheet.NEW])
        self.assertEqual(sheet.get(cx + 5 * 3, cy + 15 * 3), motion_sheet.COLOURS[motion_sheet.GONE])
        fx, fy, bar = layout["feet"]
        # Frame 0's left boot (columns 5 to 7) is drawn in the feet plot's first bar.
        self.assertEqual(sheet.get(fx + 5 * 3, fy), motion_sheet.FOOT)
        self.assertNotEqual(sheet.get(fx + 9 * 3, fy), motion_sheet.FOOT)
        # Frame 1's is two columns on, in the second bar.
        self.assertEqual(sheet.get(fx + 9 * 3, fy + bar), motion_sheet.FOOT)

    def test_without_a_loop_the_first_frame_has_no_change_to_show(self):
        frames = [walker(5, 12), walker(7, 12)]
        _, layout = motion_sheet.render(frames, scale=2, loop=False)
        self.assertIsNone(layout["changes"][0])
        self.assertIsNotNone(layout["changes"][1])

    def test_one_frame_is_not_an_animation(self):
        with self.assertRaises(ValueError):
            motion_sheet.render([walker(5, 12)], scale=2, loop=True)


class CommandLine(unittest.TestCase):
    def test_a_strip_becomes_a_sheet_and_the_feet_are_printed(self):
        strip = Image(60, 20, [CLEAR] * (60 * 20))
        for i, f in enumerate([walker(5, 12), walker(7, 12), walker(5, 12)]):
            for y in range(20):
                for x in range(20):
                    strip.px[y * 60 + i * 20 + x] = f.get(x, y)
        with tempfile.TemporaryDirectory() as d:
            src, out = os.path.join(d, "walk.png"), os.path.join(d, "walk_motion.png")
            motion_sheet.write_png(src, strip)
            lines = []
            code = motion_sheet.main([src, "--grid", "3x1", "--out", out, "--scale", "2"], print_fn=lines.append)
            self.assertEqual(code, 0)
            sheet = read_png(out)
        self.assertGreater(sheet.w, 3 * 20 * 2)
        text = "\n".join(lines)
        self.assertIn("F1", text)
        self.assertIn("5-7, 12-14", text)      # frame 0's feet
        self.assertIn("7-9, 12-14", text)      # frame 1's


if __name__ == "__main__":
    unittest.main()
