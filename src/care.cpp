#include "care.hpp"
#include "sim.hpp"
#include <initializer_list>

namespace wd {
namespace {
using A=Action;
Vec track(float t,std::initializer_list<std::pair<float,Vec>> keys) {
    auto first=keys.begin();
    auto last=first++;
    for(;first!=keys.end();++first) {
        if(t<=first->first) {
            const float ease=smooth((t-last->first)/(first->first-last->first));
            return last->second+(first->second-last->second)*ease;
        }
        last=first;
    }
    return last->second;
}
float ramp(float t,float a,float b) {return smooth((t-a)/(b-a));}
float span(float t,float a,float b,float c,float d) {return ramp(t,a,b)*(1-ramp(t,c,d));}
}
bool tableMeal(Action a) { return a==A::Meal || a==A::Oats || a==A::Fruit; }
Station stationFor(Action a) {
    switch(a) {
        case A::Meal: case A::Fruit: case A::Oats: return {Fixture::Dining,mealStation,diningTray,pi/2};
        case A::Wash: case A::Hands: return {Fixture::Washbasin,basinStation,basinOutlet,-pi/2};
        case A::Toilet: return {Fixture::Toilet,toiletStation,toiletBowl+Vec{0,.46f,0},pi/2};
        case A::Clothes: return {Fixture::Wardrobe,wardrobeStation,foldedShirt,-pi/2};
        default: return {};
    }
}
std::string_view careBeat(Action action,float t) {
    switch(stationFor(action).fixture) {
        case Fixture::Dining:
            if(action==A::Fruit) return t<.24f ? "Picking up the apple" : t<.84f ? "Eating the apple" : "Putting the apple core down";
            return t<.24f ? "Pulling out the stool" : t<.84f ? "Eating at the table" : "Putting down the spoon";
        case Fixture::Washbasin:
            if(t<.21f) return "Turning on the tap";
            if(t<.66f) return action==A::Hands ? "Rubbing and rinsing his hands" : "Washing his face";
            return t<.89f ? "Drying with the towel" : "Hanging up the towel";
        case Fixture::Toilet: return t<.26f ? "Getting settled" : t<.67f ? "Using the toilet" : t<.88f ? "Getting up and flushing" : "Leaving the toilet";
        case Fixture::Wardrobe: return t<.36f ? "Taking a clean shirt from the cabinet" : t<.78f ? "Changing shirts" : "Putting the old shirt in the hamper";
        default: return {};
    }
}
Vec tapGrip(float openness) {
    return basinHandle+Vec{.051f,.040f*std::cos(openness*pi*.5f),.042f*openness};
}
Vec cabinetGrip(float openness) {
    return cabinetHinge+yaw({.044f,.083f,.48f},-1.21f*openness);
}
Vec flushGrip(float pressed) {
    return flushHandle+Vec{.015f,-.027f*pressed,.028f};
}
Vec mealPiece(int index) {
    return diningTray+Vec{(index%2-.5f)*.081f,.066f,.023f+(index/2-.5f)*.073f};
}
CarePose choreograph(Action a,float t,int portions,int garment) {
    CarePose v;
    auto station=stationFor(a);
    v.fixture=station.fixture;
    v.progress=t;
    v.gaze=station.look;
    const auto local=[&](Vec p){return station.approach+yaw(p,station.facing);};
    switch(v.fixture) {
        case Fixture::Dining: {
            v.chair=span(t,.03f,.17f,.925f,.998f);
            v.sit=span(t,.105f,.215f,.85f,.975f);
            v.seatBack=.12f; v.seatHeight=.565f;
            v.lean=.155f*span(t,.19f,.29f,.81f,.96f);
            const float cycle=saturate((t-.27f)/.54f)*bitesPerMeal;
            const float step=cycle-std::floor(cycle);
            const float lift=span(step,.07f,.39f,.58f,.90f);
            const Vec scoop=mealPiece(std::clamp(int(cycle),0,bitesPerMeal-1))+Vec{0,.009f,0};
            const Vec rest=diningTray+Vec{.006f,.023f,-.183f};
            const Vec lip=local({.025f,1.135f,.175f});
            const bool apple=a==A::Fruit;
            Vec spoon=t<.27f ? lerp(rest,scoop,ramp(t,.20f,.27f)) : lerp(scoop,lip,lift);
            if(t>.81f) spoon=lerp(scoop,rest,ramp(t,.81f,.91f));
            v.objectTip=spoon;
            const float turn=pi*lift;
            const Vec stem=yaw({.127f*std::sin(turn),mix(.012f,-.043f,lift),-.145f*std::cos(turn)},station.facing);
            v.object=spoon+stem;
            if(apple) {
                const Vec appleRest=diningTray+Vec{0,.095f,.02f};
                const Vec appleMid=local({.075f,1.108f,.27f});
                v.objectTip=lerp(appleRest,lerp(appleMid,lip,lift*.87f),span(t,.24f,.30f,.82f,.92f));
                v.object=v.objectTip+Vec{.033f,-.033f,-.018f};
            }
            const Vec pull=diningTray+Vec{-.69f,-.45f,-.13f};
            v.rightHand=lerp(pull,v.object,ramp(t,.155f,.24f));
            if(t>.925f) v.rightHand=lerp(v.rightHand,pull,ramp(t,.925f,.973f));
            v.leftHand=diningTray+Vec{-.183f,.037f,.151f};
            v.leftWeight=span(t,.15f,.245f,.87f,.955f);
            v.rightWeight=span(t,.053f,.12f,.90f,.976f);
            v.propVisible=t>=.235f && t<=.91f;
            v.mouthFollow=apple ? lift*.55f : lift;
            v.jaw=portions>0 ? span(step,.41f,.48f,.65f,.92f)*.65f : 0;
            v.gaze=lerp(scoop,lip,lift*.42f);
            break;
        }
        case Fixture::Washbasin: {
            v.lean=.27f*span(t,.13f,.29f,.56f,.72f);
            v.tap=span(t,.10f,.17f,.60f,.665f);
            v.water=v.tap;
            const float wet=saturate((t-.21f)/.34f)*2;
            const float handsToFace=span(wet-std::floor(wet),.22f,.47f,.65f,.94f);
            const float wipe=std::sin((t-.68f)*78.f);
            const Vec pool=basinOutlet+Vec{.084f,-.117f,.061f};
            const Vec rightCheek=local({.08f,1.443f,.395f});
            const Vec leftCheek=local({-.08f,1.443f,.395f});
            v.rightHand=track(t,{{0.f,local({.24f,.8f,.13f})},{.12f,basinHandle},{.18f,basinHandle},{.24f,pool},
                {.55f,pool},{.608f,basinHandle},{.66f,basinHandle},{.705f,washclothHook},{.76f,local({.025f,1.425f,.25f})},
                {.85f,local({.025f,1.425f,.25f})},{.94f,washclothHook}});
            if((t>=.119f && t<=.177f) || (t>=.608f && t<=.66f)) v.rightHand=tapGrip(v.tap);
            if(t>=.24f && t<=.55f) v.rightHand=lerp(pool,rightCheek,handsToFace);
            if(t>.76f && t<.85f) v.rightHand.z+=wipe*.069f;
            v.leftHand=lerp(pool+Vec{0,0,.105f},leftCheek,handsToFace);
            v.leftWeight=span(t,.18f,.25f,.55f,.65f);
            v.rightWeight=span(t,.03f,.102f,.945f,.996f);
            if(a==A::Hands && t>=.24f && t<.59f) {
                const Vec rub=pool+Vec{.010f,.018f,0};
                v.rightHand=rub+Vec{.048f,.022f,.029f*std::sin(t*95.f)};
                v.leftHand=rub+Vec{-.024f,-.010f,.032f*std::cos(t*95.f)};
            }
            if(a==A::Hands && t>=.705f && t<.935f) {
                const auto drying=pool+Vec{.13f,.11f,-.10f};
                const float fold=span(t,.705f,.76f,.86f,.935f);
                v.rightHand=lerp(washclothHook,drying+Vec{0,.025f,wipe*.04f},fold);
                v.leftHand=drying+Vec{0,0,.045f};
                v.leftWeight=fold*.9f;
            }
            v.object=v.rightHand;
            v.propVisible=t>.707f && t<.945f;
            v.clothSpread=.64f+.31f*std::abs(wipe);
            v.gaze=lerp(basinOutlet,basinHandle,span(t,.54f,.61f,.68f,.73f));
            break;
        }
        case Fixture::Toilet: {
            v.sit=span(t,.14f,.29f,.61f,.755f);
            v.seatBack=.50f; v.seatHeight=.493f;
            v.lean=.145f*v.sit;
            v.screen=span(t,.20f,.285f,.61f,.74f);
            v.flush=span(t,.775f,.799f,.87f,.97f);
            const Vec edge=toiletBowl+Vec{.11f,.485f,-.165f};
            v.rightHand=track(t,{{0.f,edge},{.25f,edge},{.31f,local({.143f,.682f,-.07f})},
                {.64f,local({.143f,.682f,-.07f})},{.725f,flushHandle},{.82f,flushHandle},
                {.93f,local({.23f,.78f,.10f})}});
            if(t>=.75f && t<=.82f) v.rightHand=flushGrip(v.flush);
            v.leftHand=local({-.15f,.69f,-.07f});
            v.rightWeight=span(t,.105f,.25f,.825f,.956f);
            v.leftWeight=span(t,.19f,.32f,.61f,.735f);
            v.gaze=lerp(local({0,1.04f,.42f}),flushHandle,span(t,.69f,.76f,.83f,.94f));
            break;
        }
        case Fixture::Wardrobe: {
            v.hinge=span(t,.07f,.17f,.84f,.97f);
            v.lean=.20f*span(t,.10f,.22f,.35f,.45f)+.13f*span(t,.75f,.82f,.89f,.98f);
            const Vec pull=cabinetGrip(v.hinge);
            const Vec chest=local({0,1.278f,.22f});
            const Vec top=local({0,1.60f,.13f});
            const Vec hem=local({0,.91f,.24f});
            v.underlayer=t>=.49f && t<.72f;
            v.garment=garment;
            v.object=track(t,{{0.f,foldedShirt},{.29f,foldedShirt},{.38f,chest},{.49f,top},{.575f,top},{.72f,hem}});
            v.propVisible=t>=.29f && t<.72f;
            v.clothSpread=ramp(t,.31f,.48f);
            const Vec spread=yaw({mix(.086f,.21f,v.clothSpread),0,0},station.facing);
            v.rightHand=track(t,{{0.f,pull},{.12f,pull},{.28f,foldedShirt+spread},{.38f,chest+spread},{.49f,top+spread},
                {.57f,top+spread},{.72f,hem+spread},{.845f,laundryHamper+Vec{0,.07f,0}},{.94f,pull}});
            if((t>=.10f && t<=.17f) || t>=.923f) v.rightHand=pull;
            v.leftHand=v.object-spread;
            v.leftWeight=span(t,.22f,.31f,.70f,.76f);
            v.rightWeight=span(t,.045f,.12f,.935f,.991f);
            v.gaze=lerp(foldedShirt,chest,span(t,.29f,.40f,.73f,.90f));
            break;
        }
        default: break;
    }
    return v;
}
CarePose blendCare(CarePose a,CarePose b,float alpha) {
    if(a.fixture!=b.fixture) return b;
    b.progress=mix(a.progress,b.progress,alpha);
    b.rightHand=lerp(a.rightHand,b.rightHand,alpha);
    b.leftHand=lerp(a.leftHand,b.leftHand,alpha);
    b.object=lerp(a.object,b.object,alpha);
    b.objectTip=lerp(a.objectTip,b.objectTip,alpha);
    b.gaze=lerp(a.gaze,b.gaze,alpha);
    b.sit=mix(a.sit,b.sit,alpha);
    b.rightWeight=mix(a.rightWeight,b.rightWeight,alpha);
    b.leftWeight=mix(a.leftWeight,b.leftWeight,alpha);
    b.lean=mix(a.lean,b.lean,alpha);
    b.tap=mix(a.tap,b.tap,alpha);
    b.water=mix(a.water,b.water,alpha);
    b.flush=mix(a.flush,b.flush,alpha);
    b.hinge=mix(a.hinge,b.hinge,alpha);
    b.jaw=mix(a.jaw,b.jaw,alpha);
    b.mouthFollow=mix(a.mouthFollow,b.mouthFollow,alpha);
    b.chair=mix(a.chair,b.chair,alpha);
    b.clothSpread=mix(a.clothSpread,b.clothSpread,alpha);
    b.screen=mix(a.screen,b.screen,alpha);
    return b;
}
}

namespace wd {
void Game::applyToiletResult(Request r) {
    const int result=(bladder_>=2050 ? 1 : 0)|(bowel_>=5100 ? 2 : 0);
    if(result&1) bladder_=150;
    if(result&2) bowel_=240;
    needs_[int(Need::Toileting)]=10000-bladder_;
    needs_[int(Need::Bowels)]=10000-bowel_;
    log(Kind::ToiletResult,r,result);
    if(choreography_) {
        constexpr std::array reactions{"toilet_empty","toilet_urine","toilet_stool","toilet_both"};
        careReaction(reactions[result]);
    }
}
void Game::applyOutfit(Request r,int outfit) {
    if(operations_) {wearFromLocker(r);return;}
    outfit_=outfit;
    log(Kind::Garment,r,outfit_);
    relief(Need::Clothing,5850);
    relief(Need::Privacy,500);
}
void Game::careReaction(std::string_view subject) {
    const Line* chosen=nullptr;
    int best=-1000000;
    for(const auto& line:writing_->lines()) {
        if(line.channel!="reaction" || line.subject!=subject || (!renovations_ && line.id.starts_with("v7_"))) continue;
        const auto heard=sceneVoiceUses_.find(line.id);
        const int used=heard==sceneVoiceUses_.end() ? 0 : int(std::min(10000u,heard->second));
        const int distance=std::abs(int(tone())-int(line.tone));
        const int preference=-used*32-distance*4+int((seed_+line.id.size()*19u+unsigned(line.id.back()))%4u);
        if(preference>best) {best=preference;chosen=&line;}
    }
    if(!chosen) return;
    ++sceneVoiceUses_[chosen->id];
    remember(chosen->id);
    subtitle_={chosen->id,"Eli",chosen->words,tick_+std::max<Tick>(125,chosen->words.size()*2)};
}
void Game::advanceCare(Request r) {
    const auto reached=[&](float fraction) {
        const auto threshold=std::max<Tick>(1,static_cast<Tick>(std::ceil(task_.duration*fraction)));
        return task_.elapsed==threshold;
    };
    if(task_.elapsed==1) log(Kind::CareArrival,r);
    switch(r.action) {
        case Action::Meal: case Action::Oats: case Action::Fruit:
            if(reached(.075f)) {
                trayServed_=true; trayBites_=0; trayFood_=r.action;
                if(r.action==Action::Meal) {
                    if(communal_ && task_.packedFood>=0) --prison_.pantry[task_.packedFood];
                    else ++freeMeals_;
                }
                else --inventory_[r.action==Action::Oats ? 11 : 10];
                log(Kind::MealServed,r);
                careReaction(r.action==Action::Fruit ? "apple_open" : r.action==Action::Oats ? "oats_open" : "tray_open");
            }
            for(int i=0;i<bitesPerMeal;++i) if(reached(.27f+(.54f/bitesPerMeal)*(i+.49f))) {
                ++trayBites_;
                if(r.action==Action::Meal && communal_ && task_.packedFood>=0)
                    consumePackedBite(task_.packedFood,trayBites_==1);
                else if(r.action==Action::Meal) {
                    foodTransit_+=650;
                    relief(Need::Food,i==bitesPerMeal-1 ? 864 : 862);
                    relief(Need::Hydration,90);
                } else if(r.action==Action::Oats) {
                    foodTransit_+=475; relief(Need::Food,725);
                } else {
                    foodTransit_+=200; relief(Need::Food,325); relief(Need::Hydration,110);
                }
                if(communal_ && trayBites_==1 && r.action!=Action::Meal) pickPrisonFood(r.action==Action::Fruit ? 26 : 0,true);
                if(operations_ && trayBites_==bitesPerMeal && r.action==Action::Fruit) produceWaste(Waste::Food);
                log(Kind::MealBite,r,trayBites_);
                if(trayBites_==bitesPerMeal) careReaction(r.action==Action::Fruit ? "apple_finish" : r.action==Action::Oats ? "oats_finish" : "tray_finish");
            }
            break;
        case Action::Wash: case Action::Hands:
            if(reached(.17f)) {log(Kind::TapOpened,r);careReaction("tap_on");}
            if(reached(.54f)) {
                if(r.action==Action::Hands) {
                    log(Kind::HandsWashed,r);
                    relief(Need::Skin,1400);
                } else {
                    log(Kind::FaceRinsed,r);
                    relief(Need::Washing,4520); relief(Need::Warmth,-390);
                }
            }
            if(reached(.945f)) {log(Kind::TowelUsed,r);careReaction(r.action==Action::Hands ? "dried_hands" : "dried_face");}
            break;
        case Action::Toilet:
            if(reached(.29f)) log(Kind::ToiletSeated,r);
            if(reached(.54f)) applyToiletResult(r);
            if(reached(.80f)) log(Kind::ToiletFlushed,r);
            break;
        case Action::Clothes:
            if(reached(.29f)) {log(Kind::ShirtFetched,r,task_.plannedOutfit);careReaction("shirt_found");}
            if(reached(.72f)) {applyOutfit(r,task_.plannedOutfit);careReaction("shirt_on");}
            if(reached(.845f)) {
                hamperShirt_=task_.priorOutfit;
                log(Kind::ShirtStowed,r,hamperShirt_);
            }
            break;
        default: break;
    }
}
void Game::updateCareVisual(Visual& v) const {
    const auto a=task_.request.action;
    const auto station=stationFor(a);
    if(station.fixture!=Fixture::None) {
        v.care.fixture=station.fixture;
        v.gaze=station.look;
        if(task_.elapsed<=0) return;
        v.care=choreograph(a,v.activityPhase,trayBites_,task_.plannedOutfit);
        v.care.priorOutfit=task_.priorOutfit;
        v.gaze=v.care.gaze;
        v.bend+=v.care.lean;
        v.seatBlend=v.care.sit;
        if(v.seatBlend>.02f) v.pose=Pose::Sitting;
    } else if(!task_.request.id && tick_-careInterruptedAt_<16) {
        const float drop=smooth(float(tick_-careInterruptedAt_)/16.f);
        v.care=interruptedCare_;
        v.care.rightWeight*=1-drop; v.care.leftWeight*=1-drop;
        v.care.sit*=1-drop; v.seatBlend=v.care.sit;
        v.care.water=0; v.care.tap=0; v.care.flush=0; v.care.jaw=0; v.care.mouthFollow=0;
        v.care.chair*=1-drop;
        if(v.care.propVisible && v.care.fixture==Fixture::Washbasin) v.care.object=lerp(v.care.object,washclothHook,drop);
        if(v.care.fixture!=Fixture::Washbasin) v.care.propVisible=false;
        v.care.hinge*=1-drop;v.care.screen*=1-drop;
        v.care.underlayer=false;
    }
}
}
