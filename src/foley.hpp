#pragma once
#include "sim.hpp"
namespace wd {
enum class Sound { None, Click, Paper, Latch, Step, Scuff, Swish, Hit, Block, Clack, Bell, Bite, Sip, Dish,
    Splash, Flush, Fabric, Brush, Broom, Pencil, Page, Stretch, Tool, Keys, Coins, Switch, Chime, Alarm,
    Television, Rewind, Forward, Seek, Count };
class Foley {
public:
    void trigger(Sound effect);
    float sample();
    void reset() { voices_={}; }
private:
    struct Voice {Sound effect{};int age{},length{};float phase{},filter{},pitch{};unsigned noise{};};
    std::array<Voice,12> voices_{};
    unsigned sequence_=141;
};
Sound eventSound(const Event& event);
Sound activitySound(Action action);
float tutorialMusic(double seconds);
}
