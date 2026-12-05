#include "routine.hpp"
#include "sim.hpp"

namespace wd {
namespace {
using A=Action;
using M=Motion;
using O=Object;
constexpr std::array<Routine,int(A::Count)> catalogue=[] {
    std::array<Routine,int(A::Count)> entries{};
    entries.fill(Routine{Site::None,Motion::None,Object::None,Supply::None,0,nullptr});
    auto set=[&](A action,Site site,M motion,O object,Supply supply,int level,const char* evidence) {
        entries[int(action)]={site,motion,object,supply,level,evidence};
    };
#include "routine_catalog.inc"
    return entries;
}();
float ramp(float t,float lo,float hi) {return smooth((t-lo)/(hi-lo));}
float envelope(float t,float a,float b,float c,float d) {return ramp(t,a,b)*(1-ramp(t,c,d));}

struct WorkGesture { O object; Vec source, destination; float lift, yaw; };
constexpr std::array<WorkGesture,jobCount> workGestures{{
    {O::Signatures,{-.41f,.95f,.61f},{.09f,.949f,.48f},.16f,.14f},
    {O::Uniform,{-.34f,.973f,.48f},{.57f,.956f,.62f},.23f,.50f},
    {O::WateringCan,{.64f,1.08f,.65f},{-.27f,1.15f,.65f},.19f,.28f},
    {O::Proof,{-.41f,.974f,.73f},{.19f,1.01f,.73f},.12f,.30f},
    {O::Dish,{-.62f,.951f,.73f},{.04f,.945f,.46f},.11f,.10f},
    {O::Patch,{-.46f,.945f,.63f},{.22f,.948f,.49f},.10f,.25f},
    {O::Mail,{-.47f,.967f,.49f},{.48f,1.07f,.66f},.19f,.32f},
    {O::Crate,{-.43f,.982f,.74f},{.28f,.982f,.59f},.14f,.20f},
    {O::Lamp,{.46f,.98f,.71f},{-.31f,1.10f,.58f},.22f,.40f},
    {O::Basket,{-.54f,1.04f,.61f},{.42f,1.15f,.66f},.24f,.43f},
    {O::Mail,{-.40f,.98f,.61f},{.46f,1.13f,.69f},.13f,.29f},
    {O::Cup,{.45f,1.01f,.65f},{-.24f,1.18f,.59f},.22f,.17f},
    {O::Proof,{-.48f,.96f,.66f},{.26f,1.01f,.57f},.12f,.29f},
    {O::Lamp,{.46f,1.02f,.66f},{-.26f,1.14f,.57f},.20f,.48f},
    {O::Pillow,{-.43f,.96f,.65f},{.27f,.99f,.61f},.19f,.26f},
    {O::Box,{.49f,1.03f,.72f},{-.26f,1.18f,.60f},.20f,.33f}
}};
}
const Routine& routine(A a) {
    static const Routine empty;
    return a==A::Count ? empty : catalogue.at(int(a));
}
int activityLevel(A a) {
    if(isJob(a)) return std::array{1,1,2,2,2,3,3,3,4,4,2,2,3,3,4,4,1}.at(jobIndex(a));
    switch(a) {
        case A::Hands: case A::Soup: case A::SlowSip: return 1;
        case A::Clothes: case A::Fruit: return 1;
        case A::Tea: case A::Oats: return 2;
        default: return routine(a).level;
    }
}
Supply activitySupply(A a) {
    if(a==A::Wash || a==A::Hands) return Supply::Soap;
    const auto& entry=routine(a);
    return entry.motion==Motion::None ? Supply::None : entry.supply;
}
std::string_view siteName(Site s) {
    constexpr std::array names{"cell","bed","writing desk","bookshelf","washbasin","shower",
        "open floor","radiator","window","wall clock","exercise wall","door"};
    return names.at(int(s));
}
Location location(Site s) {
    constexpr std::array places{
        Location{residentHome,{.58f,1,0},0},
        Location{bedside,{-1.57f,.715f,-.42f},-pi/2},
        Location{{1.35f,0,-1.335f},{1.36f,.957f,-1.756f},pi},
        Location{{.21f,0,-1.824f},{.355f,1.30f,-2.332f},pi},
        Location{basinStation,basinOutlet,-pi/2},
        Location{{-1.25f,0,2.15f},{-1.25f,1.22f,2.48f},0},
        Location{{-.43f,0,.88f},{-.43f,.06f,1.02f},0},
        Location{{-.96f,0,-1.97f},{-.96f,.75f,-2.426f},pi},
        Location{{-1.031f,0,-1.975f},{-1.344f,2.16f,-2.54f},pi},
        Location{{.73f,0,-1.17f},{.962f,2.496f,-2.426f},pi},
        Location{{-.72f,0,-1.875f},{-.72f,1.28f,-2.52f},pi},
        Location{{2.52f,0,-1.727f},{2.52f,1.30f,-2.42f},pi}
    };
    return places.at(int(s));
}
RoutinePose routinePose(Action a,float t,float seconds,bool awake) {
    const auto& desc=routine(a);
    const auto place=location(desc.site);
    RoutinePose v;
    v.site=desc.site; v.motion=desc.motion; v.object=desc.object; v.progress=t;
    v.gaze=place.anchor;
    v.blend=envelope(t,0,.16f,.92f,1);
    const float phase=seconds*2*pi;
    const float swing=std::sin(phase), sway=std::cos(phase);
    const auto local=[&](Vec p){return place.feet+yaw(p,place.heading);};
    const auto hands=[&](Vec right,Vec left,float rightWeight=1,float leftWeight=1){
        v.right=local(right);v.left=local(left);
        v.rightContact=v.blend*rightWeight;v.leftContact=v.blend*leftWeight;
    };
    const auto hold=[&](Vec prop,float separation){
        v.prop=local(prop);
        hands(prop+Vec{separation,0,0},prop+Vec{-separation,0,0});
    };
    v.prop=place.anchor;
    if(desc.site==Site::Desk) {
        v.seat=.84f*v.blend;
        v.lean=.072f*v.blend;
    }
    switch(desc.motion) {
        case M::Sleep: case M::Nap: case M::Awake: {
            v.seat=std::max(envelope(t,.015f,.10f,.22f,.34f),envelope(t,.897f,.951f,.974f,1.f));
            v.bed=envelope(t,.115f,.26f,.892f,.965f);
            const bool asleep=desc.motion!=M::Awake && !awake;
            v.cover=asleep && a==A::Sleep ? envelope(t,.16f,.32f,.89f,.973f) : 0;
            v.prop=place.anchor;
            hands({.17f,.84f,.42f},{-.21f,.85f,.38f},
                envelope(t,.06f,.12f,.23f,.29f),envelope(t,.07f,.14f,.23f,.30f));
            v.open=asleep ? v.bed : 0;
            break;
        }
        case M::FeetUp:
            v.seat=v.blend;v.raiseFoot=.53f*v.blend;v.bodyOffset=yaw({0,0,.09f},place.heading);
            hands({.16f,.69f,.25f},{-.17f,.69f,.26f},.8f,.8f);break;
        case M::Tuck: case M::Turn: case M::Lift: case M::Fold: case M::Mattress: {
            const float lift=envelope(t,.18f,.40f,.65f,.87f);
            const float spread=desc.motion==M::Mattress ? .28f : desc.motion==M::Turn ? .12f : .23f;
            v.seat=(desc.motion==M::Tuck || desc.motion==M::Turn ? .70f : .10f)*v.blend;
            v.lean=.21f*v.blend;
            const float twist=desc.motion==M::Fold ? .14f*swing : desc.motion==M::Turn ? .08f*sway : 0.f;
            hold({twist,.84f+lift*(desc.motion==M::Mattress ? .29f : .17f),.36f+lift*.12f},spread);
            v.cover=lift;v.turn=lift*(desc.motion==M::Mattress ? 1.f : .5f);break;
        }
        case M::Read: case M::Aloud: case M::Study: case M::Puzzle: case M::Browse:
        case M::Unfold: case M::Rehearse: case M::Inspect: case M::Eyes: {
            const bool desk=desc.site==Site::Desk;
            const float y=desk ? .98f : 1.26f;
            const float opening=envelope(t,.18f,.32f,.85f,.96f);
            const float take=envelope(t,.09f,.235f,.88f,.99f);
            const float readingBeat=std::fmod(seconds*(desc.motion==M::Study ? .19f : .24f),1.f);
            const float page=ramp(readingBeat,.65f,.92f)*opening;
            const float reach=envelope(readingBeat,.49f,.64f,.92f,1.f)*opening;
            const float height=desc.motion==M::Rehearse || desc.motion==M::Inspect ? .18f : desc.motion==M::Aloud ? .12f : .02f;
            v.prop=lerp(place.anchor,local({0,y+take*height,.33f}),take);
            v.open=desc.motion==M::Eyes ? (1-ramp(t,.17f,.34f)) : opening;
            v.turn=(desc.motion==M::Inspect || desc.motion==M::Rehearse) ? 0 : page;
            hands({.088f+reach*(.069f-.283f*page),y+height*take+.136f*std::sin(pi*page),.30f+.081f*reach},
                  {-.11f,y+height*take,.34f},take,take);
            if(desc.motion==M::Browse) v.right.z=lerp(v.right,place.anchor,1-take).z;
            if(desc.motion==M::Puzzle || desc.motion==M::Study)
                v.right=local({.04f+.05f*swing,.996f+.02f*std::max(0.f,sway),.37f});
            if(desc.motion==M::Aloud || desc.motion==M::Rehearse) v.jaw=opening*.32f*(.52f+.48f*swing);
            v.gaze=v.prop+yaw({.077f*(.5f-readingBeat),.026f,.03f},place.heading);break;
        }
        case M::Write: case M::Scribble: case M::Underline: case M::Sketch: case M::Grid:
        case M::Copy: case M::Draft: case M::List: case M::Origami: case M::Memory: case M::Sew: case M::File: {
            const float change=envelope(t,.18f,.29f,.82f,.92f);
            float x=.06f+.08f*swing,y=.997f,z=.36f+.036f*sway;
            if(desc.motion==M::Sketch) {x=.07f+.105f*swing;y+=.042f*std::abs(sway);z+=.026f*swing;}
            if(desc.motion==M::Grid) {x=.13f*swing;z=.29f+.20f*std::abs(sway);}
            if(desc.motion==M::Origami || desc.motion==M::Memory) {y+=.115f*std::max(0.f,swing);x+=.035f*sway;}
            if(desc.motion==M::Sew) {y+=.18f*std::max(0.f,sway);z-=.06f*std::abs(swing);}
            if(desc.motion==M::File) {y+=.145f;x=.025f+.034f*swing;z=.275f;}
            if(desc.motion==M::Copy) v.gaze=lerp(place.anchor,local({-.24f,.98f,.45f}),.55f+.35f*sway);
            hands({x,y,z},{-.12f,.984f,.37f},change,change);
            v.open=change;v.turn=desc.motion==M::Origami ? ramp(t,.21f,.77f) : change*std::abs(sway);break;
        }
        case M::Drawer: case M::Stack: case M::Count:
            v.open=envelope(t,.1f,.23f,.77f,.94f);
            v.lean+=.10f*v.open;
            hold({.16f*swing,.956f+.053f*v.open,.33f+(desc.motion==M::Drawer ? -.09f : .06f)*v.open},.105f);
            break;
        case M::Wipe: case M::ScrubBasin: case M::Mirror: case M::ScrubFloor: {
            const float y=desc.motion==M::ScrubFloor ? .15f : desc.motion==M::Mirror ? 1.48f : .94f;
            const float z=desc.motion==M::Mirror ? .80f : desc.motion==M::ScrubFloor ? .42f : .42f;
            v.hipDrop=(desc.motion==M::ScrubFloor ? .34f : .04f)*v.blend;
            v.lean+=.28f*v.blend;
            hands({.06f+.19f*swing,y+.05f*sway,z+.07f*sway},{-.16f,y+.05f,z-.09f},1,.50f);
            v.prop=v.right;v.gaze=v.right; break;
        }
        case M::Brush: case M::Floss: case M::Comb: case M::Cool: {
            const float prep=envelope(t,.18f,.33f,.80f,.91f);
            const float y=desc.motion==M::Comb ? 1.53f+.099f*sway : desc.motion==M::Cool ? 1.492f : 1.421f+.017f*sway;
            const float z=desc.motion==M::Comb ? .18f : .22f+.025f*swing;
            const Vec hand=lerp(Vec{.13f,1.00f,.49f},{.085f+.065f*swing,y,z},prep);
            hands(hand,{-.082f,y-.022f,z+.023f},1,desc.motion==M::Floss ? prep : .13f);
            v.flow=desc.motion==M::Brush ? envelope(t,.78f,.86f,.94f,1) : 0;
            v.prop=v.right;v.propAngle=2.5f+prep*.25f*sway; break;
        }
        case M::Laundry: case M::Rinse: case M::Hang:
            v.flow=desc.motion==M::Hang ? 0 : envelope(t,.19f,.28f,.74f,.84f);
            v.lean=.18f*v.blend;
            v.open=envelope(t,.47f,.62f,.77f,.89f);
            hold({.11f*swing,.93f+.23f*v.open,.47f+.08f*sway},desc.motion==M::Laundry ? .148f : .091f);
            v.propAngle=desc.motion==M::Rinse ? .9f*v.open : .2f*swing;break;
        case M::Sock: case M::Polish: case M::Soak:
            v.seat=v.blend;
            v.hipDrop=.09f*v.blend;v.raiseFoot=envelope(t,.21f,.36f,.72f,.87f);
            hold({.10f,.49f+.10f*v.raiseFoot,.39f},.087f);v.lean=.29f*v.blend;
            if(desc.motion==M::Soak) {v.prop=local({0,.08f,.435f});v.raiseFoot=0;}
            if(desc.motion==M::Polish) v.right+=yaw({.069f*sway,.03f,.065f*swing},place.heading);
            break;
        case M::Balm:
            hold({0,1.01f,.28f},.052f);
            v.right+=yaw({.043f*swing,.026f,.023f*sway},place.heading);
            v.open=envelope(t,.13f,.27f,.82f,.97f);break;
        case M::Shower: {
            const float washing=envelope(t,.23f,.33f,.72f,.83f);
            const float tap=std::max(envelope(t,.03f,.10f,.17f,.28f),envelope(t,.78f,.84f,.89f,.96f));
            v.flow=envelope(t,.18f,.24f,.84f,.90f);
            hands({.16f+.05f*sway,1.25f+.18f*swing,.23f},
                  {-.13f,1.17f-.16f*swing,.24f},washing,std::max(tap,washing));
            v.left=lerp(v.left,Vec{-1.44f,1.00f,2.52f},tap);
            v.lean=.12f*tap+.045f*washing*sway;
            v.bodyOffset.z=.092f*washing;
            v.gaze=lerp(place.anchor,v.left,tap);
            v.prop=place.anchor;break;
        }
        case M::Sweep:
            hold({.23f*swing,.95f,.45f+.14f*sway},.09f);
            v.lean=.16f*v.blend;v.propAngle=.45f*sway;break;
        case M::Warm: case M::Fingers: case M::Breathe: {
            const bool breath=desc.motion==M::Breathe;
            v.seat=breath ? v.blend : 0;
            hands({.09f+.034f*swing,breath ? .96f : 1.04f,.19f+(breath ? .019f : .08f)*sway},
            {-.09f+.035f*sway,breath ? .96f : 1.04f,.21f});
            v.lean=breath ? .05f*sway : .17f*v.blend;
            break;
        }
        case M::Stretch: case M::Exercise: case M::Push: case M::Balance: case M::Shadow: {
            const float beat=std::fmod(seconds*.70f,1.f);
            const float rep=envelope(beat,.10f,.43f,.53f,.87f);
            if(desc.motion==M::Stretch) {
                hands({.26f+.12f*sway,1.32f+.29f*rep,.23f},{-.26f+.10f*sway,1.54f-.25f*rep,.21f});
                v.lean=.09f*rep*v.blend;v.bodyOffset.x=.082f*sway*v.blend;
            } else if(desc.motion==M::Push || desc.motion==M::Shadow) {
                const float push=desc.motion==M::Push ? v.blend : .30f*v.blend;
                hands({.22f,1.24f,.64f},{-.22f,1.24f,.64f});
                v.lean=.16f+.11f*rep*push;
                v.bodyOffset=yaw({0,0,.10f+.11f*rep*push},place.heading);
                if(desc.motion==M::Shadow) {v.right.y+=swing*.18f;v.left.y-=swing*.15f;}
            } else if(desc.motion==M::Balance) {
                hands({.46f,1.22f,.045f},{-.46f,1.22f,.045f});
                const float side=std::sin(seconds*pi*.70f);
                v.raiseFoot=std::copysign(smooth(std::abs(side))*.88f,side)*v.blend;
                v.bodyOffset.x=-.065f*v.raiseFoot;
            } else {
                v.hipDrop=.285f*rep*v.blend;v.lean=.215f*rep*v.blend;
                hands({.17f,1.34f-.22f*rep,.44f},{-.17f,1.34f-.22f*rep,.44f});
            }
            if(desc.motion==M::Exercise || desc.motion==M::Balance) {
                const float crouch=std::max(envelope(t,.003f,.054f,.083f,.167f),envelope(t,.873f,.926f,.957f,.996f));
                v.hipDrop=std::max(v.hipDrop,.48f*crouch);
                v.lean+=.35f*crouch;
                v.right=lerp(v.right,local({.245f,.254f,.42f}),crouch);
                v.left=lerp(v.left,local({-.235f,.245f,.442f}),crouch);
                v.rightContact=std::max(v.rightContact,.96f*crouch);
                v.leftContact=std::max(v.leftContact,.96f*crouch);
            }
            v.prop=place.feet;break;
        }
        case M::Vinyl: case M::PlayChess: {
            const float beat=std::fmod(seconds*.32f,1.f);
            const float reach=envelope(beat,.11f,.32f,.65f,.86f);
            const bool vinyl=desc.motion==M::Vinyl;
            v.prop=local({0,.986f,.39f});
            v.open=vinyl ? reach : 0.f;
            v.turn=vinyl ? beat : smooth((beat-.25f)/.42f);
            hands({.14f+.045f*reach,1.003f+.078f*reach,.34f+.12f*v.turn},
                {-.127f,.998f,.32f},reach,.62f);
            v.gaze=v.prop;v.lean+=.085f*reach;break;
        }
        case M::WaterPlant:
            hold({-.08f,.96f+.12f*sway,.39f},.064f);
            v.open=v.blend*std::max(0.f,swing);v.propAngle=.35f*v.open;
            v.gaze={-2.32f,1.77f,-2.415f};v.lean=.075f*v.blend;break;
        case M::WatchScreen:
            v.seat=.89f*v.blend;
            hands({.15f,.78f,.18f},{-.14f,.77f,.20f},.54f,.54f);
            v.gaze={.08f,1.655f,-2.39f};break;
        case M::Phone: {
            const float lift=envelope(t,.11f,.29f,.76f,.93f);
            const Vec hook{2.439f,1.274f,-2.293f};
            v.prop=lerp(hook,local({.147f,1.451f,.085f}),lift);
            v.right=v.prop;
            v.rightContact=envelope(t,.035f,.11f,.92f,.985f);
            v.jaw=.36f*v.blend*lift*(.5f+.5f*swing);
            v.propAngle=.22f*lift;
            v.gaze=lerp(hook,local({.01f,1.41f,.53f}),lift);break;
        }
        case M::Music:
            v.seat=.72f*v.blend;
            hold({.02f*sway,1.16f,.18f},.066f);break;
        case M::Talk: case M::Chat: case M::Hum:
            hands({.14f+.07f*sway,1.16f+.17f*swing,.21f+(desc.motion==M::Chat ? .21f : .04f)},
                  {-.15f,1.08f+.07f*sway,.22f},1,.54f);
            v.jaw=.45f*v.blend*(.5f+.5f*swing);break;
        case M::Ears: case M::WindowSit: case M::Alone: case M::Check:
            v.seat=.94f*v.blend;
            hands({.15f,.72f+.10f*sway,.19f},{-.15f,.73f,.22f},.53f,.57f);
            if(desc.motion==M::Ears) {v.right.y+=.30f*v.blend;v.left.y+=.24f*v.blend;}
            if(desc.motion==M::Check) v.right=local({.09f,1.0f,.12f});
            break;
        case M::Reflect: case M::Clouds: case M::Clock:
            v.gaze=place.anchor+Vec{.16f*sway,.11f*swing,0};
            v.lean=.043f*v.blend;break;
        default: break;
    }
    v.rhythm=swing;
    return v;
}
RoutinePose workPose(A job,float seconds,int choice,float gesture) {
    RoutinePose v;
    const int index=jobIndex(job);
    if(index<0) return v;
    const auto& spec=workGestures[index];
    v.motion=M::Shift;v.object=spec.object;v.blend=1.f;
    const float pulse=std::sin(pi*saturate(gesture));
    const float motion=smooth(saturate(gesture)*2)*smooth((1-gesture)*2);
    const Vec center=spec.destination+Vec{(.16f*(choice-1))*pulse,.0f,0};
    v.prop=lerp(spec.source,center,motion)+Vec{0,pulse*spec.lift,0};
    const float idle=.012f*std::sin(seconds*2.53f);
    v.right=v.prop+Vec{.076f,.014f+idle,-.037f};
    v.left=v.prop+Vec{-.083f,.012f-idle,-.034f};
    v.rightContact=.72f+.28f*pulse;v.leftContact=.54f+.46f*pulse;
    v.lean=.064f+.083f*pulse;
    v.gaze=v.prop;v.propAngle=spec.yaw*pulse;
    switch(job) {
        case A::Bind:
            v.right.y-=.034f*pulse;
            v.propAngle+=.08f*pulse;
            v.bodyOffset={.024f*(choice-1)*pulse,-.011f*pulse,.031f*pulse};
            v.left+=Vec{-.029f,.019f*pulse,0};
            break;
        case A::Sort:
            v.right+=Vec{.052f,.049f*pulse,0};
            v.left+=Vec{-.062f,-.023f*pulse,.013f};
            v.propAngle+=.31f*pulse;
            break;
        case A::Grow:
            v.bodyOffset={.053f*pulse,-.015f*pulse,.035f*pulse};
            v.right=v.prop+Vec{.083f,.091f,-.005f};
            v.left=v.prop+Vec{-.082f,-.031f,.034f};
            v.propAngle+=.42f*pulse;
            break;
        case A::Print:
            v.right=lerp(v.right,Vec{.48f,1.27f-.148f*pulse,.69f},pulse);
            v.left+=Vec{-.026f,.002f,-.020f*pulse};
            break;
        case A::Kitchen:
            v.right+=Vec{.026f,.065f*pulse,.061f*pulse};
            v.left+=Vec{-.020f,-.027f,.019f};
            break;
        case A::Tailor:
            v.right+=Vec{.018f,.095f*pulse,-.024f*pulse};
            v.left+=Vec{-.019f,0,.029f*pulse};
            break;
        case A::Dispatch:
            v.right+=Vec{.074f*pulse,.039f*pulse,.089f*pulse};
            v.left+=Vec{-.012f,-.019f,.025f*pulse};
            break;
        case A::Stockroom:
            v.right+=Vec{.061f,-.044f,0};
            v.left+=Vec{-.062f,-.047f,0};
            v.lean+=.095f*pulse;
            break;
        case A::Repair:
            v.right+=Vec{.024f,.09f*pulse,.052f*pulse};
            v.left+=Vec{-.022f,-.049f,0};
            v.propAngle+=.46f*pulse;
            break;
        case A::YardWork:
            v.right+=Vec{.047f,.033f*pulse,.006f};
            v.left+=Vec{-.052f,.029f*pulse,0};
            v.bodyOffset={.087f*(choice-1)*pulse,-.038f*pulse,0};
            break;
        default: break;
    }
    v.open=pulse;v.turn=choice*.33f;
    return v;
}
RoutinePose blendRoutine(RoutinePose a,RoutinePose b,float alpha) {
    if(a.motion!=b.motion) return b;
    b.right=lerp(a.right,b.right,alpha);b.left=lerp(a.left,b.left,alpha);
    b.prop=lerp(a.prop,b.prop,alpha);b.gaze=lerp(a.gaze,b.gaze,alpha);
    b.bodyOffset=lerp(a.bodyOffset,b.bodyOffset,alpha);
    for(auto member:{&RoutinePose::blend,&RoutinePose::open,&RoutinePose::cover,&RoutinePose::bed,
                    &RoutinePose::raiseFoot,&RoutinePose::lean,&RoutinePose::hipDrop,&RoutinePose::propAngle,
                    &RoutinePose::leftContact,&RoutinePose::rightContact,&RoutinePose::jaw,&RoutinePose::flow})
        b.*member=mix(a.*member,b.*member,alpha);
    if(std::abs(a.turn-b.turn)<.12f) b.turn=mix(a.turn,b.turn,alpha);
    return b;
}
}

namespace wd {
void Game::updateRoutineVisual(Visual& v) const {
    const Action action=task_.request.action;
    if(isJob(action) && shift_.stage==ShiftStage::Working && !shift_.waitingForDoctor) {
        v.routine=workPose(action,float(task_.elapsed)/30.f,shift_.lastChoice,v.gesture);
        v.gaze=v.routine.gaze;
        return;
    }
    if(!task_.request.id && tick_-routineInterruptedAt_<26) {
        const float release=1-smooth(float(tick_-routineInterruptedAt_)/26.f);
        v.routine=interruptedRoutine_;
        v.routine.bed*=release; v.routine.seat*=release;
        v.routine.cover*=release;v.routine.blend*=release;
        v.routine.rightContact*=release;v.routine.leftContact*=release;
        v.routine.flow=0;v.routine.jaw=0;
        v.restBlend=v.routine.bed;v.seatBlend=v.routine.seat;
        v.tuck=v.routine.cover;
        return;
    }
    if(task_.elapsed<=0 || routine(action).site==Site::None) return;
    const float seconds=float(task_.elapsed)/std::clamp(float(task_.duration)/32.f,20.f,42.f);
    float phase=v.activityPhase;
    if(action==Action::Sleep || action==Action::Nap || action==Action::LieAwake) {
        const float entry=std::min(82.f,task_.duration*.29f), exit=std::min(57.f,task_.duration*.22f);
        const float left=task_.duration-task_.elapsed;
        phase=task_.elapsed<entry ? .32f*task_.elapsed/entry :
            left<exit ? 1-.14f*left/exit : .32f+.54f*(task_.elapsed-entry)/(task_.duration-entry-exit);
    }
    v.routine=routinePose(action,phase,seconds,awakeRest_);
    v.gaze=v.routine.gaze;
    v.bend+=v.routine.lean;
    v.seatBlend=v.routine.seat;
    v.restBlend=v.routine.bed;
    if(v.routine.bed>.025f) v.pose=Pose::Resting;
    else if(v.routine.seat>.025f) v.pose=Pose::Sitting;
    v.tuck=v.routine.cover;
    v.readBlend=0;
    v.held=Held::None;
}
}
