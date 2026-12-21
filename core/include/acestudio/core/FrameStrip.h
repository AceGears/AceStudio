#pragma once
// Generated frames to a sprite strip.
//
// An image model draws one frame per picture: a figure somewhere on a large
// canvas with a flat background, at whatever size and place it chose. To play
// as an animation the frames must come off their background, be brought to
// one scale, and be aligned so that the feet stay on one line and the body
// does not jump. This module does that without AI:
//
//   cutBackground  cuts a subject off a flat background. It keeps outlines
//                  that are close to the background colour, does not leak
//                  through hairline gaps, and counts the patches of the
//                  background colour that it left inside the subject.
//   reduceArea     area-average reduction with a hard alpha edge.
//   buildStrip     figures -> one scale, one ground line, one cell size.
//   framesToStrip  the three together, for pictures as they were generated.
//   cutOut         one picture: cut, trimmed to its subject, reduced.
//
// The rules and their numbers come from 198 generated pictures (characters
// on black, props on grey) that were cut by hand-written scripts first; see
// docs/research/frames-to-strip-2026-12.md.

#include "acestudio/core/Document.h"
#include "acestudio/core/Image.h"
#include "acestudio/core/Result.h"
#include "acestudio/core/SpriteMotion.h"

#include <filesystem>
#include <string>
#include <vector>

namespace acestudio::frames {

struct CutOptions {
    // The largest channel difference from the background colour that still
    // counts as background. 0 = measured from the border (the background's
    // own noise), which keeps outlines and shading that are close to the
    // background colour. A larger value cuts further into soft edges and
    // pale shadows, and on a black background it eats dark outlines.
    int tolerance = 0;
    // The background is a key colour that the subject does not contain:
    // every patch of it is cut out, also the ones the border does not reach
    // (between fence rails, under a roof). Off, such patches stay, because a
    // black shirt on a black background is the same colour as a gap.
    bool key = false;
    // With `key`: the smallest enclosed patch that is cut out, in pixels.
    // 0 = the picture's area / 16384, at least 4.
    int minHoleArea = 0;
    // Without `key`: the background is followed only through openings wider
    // than 2 * gap pixels, so that a hairline gap in an outline does not
    // drain what lies behind it.
    int gap = 2;
    // Soft edge: up to this many pixels at the cut-out's edge are removed
    // when they are within 24 of the background colour. That is the rim a
    // generator blends between subject and background, which shows as a pale
    // halo. kAutoEdge: 2 px when the picture has such a rim (40% or more of
    // the subject's boundary is that close to the background) and the
    // background is not dark; otherwise nothing. On a dark background the
    // rim is dark and reads as outline, and real outlines are as close to
    // the background as a rim is.
    static constexpr int kAutoEdge = -1;
    int edge = kAutoEdge;
    // Detached pieces smaller than this share of the largest piece are
    // specks and are dropped (measured: real parts 0.39% and more, specks
    // 0.18% and less).
    double speckShare = 1.0 / 400.0;
    // Keep only the largest piece.
    bool largestOnly = false;
    // Remove a shadow drawn onto the background: a patch that is a darker
    // shade of the background's own colour (down to 70% of it), borders the
    // background directly and is at least 0.3% of the subject. Off, it is
    // left in and counted. Not looked for on a dark background, where
    // nothing is darker. A grey rock without an outline on a grey
    // background fits the same description: look before using it.
    bool shadow = false;
};

struct CutResult {
    Image image;                       // the source's size; the background is transparent
    // A tenth or more of the source's border was transparent: it was cut
    // out before, and is returned as it was.
    bool alreadyTransparent = false;
    Rgba8 background;                  // the background colour found
    int tolerance = 0;                 // the tolerance used
    int pieces = 0;                    // pieces kept
    int specksRemoved = 0;             // pieces dropped
    // Patches of the background colour inside the subject: left in (without
    // `key`) or cut out (with it).
    int enclosedPatches = 0;
    int enclosedPixels = 0;
    // What looks like a drawn shadow (see CutOptions::shadow): left in, or
    // removed when asked.
    int shadowPixels = 0;
    IntRect bounds;                    // opaque bounds of the result
    // The subject reaches the picture's edge: it may be cut off there, or
    // the picture is a scene and not a subject on a plain background.
    bool touchesEdge = false;
};

// Errors when the picture has no flat background around it (less than half
// of its border is one colour) or nothing but background.
Result<CutResult> cutBackground(const Image& src, const CutOptions& opt = {});

// Area-average reduction to an exact size (not larger than the source).
// Colours are averaged over the opaque pixels only, so a transparent
// background does not tint the edge; a result pixel is opaque when at least
// half of its area was. Alpha is 0 or 255.
Result<Image> reduceArea(const Image& src, int width, int height);

enum class Anchor { Head, Centre };

// From where the figure is seen. It decides how a walk's legs are checked:
// from the front (or the back) the two steps are mirror images of each other,
// from the side they are not. Auto is an option only (find out), Undecided a
// result only.
enum class View { Auto, Front, Side, Undecided };

struct StripOptions {
    // The height in pixels that the reference figure is reduced to; 0 = the
    // figures keep their size. Figures are never enlarged.
    int height = 0;
    // The frame (0-based) whose figure sets the scale for all frames;
    // -1 = the median height of the figures.
    int scaleFrom = -1;
    // Every figure is scaled to `height` on its own (frames that were drawn
    // at different sizes).
    bool fitEach = false;
    // What stays in one column: the head (the middle of the top 42% of the
    // figure; a walk), or the middle of the whole figure (a run leans).
    Anchor anchor = Anchor::Head;
    // The cell; 0 = the smallest that holds every frame with `margin`
    // pixels around it.
    int cellWidth = 0, cellHeight = 0;
    int margin = 1;
    bool mirror = false;               // flip every frame left to right
    // With the head as the anchor: each frame is moved up to two pixels
    // sideways to where its head best matches the first frame's, when that
    // is a clear gain (a quarter fewer differing pixels, and three points of
    // the head). A redrawn outline differs from picture to picture, and its
    // middle with it: on the hero's walk south the head sat one pixel aside
    // in three of seven frames.
    bool steadyHead = true;
    // The frames are half a cycle: the other half is added as their mirror
    // images about the anchor, in the same order. For a walk or run seen from
    // the front or the back, whose second step mirrors the first; an image
    // model asked for both steps tends to draw the same leg twice. What the
    // figure has on one side only changes sides with every step.
    bool mirrorHalf = false;
    // All frames share one palette of this many colours; 0 = colours as they are.
    int colors = 0;
    int frameMs = 100;
    std::string name = "frames";
    bool loops = true;
    // Auto: told from the head (the top 42% of the figure), over all frames:
    // Front when at least 60% of it is alike left and right, Side when at
    // most 48% is. Measured on nine strips of generated pictures of two
    // characters: five front and back views gave 52 to 92%, four side views
    // 41 to 46%. Between the two it stays Undecided (two of the five did),
    // the legs are not compared, and a walk's strip says so in its notes.
    View view = View::Auto;
};

struct StripFrame {
    IntRect source;                    // the figure's bounds in its picture
    double scale = 1.0;                // strip pixels per source pixel
    int width = 0, height = 0;         // the figure's size in the strip
    int x = 0, y = 0;                  // its top-left corner in the cell
    // What the cut found (framesToStrip only; see CutResult).
    Rgba8 background;
    int tolerance = 0;
    int specksRemoved = 0;
    int enclosedPatches = 0;
    int enclosedPixels = 0;
    int shadowPixels = 0;
    bool alreadyTransparent = false;
    bool touchesEdge = false;
    // The frame (from 0) that this one is the mirror image of (StripOptions::
    // mirrorHalf); -1 = a picture of its own.
    int mirrorOf = -1;
    // Pixels the frame was moved to the right (negative: to the left) to hold
    // its head where the first frame's is (StripOptions::steadyHead).
    int steadied = 0;
};

struct StripResult {
    motion::Clip clip;                 // one cell per frame
    int cellWidth = 0, cellHeight = 0;
    int groundRow = 0;                 // the row the feet stand on
    int anchorColumn = 0;              // the column the head (or the middle) sits on
    Anchor anchor = Anchor::Head;      // which of the two
    View view = View::Undecided;       // as told or as found; never Auto
    double headSymmetry = 0;           // the share of the head that is alike left and right (median of the frames)
    std::vector<StripFrame> frames;
    std::vector<std::string> notes;
};

// `figures`: frames with transparent backgrounds, of any sizes. What the
// figure is (clip.body) is taken from all frames: a body with two legs when
// any frame shows two feet. Errors when
// a frame is empty, an option names a frame that does not exist, a figure
// would have to be enlarged, or a figure does not fit the given cell.
Result<StripResult> buildStrip(const std::vector<Image>& figures, const StripOptions& opt = {});

// Pictures as generated (flat background, one figure each) to a strip: each
// is cut, then buildStrip. Notes say what the cut left inside the figures.
Result<StripResult> framesToStrip(const std::vector<Image>& pictures, const CutOptions& cut = {},
                                  const StripOptions& strip = {});

// The files a strip is saved as: <name>.png (the frames side by side),
// <name>.gif (to watch) and <name>.json (cell, ground row, anchor, what the
// cut found per picture, and the animation checks). `sources` names the
// pictures, in order. Existing files are replaced only when `overwrite` is
// set; `name` is a file name, not a path.
struct StripFiles {
    std::filesystem::path png, gif, json;
    std::string jsonText;
};
Result<StripFiles> writeStrip(const StripResult& strip, const std::filesystem::path& folder, const std::string& name,
                              const std::vector<std::string>& sources = {}, bool overwrite = false);

// A strip as frames of a document, under one tag. With no document it makes
// one the size of the strip's cell; otherwise the frames are appended to a
// copy of `onto`, whose canvas must be that cell. A character's strips (one
// per direction and motion, built with one cell) so become one project,
// which the sheet and engine exports take from there. With margin 0 the
// feet stand on the cell's bottom edge: the bottom-centre pivot those
// exports write.
Result<Document> stripOnDocument(const StripResult& strip, const std::string& tag, const Document* onto = nullptr);

// One picture: cut out, trimmed to its subject, and reduced to `height`
// pixels when one is given (never enlarged).
struct CutOut {
    Image image;                       // the subject alone
    CutResult cut;                     // what the cut found; its image is the whole picture, cut
    double scale = 1.0;                // result pixels per source pixel
    std::vector<std::string> notes;
};
Result<CutOut> cutOut(const Image& picture, const CutOptions& cut = {}, int height = 0);

} // namespace acestudio::frames
