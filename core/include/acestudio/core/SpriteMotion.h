#pragma once
// Animating an existing sprite without AI.
//
// The sprite is split into parts measured from its silhouette (body, head,
// and the leg groups found at its feet), and each frame moves the parts with
// rigid transforms: leg swing about the hip, body bob, squash and stretch,
// lean, rotation. Pixels are sampled nearest-neighbour, so a frame contains
// only the sprite's own colours (the hurt flash is the one exception), and
// every frame of a clip is cropped to one shared box so the ground line stays
// put.
//
// The motion adapts to the subject: two feet walk, four feet trot in diagonal
// pairs, a footless blob hops, a flyer hovers, an object rocks. It is a quick
// and predictable starting point; for new poses (a turn, an arm swing drawn
// differently) the AI pipeline generates the frames instead.

#include "acestudio/core/Image.h"
#include "acestudio/core/Raster.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace acestudio::motion {

enum class Action {
    Idle, Walk, Run, Sprint, Jump, Fall, Land, Attack1, Attack2, Attack3, Dodge, Roll, Dash, Block, Hurt, Death,
    Cast, Swim, Fly, Flap, Climb, Sit, Sleep, Custom
};

struct ActionInfo {
    Action action;
    const char* key;
    const char* label;
    int frames;       // default frame count
    int frameMs;      // default frame duration
    bool loops;
};
const std::vector<ActionInfo>& actions();
const ActionInfo& actionInfo(Action a);
std::optional<Action> actionFromKey(std::string_view key);

// Swimmer: a footless, wider-than-tall body (a fish). Its idle, swim and dash
// bend the body with a wave that runs from the head to the tail instead of
// moving it rigidly.
enum class Body { Biped, Quadruped, Blob, Flyer, Object, Swimmer };
const char* toString(Body b);
std::optional<Body> bodyFromString(std::string_view s);

// How a swimmer swims (fish biology's body-caudal modes): how much of the
// body the wave runs through. Auto picks from the build (length over depth).
//  anguilliform:   the whole body undulates (eels, sea snakes, lampreys)
//  subcarangiform: the rear half bends (trout, carp, goldfish, most fish)
//  carangiform:    the rear third (deep, short fish: bream, perch, piranha)
//  thunniform:     a stiff body; only the narrow tail stalk and fin beat,
//                  fast (tuna, mackerel, sharks, dolphins)
enum class SwimStyle { Auto, Anguilliform, Subcarangiform, Carangiform, Thunniform };
const char* toString(SwimStyle s);
std::optional<SwimStyle> swimStyleFromString(std::string_view s);

// What the silhouette says about the subject.
struct Subject {
    Body body = Body::Object;
    IntRect bounds;              // opaque bounds in the sprite
    int legTop = -1;             // first row of the legs (sprite coordinates), -1 = no legs
    std::vector<std::pair<int, int>> feet;   // [x0, x1] column runs of the feet, left to right
    int footRow = -1;            // lowest row of the feet (above any ground shadow)
    int groundTop = -1;          // first row of a ground shadow / base line, -1 = none
    bool headLeft = false;       // swimmers: the head is on the left (the sprite faces left)
    // Bipeds seen from the front: the legs touch, so they were split at the
    // middle; a walk lifts them in turn instead of swinging them.
    bool frontView = false;
    // Arms: the parts of the upper body beside the legs (shoulder to hand).
    // A walk swings them against the legs.
    std::vector<IntRect> arms;
    // Where each arm turns (its shoulder), same order as `arms`; missing
    // entries turn about the middle of the box's top edge.
    std::vector<std::pair<double, double>> armShoulders;
    // Lowest row of each foot (same order as `feet`). In a three-quarter view
    // the far foot stands a row or two higher: each foot keeps its own ground.
    std::vector<int> footBottoms;
    // Which way a footed body faces, from where its toes point: +1 right,
    // -1 left, 0 unknown or seen from the front. A walk moves forward.
    int facing = 0;
};
Subject analyzeSubject(const Image& sprite);

// Custom motion: each value is the peak of a sine over the cycle.
struct CustomMotion {
    double bob = 0.05;          // up/down, fraction of the height
    double sway = 0.0;          // side to side, fraction of the width
    double squash = 0.05;       // vertical squash and stretch
    double tilt = 0.0;          // rotation, radians
    double legSwing = 0.3;      // radians
};

struct Options {
    Action action = Action::Idle;
    int frames = 0;             // 0 = the action's default
    double amount = 1.0;        // scales every movement (0.25..2)
    std::optional<Body> body;   // overrides the measured body
    SwimStyle swim = SwimStyle::Auto;   // swimmers only
    bool faceLeft = false;      // mirror the result
    // Wing flap: everything above this line (fraction of the sprite's height
    // from the top) is a wing that folds about the line.
    double wingLine = 0.45;
    // ... and between these fractions of the width, so a head or tail that
    // rises above the line can be left out.
    double wingFrom = 0.0, wingTo = 1.0;
    // Or exactly the pixels set here (same size as the sprite, e.g. a
    // selection): the wings fold about the wing line, everything else stays.
    Mask wingMask;
    CustomMotion custom;
};

struct Clip {
    std::string name;
    std::vector<Image> frames;
    std::vector<int> durations;  // ms
    bool loops = true;
    Body body = Body::Object;
    // Rows between the lowest and the highest standing foot (three-quarter
    // views): the ground check allows the lowest row to rise by this much.
    int footStagger = 0;
    // Part rig: times two overlapping parts swapped depth from one frame to
    // the next (one pops through the other). 0 for clips not made by the rig.
    int depthPops = 0;
    // A biped seen from the front or back: its two steps mirror each other.
    bool frontView = false;
    // Every frame is a drawing of its own (generated or drawn poses), not
    // one drawing whose pixels were moved: no pixel of one frame need equal
    // a pixel of another, so the checks compare shapes instead of colours.
    bool redrawn = false;
};

// Animates a sprite (transparent background expected). Errors when the
// sprite has no opaque pixels.
Result<Clip> animate(const Image& sprite, const Options& opt);

// Several actions at once, all cropped to one shared frame size so the clips
// line up in a sprite sheet.
Result<std::vector<Clip>> animatePack(const Image& sprite, const std::vector<Action>& actions, const Options& base);

// Which way a side-view sprite faces, for swimmers: the narrow tail stalk is
// nearer the tail end (falls back to the side holding less of the body).
// False (right) when it cannot tell.
bool spriteFacesLeft(const Image& sprite);

// Rotates a pixel-art sprite clockwise by `radians` about its centre without
// blurring or adding colours (RotSprite: Scale2x up 8x, rotate, sample back
// down). Large sprites (over 256 px) use a plain nearest-neighbour rotation.
// The result is the whole rotated canvas (not cropped), so frames of one
// size rotated by one angle stay aligned.
Image rotateSprite(const Image& sprite, double radians);

// Automatic checks of a clip: pixel-count drift (parts lost or doubled),
// frame-to-frame jumps, the loop seam, one-frame flicker, mirrored frames,
// parts popping through each other, feet that leave the ground during a
// walk, legs that only slide or barely move, a walk that steps with one leg
// twice, and frames that repeat the frame before them.
struct ClipCheck {
    double maxAreaChange = 0;   // largest relative change of opaque area vs frame 0
    double minNeighbourIoU = 1; // lowest silhouette overlap of consecutive frames
    double loopIoU = 1;         // last frame vs first (looping clips)
    // Pixels that change for a single frame and change back (flicker), as a
    // share of the sprite's area, worst frame.
    double flicker = 0;
    // Walk, run and idle cycles of bodies with feet: frames in which no foot
    // touches the ground line.
    int floatingFrames = 0;
    // Consecutive frames that are left-right mirrors of each other: the
    // sprite flips instead of moving.
    int mirrorFlips = 0;
    // Walk, run and sprint of a biped at least 96 px tall: every foot is the
    // same drawing in every frame, only moved (no step poses). Smaller
    // sprites are not judged: a few pixels of leg cannot show a pose.
    bool legsOnlySlide = false;
    // Walk, run and sprint of a biped at least 32 px tall: the largest share
    // of the leg area (the lowest 30% of the figure) whose outline differs
    // between any two frames. Hand-drawn walks measured 0.37 to 0.58; under
    // 0.30 the legs barely move and the walk reads as a bob or a slide.
    double legChange = 1;
    bool legsBarelyMove = false;
    // Front views: pairs of frames half a cycle apart in which the same leg
    // steps (the walk limps).
    int sameLegSteps = 0;
    // Frames (counted from 0) that repeat the frame before them, so that the
    // motion pauses. Among separate drawings (Clip::redrawn, whatever the
    // action): a frame of which 4% or less differs; this is an issue.
    // Measured on eight strips of generated pictures: the four repeated
    // pictures changed 1 to 2% of the figure, every other step 9% and more.
    // In a walk, run or sprint moved by the rig: a frame equal to the one
    // before; counted here and not an issue (small sprites move by whole
    // pixels, and the 21 px test knight's walk has two such frames).
    // In a loop the first frame is compared with the last.
    std::vector<int> heldFrames;
    std::vector<std::string> issues;
};
ClipCheck checkClip(const Clip& clip);

// What to do when a walk, run or sprint made by the rig does not step (legs
// that barely move or only slide): the rig moves the pixels of one drawing
// and cannot draw a step, so the clip should not be handed over as if it
// were fine. Empty when the clip steps. One text for the app, the command
// line and scripts.
std::string stepAdvice(const Clip& clip, const ClipCheck& check);

} // namespace acestudio::motion
