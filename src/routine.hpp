#pragma once
#include "math.hpp"
#include <array>
#include <string_view>

namespace wd {
enum class Action;
enum class Site { None, Bed, Desk, Shelf, Basin, Shower, Exercise, Heater, Window, Clock, Wall, Door };
enum class Supply { None=-1, Soap, Toothpaste, Paper, Floss, Socks, Detergent, Cloth, Polish, Thread, Count };
enum class Object {
    None, Quilt, Pillow, Book, Letter, Photo, Notebook, Sketchbook, Puzzle, Primer, Paper, Box, Cloth,
    Brush, Floss, Comb, File, Sock, Cup, Tin, FootTub, Shoe, Broom, Mat, Cards, Harmonica, Phone,
    Signatures, Uniform, WateringCan, Proof, Dish, Patch, Mail, Crate, Lamp, Basket, RecordDeck, ChessSet
};
enum class Motion {
    None, Sleep, Nap, Awake, FeetUp, Tuck, Turn, Lift, Fold, Mattress, Eyes, Ears, Read, Aloud, Browse, Unfold,
    Inspect, Write, Scribble, Underline, Sketch, Puzzle, Study, Origami, Grid, Copy, Draft, List, Drawer, Stack, Count,
    Wipe, Brush, Floss, Comb, File, Sock, Laundry, ScrubBasin, Mirror, Rinse, Hang, Cool, Balm, Shower, Soak,
    Polish, Sweep, ScrubFloor, Warm, Walk, Stretch, Exercise, Push, Balance, Fingers, Breathe, WindowSit, Clouds,
    Clock, Shadow, Memory, Sew, Music, Hum, Talk, Chat, Phone, Alone, Reflect, Rehearse, Check, Shift, Vinyl, PlayChess, WaterPlant, WatchScreen
};
struct Routine {
    Site site{}; Motion motion{}; Object object{}; Supply supply=Supply::None; int level{};
    const char* evidence{};
};
struct RoutinePose {
    Site site{}; Object object{}; Motion motion{};
    Vec right{}, left{}, prop{}, gaze{}, bodyOffset{};
    float rightContact{}, leftContact{}, blend{}, progress{}, lean{}, seat{}, open{}, turn{}, rhythm{}, hipDrop{};
    float bed{}, cover{}, raiseFoot{}, jaw{}, propAngle{}, flow{};
};
struct Location {Vec feet{}, anchor{}; float heading{};};

const Routine& routine(Action a);
Location location(Site site);
int activityLevel(Action a);
Supply activitySupply(Action a);
std::string_view siteName(Site site);
RoutinePose routinePose(Action action,float progress,float seconds,bool awake);
RoutinePose workPose(Action action,float seconds,int choice,float gesture);
RoutinePose blendRoutine(RoutinePose a,RoutinePose b,float alpha);
}
