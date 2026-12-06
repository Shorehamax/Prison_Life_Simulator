#include "foley.hpp"
#include <algorithm>
#include <cmath>
namespace wd {
namespace {
constexpr int rate=22050;
struct Patch {float ms,from,to,noise,filter,level;int taps;};
constexpr std::array<Patch,int(Sound::Count)> patches{{
    {},{40,1040,530,.20,.70,.13,1},{235,240,140,.96,.52,.14,3},{135,620,190,.38,.7,.20,2},
    {150,102,43,.63,.15,.29,1},{190,240,75,.94,.23,.17,2},{170,760,160,.94,.57,.20,1},
    {210,170,41,.48,.40,.34,1},{160,890,282,.39,.63,.23,2},{93,1470,710,.19,.70,.17,2},
    {540,820,810,.015,.6,.14,1},{155,790,155,.88,.82,.19,3},{235,310,630,.35,.24,.16,2},
    {240,1540,1110,.18,.6,.16,2},{340,620,210,.89,.31,.17,3},{900,420,83,.94,.14,.23,1},
    {210,180,70,.98,.30,.14,2},{200,850,515,.97,.76,.12,4},{360,280,96,.96,.36,.15,2},
    {170,1510,580,.86,.85,.10,3},{205,445,160,.94,.57,.15,2},{260,155,105,.46,.13,.11,2},
    {230,725,177,.5,.6,.21,3},{210,1920,1130,.27,.75,.16,3},{250,2580,1340,.13,.76,.16,3},
    {70,1140,370,.33,.53,.16,2},{440,655,1010,.012,.55,.15,2},{530,525,1060,.04,.50,.18,2},
    {370,145,715,.65,.45,.14,1},{270,1700,310,.32,.52,.14,5},{250,340,1720,.27,.55,.14,5},{65,640,1140,.44,.57,.11,2}
}};
}
void Foley::trigger(Sound effect) {
    if(effect<=Sound::None || effect>=Sound::Count) return;
    auto slot=std::find_if(voices_.begin(),voices_.end(),[](const Voice& v){return v.age>=v.length;});
    if(slot==voices_.end()) slot=std::min_element(voices_.begin(),voices_.end(),[](const Voice& a,const Voice& b){return a.length-a.age<b.length-b.age;});
    sequence_=sequence_*1664525u+1013904223u;
    *slot={effect,0,int(patches[int(effect)].ms*(rate/1000.f)),0,0,.94f+.12f*((sequence_>>16)%201)/200.f,sequence_};
}
float Foley::sample() {
    float mixdown=0;
    for(auto& v:voices_) {
        if(v.age>=v.length) continue;
        const auto& p=patches[int(v.effect)];
        float t=float(v.age++)/v.length, tail=1.f-t;
        v.noise=v.noise*1664525u+1013904223u;
        float white=float(v.noise>>16)/32768.f-1.f;
        v.filter+=p.filter*(white-v.filter);
        float hz=(p.to+(p.from-p.to)*tail*tail)*v.pitch;
        v.phase+=2*pi*hz/rate;if(v.phase>2*pi) v.phase-=2*pi;
        float tap=t*p.taps;tap-=std::floor(tap);
        float envelope=std::min(tap*45.f,1.f)*(1-tap)*(1-tap)*tail;
        float note=.78f*std::sin(v.phase)+.22f*std::sin(v.phase*2.71f);
        mixdown+=p.level*envelope*(p.noise*v.filter+(1-p.noise)*note);
    }
    return mixdown;
}
Sound activitySound(Action a) {
    using A=Action;using S=Sound;
    if(a==A::Count) return S::None;
    if(drinkAction(a)) return S::Sip;
    switch(a) {
        case A::Meal:case A::Fruit:case A::Oats:return S::Bite;
        case A::Soup:case A::RinseCup:return S::Dish;
        case A::Sleep:case A::Nap:case A::Clothes:case A::Laundry:case A::Socks:case A::Mend:case A::Bedding:case A::HangTowel:return S::Fabric;
        case A::Wash:case A::Shower:case A::Hands:case A::Basin:case A::FootSoak:return S::Splash;
        case A::Brush:case A::Floss:case A::Comb:case A::CleanMirror:return S::Brush;
        case A::Sweep:case A::WipeDesk:case A::ScrubFloor:return S::Broom;
        case A::Read:case A::ReadAloud:case A::Study:case A::Magazines:return S::Page;
        case A::Draw:case A::Diary:case A::Letter:case A::MakeCalendar:case A::CopyPoem:case A::PracticeLetter:return S::Pencil;
        case A::Walk:case A::Shoes:return S::Step;
        case A::Stretch:case A::Exercise:case A::WallPush:case A::Balance:return S::Stretch;
        case A::Chess:case A::Puzzle:return S::Clack;
        case A::Origami:case A::Plan:case A::Sort:return S::Paper;
        case A::Toilet:return S::Latch;
        case A::Television:case A::RadioOn:case A::RadioOff:return S::Television;
        case A::WindowOpen:case A::WindowClose:return S::Latch;
        default:return isSwitchAction(a) ? S::Switch : isJob(a) ? S::Tool : S::None;
    }
}
Sound eventSound(const Event& e) {
    using K=Kind;using S=Sound;
    switch(e.kind) {
        case K::MealBite:case K::AteFood:return S::Bite;
        case K::MealServed:case K::TrayCollected:case K::FoodServed:return S::Dish;
        case K::FaceRinsed:case K::TapOpened:case K::HandsWashed:return S::Splash;
        case K::ToiletFlushed:return S::Flush;
        case K::TowelUsed:case K::ShirtFetched:case K::ShirtStowed:case K::LaundryBack:case K::LaundryOut:return S::Fabric;
        case K::RoutineArrival:case K::CareArrival:case K::Completed:return activitySound(e.action);
        case K::Arrived:case K::Departed:case K::ShopEntered:case K::EnteredCommon:case K::EnteredDining:return S::Latch;
        case K::ShiftDeparture:case K::ShiftReturn:case K::IsolationEnded:return S::Keys;
        case K::Purchase:case K::TradeItem:case K::PersonalExchange:case K::ShiftPay:case K::WagesPaid:case K::FoodBought:return S::Coins;
        case K::RegistrationVisit:case K::Called:return S::Bell;
        case K::WorkSubmitted:case K::PostedLetter:case K::RegistrationCollected:case K::DailyNotice:return S::Paper;
        case K::CellImproved:case K::JobPractice:return S::Tool;
        case K::TheftCaught:case K::CustodyObserved:return S::Alarm;
        case K::SocialConfrontation:return S::Scuff;
        case K::TierUnlocked:case K::Released:case K::Escaped:return S::Chime;
        default:return S::None;
    }
}
float tutorialMusic(double seconds) {
    if(seconds<0) return 0;
    constexpr std::array melody{261.63,329.63,392.,440.,392.,329.63,293.66,349.23,293.66,349.23,440.,523.25,493.88,392.,349.23,293.66};
    constexpr std::array bass{130.81,110.,146.83,98.};
    const double beat=seconds*2.6;
    const int note=int(beat),bar=note/8;
    const double age=(beat-note)/2.6,pulse=age*2*pi*melody[(note+2*((bar/4)%2))%16];
    double lead=(std::sin(pulse)+.19*std::sin(pulse*2))*std::exp(-age*9)*std::min(1.,age*100.);
    double lowAge=std::fmod(seconds,2./2.6);
    double low=std::sin(2*pi*bass[bar%4]*lowAge)*std::exp(-lowAge*5)*std::min(1.,lowAge*80.);
    return float(.052*lead+.043*low);
}
}
