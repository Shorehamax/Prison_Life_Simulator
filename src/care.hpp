#pragma once
#include "math.hpp"
#include <string_view>

namespace wd {
enum class Action;

inline constexpr Vec mealStation{.70f,0,.085f};
inline constexpr Vec basinStation{-2.265f,0,1.47f};
inline constexpr Vec toiletStation{-2.30f,0,2.29f};
inline constexpr Vec wardrobeStation{-2.325f,0,-2.08f};
inline constexpr Vec diningTray{1.195f,.935f,.083f};
inline constexpr Vec basinOutlet{-2.844f,1.017f,1.408f};
inline constexpr Vec basinHandle{-2.759f,1.033f,1.255f};
inline constexpr Vec washclothHook{-2.725f,1.035f,1.018f};
inline constexpr Vec toiletBowl{-2.820f,0,2.29f};
inline constexpr Vec flushHandle{-2.689f,.795f,2.16f};
inline constexpr Vec cabinetHinge{-2.566f,.437f,-2.365f};
inline constexpr Vec foldedShirt{-2.810f,.93f,-2.08f};
inline constexpr Vec laundryHamper{-2.87f,.52f,-1.58f};
inline constexpr int bitesPerMeal=4;

enum class Fixture { None, Dining, Washbasin, Toilet, Wardrobe };
struct Station { Fixture fixture{}; Vec approach{}, look{}; float facing{}; };
struct CarePose {
    Fixture fixture{};
    Vec rightHand{}, leftHand{}, object{}, objectTip{}, gaze{};
    float progress{}, rightWeight{}, leftWeight{}, lean{}, sit{}, seatBack{}, seatHeight=.65f;
    float water{}, tap{}, flush{}, screen{}, jaw{}, hinge{}, clothSpread{}, chair{};
    int garment=-1, priorOutfit=-1;
    float mouthFollow{};
    bool propVisible{}, underlayer{};
};

Station stationFor(Action a);
std::string_view careBeat(Action action,float progress);
bool tableMeal(Action action);
CarePose choreograph(Action action,float progress,int portions,int garment);
Vec tapGrip(float openness);
Vec cabinetGrip(float openness);
Vec flushGrip(float pressed);
Vec mealPiece(int index);
CarePose blendCare(CarePose from,CarePose to,float alpha);
}
