#pragma once
#include "math.hpp"
#include <cstdint>
#include <optional>
#include <vector>

namespace wd {
enum Layer : unsigned { Structure=1, Furnishing=2, Prop=4, Person=8 };
struct Bounds { Vec center, half; unsigned layer = Furnishing; };
enum class Shape { Box, Sphere };
struct Body {
    Vec center, half, velocity{};
    float inverseMass=0, friction=.65f, restitution=.1f;
    unsigned layer=Structure, mask=~0u;
    Shape shape=Shape::Box;
    float quietTime{};
    bool asleep{};
};
struct Hinge {
    float angle{}, speed{}, minimum{}, maximum{1.09f};
    void step(float target,float dt);
};
class Physics {
public:
    std::vector<Body> bodies;
    void step(float dt);
    void hold(std::size_t id,Vec center);
    void release(std::size_t id,Vec velocity={});
};
inline constexpr Vec cupRest{1.27f,1.035f,.16f};
inline constexpr Vec residentHome{.58f,0,.11f};
inline constexpr Vec bedside{-.89f,0,-.39f};
inline constexpr Vec exitDoor{2.55f,0,-2.51f};
const std::vector<Bounds>& furniture(bool fixtures=false);
Physics roomPhysics(bool fixtures=false);
bool clearWalk(Vec from,Vec to,bool fixtures=false);
std::vector<Vec> walkingRoute(Vec from,Vec to,bool fixtures=false);
Vec walkStep(Vec from,Vec goal,float distance);
}
