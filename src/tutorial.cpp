#include "ui.hpp"
#include <algorithm>
#include <cmath>

namespace wd {
namespace {
constexpr Ink color(unsigned rgb,float alpha=1) {
    return {float((rgb>>16)&255)/255.f,float((rgb>>8)&255)/255.f,float(rgb&255)/255.f,alpha};
}

constexpr auto ink=color(0x293435), shade=color(0x3e5350), cream=color(0xffeec9), amber=color(0xf9bf63),
    peach=color(0xe98b62), mint=color(0x91c2a3), teal=color(0x589b92), denim=color(0x587a94),
    brick=color(0xb85e50), plum=color(0x8b5e79), oak=color(0xa57052);
using Point=std::array<float,2>;

struct Beat {
    std::string_view title, first, second, joke;
    Ink sky, wall;
};

constexpr std::array beats{
    Beat{"Welcome to Window Diary",
        "Meet Eli Mercer. Set a sentence at intake, pack a few belongings, and keep him well enough to make it to release.",
        "Escape also counts as success. If you choose a death sentence, Eli has to get out before the execution date.",
        "I packed optimism. Does it count as an item?",color(0xf4c17e),color(0xf5d69e)},
    Beat{"Start in your cell",
        "Hover over a dot to see what a fixture or person offers. Click the dot to hold its menu open, then choose an action.",
        "Use the sink to wash, the table to drink, and the locker for food and supplies. Eli walks over and uses the object himself.",
        "Cold water. Good for character, apparently.",color(0xafd3bb),color(0xdde6bb)},
    Beat{"Give Eli a routine",
        "Choose more activities while Eli is busy to queue them. His own dot lets you stop the current action or remove one from the queue.",
        "Turn off the lights for better sleep. Let the radio rest between listens. Even a prison DJ can wear out a good song.",
        "If anyone needs me, reconsider.",color(0xa8b8d1),color(0xc9d6d4)},
    Beat{"Read the wall",
        "Read the wall timetable and watch the open-area icons along the bottom. The door dot lists the places you can walk to.",
        "The shop, showers and common area have set hours. Tomorrow's notice arrives late in the evening. Emergencies can close the wing.",
        "Even my free time has office hours.",color(0xb4cbca),color(0xe2dfbd)},
    Beat{"Queue, eat, repeat",
        "At the canteen, choose to join the line. A menu opens when it's your turn, provided the other residents haven't eaten through the stock.",
        "Pick a meal, soup and dessert, then choose a table. When buying takeaway, send it to the locker or carry it yourself.",
        "If it looks like soup, pick a spoon.",color(0xe3b681),color(0xf5d9ae)},
    Beat{"Get to know people",
        "Start a conversation from a person's dot, then choose what to talk about. You can chat, trade, ask for a tip or arrange a private meeting.",
        "Someone who needs a spare item may occasionally bring you a deal. Accept, decline or change either slip. If someone asks for space, they mean it.",
        "He said 'trust me' twice. That's double trust.",color(0x9dc8c9),color(0xcdddb4)},
    Beat{"Apply for tomorrow",
        "An officer brings the form during morning registration. Time pauses so you can compare duties, shift hours and preferred qualifications.",
        "File before the deadline and check the evening decision. A passage renovation changes the posted map when the crew finishes. Work the job to receive the revised drawing.",
        "My strongest skill is supervised pencil use.",color(0xbcccbf),color(0xe4e4c2)},
    Beat{"Work the shift",
        "An officer escorts you to an approved shift. Each job has its own task. In the stockroom, compare what's in the box with the ledger.",
        "You earn credits for the work accepted. Finishing builds experience. Leaving early can hurt trust and future applications. Use the door for urgent care.",
        "The box isn't qualified to supervise me. Yet.",color(0xe7b490),color(0xe9d2a8)},
    Beat{"Make your credits count",
        "At the shop, choose to carry your purchase or have it delivered. Upgrades wait for an installation crew to fit them.",
        "Open Move items in your locker to drag items between storage and inventory. Hold Shift to move a stack. Both have a weight limit.",
        "I'd like a lamp and whatever dignity is on sale.",color(0xa9c9bb),color(0xe5d2ad)},
    Beat{"Take the hints seriously",
        "Listen to Eli's dialogue. Check the wall timetable for infirmary hours. Call from the door if it's urgent, even during work.",
        "Read the written diagnosis in the locker. Try to keep food, water, sleep and company in balance. Several neglected needs can become dangerous together.",
        "The prescription says 'listen to your body.' Rude.",color(0xb9cedb),color(0xd8e3d0)},
    Beat{"Know what you're risking",
        "Unattended stock can sometimes be stolen through a timed challenge. Getting caught can mean fines, lost privileges or time in the booth.",
        "Ask someone about a group bid. Show your kit or hear their offer. Courage, trust and a looming execution date all matter.",
        "Management calls this 'discouraging initiative.'",color(0xb7b5c2),color(0xd8c8bf)},
    Beat{"Listen in the corridors",
        "Slip out from a door or start an operation from the board. Move with WASD or arrows, and hold Shift to run. Take stairwells between floors.",
        "Green means clear, amber means someone is near, and red means Eli has been spotted. Trips through the map are unescorted. Use a door to enter a room.",
        "I swear I'm taking the scenic route.",color(0x9fc6bb),color(0xe3ce9b)},
    Beat{"Take your turn",
        "The gym shares common-area hours. Wait for a station or buy equipment for your cell. Training improves strength, stamina, recovery and what Eli can carry.",
        "Keep an eye on CCTV and hazards. The map in the locker records the corridors you've explored.",
        "My training partner is gravity. Undefeated.",color(0xe7b785),color(0xf1d8a8)},
    Beat{"Call the crew",
        "Draft the guest list, jobs and cuts at your locker. Whistle from Eli's dot or find each teammate in person. An absent name still needs a briefing.",
        "Pack provisions and tools from Eli's dot. Each person has a carrying limit. Divide what the crew brings home, or close the slip and finish later at the locker.",
        "Minutes of the meeting: nobody agreed to take minutes.",color(0xbbc8ad),color(0xe4d0a9)},
    Beat{"Make your own plan",
        "Right-drag to look around. Scroll to zoom. Use Space to pause and the speed controls to move time along. F8 toggles music. Save or load from Session.",
        "Start with food, water and rest. Learn the timetable, then decide what matters most to Eli. The rest is yours to discover.",
        "Maybe tomorrow I'll get the good spoon.",color(0xf1ba7f),color(0xf3d9ad)}
};
static_assert(beats.size()+1==tutorialBeats.size());

float ease(float t,float from,float to) {return smooth(saturate((t-from)/(to-from)));}
std::string timecode(float seconds) {
    const int total=static_cast<int>(seconds);
    const int remainder=total%60;
    return std::to_string(total/60)+(remainder<10 ? ":0" : ":")+std::to_string(remainder);
}

enum class HeldProp { None, Spoon, Pencil, Parcel, Key, Tool };

struct CartoonPose {
    float reach{}, lift{}, stride{}, sit{}, lean{};
    bool left{}, talking{};
    HeldProp held{};
    float expression{};
};

struct Cast {
    Ink shirt,skin,hair;
    bool officer{};
    Ink trousers=denim,shoes=ink;
    bool glasses=false,beard=false;
};

constexpr Cast eli{peach,color(0xe4a578),color(0x413732)};
constexpr Cast noa{teal,color(0xb97958),color(0x372e33)};
constexpr Cast vic{plum,color(0x875642),color(0x332d39)};
constexpr Cast guard{denim,color(0xd2a47e),color(0x303b43),true};
constexpr Cast doctor{cream,color(0xb87958),color(0x49423e)};
}

class TutorialArt {
public:
    TutorialArt(Interface& ui,float originX,float originY,float scale,float seconds,bool reduced)
        : ui(ui),originX(originX),originY(originY),scale(scale),seconds(seconds),reduced(reduced) {}

    Rect area(float x,float y,float w,float h) const {return {originX+x*scale,originY+y*scale,w*scale,h*scale};}
    Point pos(Point p) const {return {originX+p[0]*scale,originY+p[1]*scale};}
    void box(float x,float y,float w,float h,Ink c) {ui.rect(area(x,y,w,h),c);}
    void round(float x,float y,float w,float h,float r,Ink c) {ui.round(area(x,y,w,h),r*scale,c);}
    void card(float x,float y,float w,float h,float r,Ink c,float stroke=2.5f) {
        round(x,y,w,h,r,ink);
        round(x+stroke,y+stroke,w-2*stroke,h-2*stroke,std::max(1.f,r-stroke),c);
    }
    void disc(float x,float y,float r,Ink c) {ui.point(originX+x*scale,originY+y*scale,r*scale,c);}
    void oval(float x,float y,float rx,float ry,Ink c) {
        const auto center=pos({x,y});
        for(int i=0;i<16;++i) {
            const auto p=i*pi/8, q=(i+1)*pi/8;
            ui.polygon({center,pos({x+rx*std::cos(p),y+ry*std::sin(p)}),
                pos({x+rx*std::cos(q),y+ry*std::sin(q)})},c);
        }
    }
    void triangle(Point a,Point b,Point c,Ink fill) {ui.polygon({pos(a),pos(b),pos(c)},fill);}
    void stroke(Point a,Point b,float weight,Ink c) {
        const float len=std::max(.001f,std::hypot(b[0]-a[0],b[1]-a[1]));
        const Point n{(b[1]-a[1])*weight/(len*2), (a[0]-b[0])*weight/(len*2)};
        ui.polygon({pos({a[0]+n[0],a[1]+n[1]}),pos({b[0]+n[0],b[1]+n[1]}),
            pos({b[0]-n[0],b[1]-n[1]}),pos({a[0]-n[0],a[1]-n[1]})},c);
    }
    void path(std::initializer_list<Point> points,float weight=2.5f,Ink c=ink) {
        if(points.size()<2) return;
        for(auto next=points.begin()+1;next!=points.end();++next) stroke(*(next-1),*next,weight,c);
    }
    void text(float x,float y,std::string_view text,float size,Ink c=ink,int face=1) {
        ui.label(originX+x*scale,originY+y*scale,text,size*scale,c,face);
    }
    void center(float x,float y,std::string_view content,float size,Ink c=ink,int face=1) {
        text(x-ui.measure(content,size,face)*.5f,y,content,size,c,face);
    }
    void bubble(std::string_view words) {
        // The full balloon stays in the reserved header strip above every character.
        const float width=ui.measure(words,14,3)+32;
        const float x=838-width,y=79;
        triangle({x+34,y+25},{x+57,y+25},{x+39,y+38},ink);
        triangle({x+39,y+24},{x+53,y+24},{x+41,y+34},cream);
        card(x,y,width,29,11,cream,2);
        text(x+16,y+19,words,14,ink,3);
    }
    void dot(float x,float y,Ink c=amber) {
        disc(x,y,10+2*wave(5,x*.012f),color(0xffedb1,.5f));
        disc(x,y,6,ink);disc(x,y,4,c);
    }
    void pointer(float x,float y) {
        triangle({x,y},{x+23,y+13},{x+10,y+22},ink);
        triangle({x+3,y+4},{x+19,y+14},{x+10,y+18},cream);
        stroke({x+12,y+16},{x+18,y+26},4,ink);
    }
    void backdrop(const Beat& beat,int chapter);
    void cast(float x,float ground,float s,Cast who,CartoonPose pose={});
    void vignette(int chapter,float t);
    void glass(std::size_t firstVertex);
    void timer(const Screen& playback,int chapter);

private:
    Interface& ui;
    float originX,originY,scale,seconds;
    bool reduced;
    float wave(float speed,float phase=0) const {return reduced ? 0.f : std::sin(seconds*speed+phase);}
    void window(float x,float y,bool night=false);
    void door(float x,float y,std::string_view sign,Ink paint,bool open=false);
    void bed(float x,float y);
    void bench(float x,float y,float width);
    void clipboard(float x,float y,std::string_view title,int ticks);
    void coin(float x,float y);
    void tray(float x,float y);
};

void TutorialArt::backdrop(const Beat& beat,int chapter) {
    round(57,66,810,501,37,beat.sky);
    round(68,151,788,291,20,beat.wall);
    const bool tiled=chapter==4 || chapter==9;
    box(76,319,772,112,color(0xffedbc,.37f));
    box(76,284,772,43,color(0x688d80,tiled ? .18f : .11f));
    if(tiled) {
        for(int i=0;i<24;++i) stroke({82+i*33.f,233},{82+i*33.f,327},1,color(0x5a786c,.21f));
        for(float y:{233.f,264.f,296.f,327.f}) stroke({76,y},{848,y},1,color(0x5a786c,.26f));
    }
    box(76,315,772,4,color(0xf7eec4,.54f));
    box(76,335,772,6,color(0x50665c,.24f));
    for(int i=0;i<9;++i) stroke({112+i*88.f,342},{85+i*96.f,429},1.2f,color(0x4b625b,.20f));
    for(int i=0;i<42;++i) {
        const float x=80+float((i*133+35)%760),y=160+float((i*71+19)%260);
        stroke({x,y},{x+2.5f,y+1.5f},.9f,color(0x77654b,.29f));
    }
    card(94,82,110,22,9,cream,1.5f);
    text(105,97,"ORIENTATION",11);
    text(96,136,beat.title,31,ink,2);
    const auto tab="CHANNEL "+std::to_string(chapter+1);
    text(824-ui.measure(tab,10,1),135,tab,10,shade);
    bubble(beat.joke);
}

void TutorialArt::window(float x,float y,bool night) {
    card(x,y,144,97,12,oak,3);
    round(x+8,y+8,128,80,7,night ? color(0x495876) : color(0x93bfc2));
    const float drift=wave(.62f)*10;
    if(night) {
        disc(x+101,y+31,14,cream);disc(x+106,y+26,13,color(0x495876));
        for(int i=0;i<6;++i) disc(x+18+i*19,y+19+(i*29)%43,1+float(i%2)*.6f,amber);
    } else {
        disc(x+102,y+32,15,amber);
        oval(x+48+drift,y+45,28,9,cream);disc(x+42+drift,y+41,11,cream);
        triangle({x+11,y+87},{x+66,y+58},{x+130,y+87},teal);
        triangle({x+27,y+87},{x+102,y+60},{x+132,y+87},mint);
    }
    for(float bar:{36,71,106}) stroke({x+bar,y+7},{x+bar,y+89},4,shade);
    stroke({x+7,y+53},{x+136,y+53},3,shade);
    round(x-7,y+89,158,11,4,ink);round(x-5,y+90,154,4,2,oak);
}
void TutorialArt::door(float x,float y,std::string_view sign,Ink paint,bool open) {
    card(x-7,y-7,141,230,11,shade,3);
    card(x,y,127,218,7,open ? color(0x425558) : paint,2.7f);
    if(open) {
        triangle({x+4,y+5},{x+50,y+25},{x+4,y+215},paint);
        triangle({x+50,y+25},{x+50,y+197},{x+4,y+215},paint);
    }
    const float left=open ? x+52 : x+17;
    card(left,y+27,open ? 68 : 94,28,6,cream);
    center(left+(open ? 34 : 47),y+45,sign,11);
    if(!open) {
        card(x+17,y+80,93,105,6,paint,1.4f);
        stroke({x+24,y+92},{x+94,y+92},1.5f,color(0xfff5d1,.44f));
        disc(x+101,y+136,6,ink);disc(x+102,y+135,4,amber);
    }
}
void TutorialArt::bed(float x,float y) {
    card(x-12,y+15,256,57,10,shade,3);
    stroke({x-7,y+63},{x-10,y+89},7,ink);stroke({x+232,y+63},{x+235,y+89},7,ink);
    card(x-3,y+5,236,52,11,cream);
    card(x+65,y+3,168,50,10,teal);
    for(int i=0;i<6;++i) path({{x+70+i*24.f,y+8},{x+82+i*24.f,y+24},{x+75+i*24.f,y+45}},1.2f,mint);
    card(x+8,y,63,25,9,cream,2);
}
void TutorialArt::bench(float x,float y,float width) {
    stroke({x+11,y+9},{x+7,y+76},9,ink);
    stroke({x+width-11,y+9},{x+width-7,y+76},9,ink);
    card(x,y,width,21,5,oak,2.5f);
    stroke({x+12,y+6},{x+width-17,y+6},1.7f,amber);
}
void TutorialArt::clipboard(float x,float y,std::string_view title,int ticks) {
    card(x,y,168,190,12,oak,3);
    card(x+9,y+10,150,170,7,cream,2);
    card(x+53,y-4,62,19,6,amber);
    center(x+84,y+42,title,14);
    for(int i=0;i<3;++i) {
        const float row=y+61+i*34.f;
        card(x+20,row,15,15,3,cream,1.3f);
        stroke({x+47,row+4},{x+134,row+4},2.3f,shade);
        stroke({x+47,row+12},{x+106,row+12},1.5f,oak);
        if(i<ticks) path({{x+22,row+7},{x+27,row+12},{x+38,row-5}},3.1f,teal);
    }
}
void TutorialArt::coin(float x,float y) {
    disc(x,y,12,ink);disc(x,y,10,amber);disc(x-1,y-1,7,color(0xffd885));
    center(x,y+4,"C",11,shade);
}
void TutorialArt::tray(float x,float y) {
    card(x-3,y+8,99,16,6,denim,2);
    oval(x+30,y+5,23,9,ink);oval(x+30,y+4,20,7,cream);
    oval(x+29,y+3,11,4,mint);oval(x+37,y+2,6,4,peach);
    card(x+56,y-2,20,14,4,amber,1.7f);disc(x+85,y+3,5,brick);
}

void TutorialArt::cast(float x,float ground,float s,Cast who,CartoonPose pose) {
    const float bounce=std::abs(wave(8))*pose.stride*4+wave(2.8f,x*.021f)*1.7f;
    const float swing=wave(8)*pose.stride;
    const float dir=pose.left ? -1.f : 1.f;
    const float drop=pose.sit*27-bounce;
    const float head=pose.lean*14;
    const auto p=[&](float a,float b) {return Point{x+a*s*dir,ground+b*s};};
    const auto segment=[&](Point a,Point b,float w,Ink c) {stroke(a,b,w*s,c);};
    const auto limb=[&](Point a,Point b,Point c,float w,Ink fill) {
        segment(a,b,w+4,ink);segment(b,c,w+4,ink);
        disc(b[0],b[1],(w+4)*s*.5f,ink);
        segment(a,b,w,fill);segment(b,c,w,fill);disc(b[0],b[1],w*s*.5f,fill);
    };
    const auto face=[&](float a,float b,float width,float height,Ink c) {
        const auto at=p(a+head,b+drop);oval(at[0],at[1],width*s,height*s,c);
    };
    oval(x+3,ground-1,43*s,8*s,color(0x3b4943,.20f));
    for(float leg:{-1.f,1.f}) {
        const auto hip=p(leg*10,-59+drop);
        const float stride=leg*swing;
        const auto knee=p(leg*12+stride*16+pose.sit*26,-32+pose.sit*3);
        const auto foot=p(leg*14+stride*29+pose.sit*24,-5-std::max(0.f,stride)*8);
        limb(hip,knee,foot,10,who.officer ? shade : who.trousers);
        round(foot[0]-(dir<0 ? 12 : 6)*s,foot[1]-4*s,18*s,8*s,3*s,who.shoes);
    }
    const auto back=p(-17,-105+drop);
    limb(back,p(-29,-87+drop),p(-28-swing*12,-67+drop),9,who.shirt);
    const float tilt=pose.lean*6;
    card(x-(22-tilt*dir)*s,ground+(-118+drop)*s,44*s,65*s,13*s,who.shirt,2.8f*s);
    segment(p(-16+tilt,-109+drop),p(-16+tilt,-65+drop),2,color(0xffebce,.37f));
    segment(p(-2+tilt,-108+drop),p(1+tilt,-60+drop),1.7,color(0x514738,.55f));
    segment(p(-8+tilt,-115+drop),p(1+tilt,-108+drop),1.8,ink);
    segment(p(9+tilt,-115+drop),p(1+tilt,-108+drop),1.8,ink);
    if(who.officer) {
        const auto badge=p(11,-97+drop);disc(badge[0],badge[1],4*s,amber);
    }
    face(0,-146,27,26,ink);face(1,-144,24,23,who.skin);
    face(-22,-145,6,7,who.skin);face(-4,-163,23,10,who.hair);
    face(-17,-157,9,11,who.hair);
    if(who.officer) {
        face(-2,-165,27,8,denim);face(4,-160,26,3,ink);face(5,-166,3,3,amber);
    }
    if(who.beard) face(3,-131,15,6,who.hair);
    const bool blink=!reduced && std::fmod(seconds+x*.014f,4.2f)<.16f;
    for(float eye:{-7,11}) face(eye,-146,2.5f,blink ? .7f : 3.f,ink);
    if(who.glasses) {
        for(float eye:{-7.f,11.f}) {
            const auto at=p(eye+head,-146+drop);
            oval(at[0],at[1],7.4f*s,5.8f*s,ink);
            oval(at[0],at[1],5.9f*s,4.2f*s,color(0x94ada8));
            face(eye,-146,1.8f,blink ? .6f : 2.3f,ink);
        }
        segment(p(head,-146+drop),p(head+4,-146+drop),1.5f,ink);
    }
    for(float eye:{-7.f,11.f}) {
        const float tilt=(eye>0 ? 1 : -1)*pose.expression*3;
        segment(p(eye-4+head,-154+drop-tilt),p(eye+4+head,-154+drop+tilt),1.6,who.hair);
    }
    segment(p(9+head,-143+drop),p(14+head,-136+drop),1.4,ink);
    face(7,-131,5.f,pose.talking ? 2.f+1.5f*std::abs(wave(13)) : 1.1f,ink);
    if(pose.expression!=0) for(float sign:{-1.f,1.f})
        segment(p(7+head,-131+drop),p(7+head+sign*7,-131+drop-3*pose.expression),1.8,ink);
    const auto hand=p(25+swing*11+pose.reach*37,-65+drop-pose.lift*51);
    limb(p(16+tilt,-106+drop),p(33+pose.reach*11,-86+drop-pose.lift*7),hand,9,who.shirt);
    disc(hand[0],hand[1],6.2f*s,ink);disc(hand[0],hand[1],4.7f*s,who.skin);
    if(pose.held==HeldProp::Spoon) {
        const Point tip{hand[0]-dir*13*s,hand[1]-9*s};
        segment(hand,tip,2.8,shade);
        oval(tip[0],tip[1],4.4f*s,2.9f*s,denim);
    } else if(pose.held==HeldProp::Pencil) {
        const Point tip{hand[0]+dir*8*s,hand[1]+11*s};
        segment({hand[0]-dir*7*s,hand[1]-9*s},tip,3,shade);
        segment(hand,tip,1.7,amber);
    } else if(pose.held==HeldProp::Parcel) {
        const float left=hand[0]+(dir<0 ? -18.f : -3.f)*s;
        card(left,hand[1]-13*s,21*s,20*s,3*s,oak,2*s);
        round(left+7*s,hand[1]-12*s,6*s,17*s,1.5f*s,amber);
    } else if(pose.held==HeldProp::Key) {
        const Point tip{hand[0]+dir*19*s,hand[1]-3*s};
        disc(hand[0],hand[1],6*s,amber);disc(hand[0],hand[1],3*s,shade);
        segment(hand,tip,3,amber);segment(tip,{tip[0],tip[1]+6*s},3,amber);
    } else if(pose.held==HeldProp::Tool) {
        const Point tip{hand[0]+dir*17*s,hand[1]-20*s};
        segment(hand,tip,5,oak);
        segment({tip[0]-dir*9*s,tip[1]-5*s},{tip[0]+dir*7*s,tip[1]+6*s},7,denim);
    }
}

void Interface::portrait(float x,float ground,float scale,int actor,bool speaking,bool reduced,const Game* game) {
    TutorialArt art(*this,x,ground,scale,uiSeconds_,reduced);
    Cast who=actor<0 ? eli : Game::isWarden(actor) ? guard : (actor%2 ? noa : vic);
    if(actor>=0) {
        constexpr std::array skin{color(0xbd815a),color(0xe6b98d),color(0x835943),color(0xd49a74),color(0xa06d54)};
        who.skin=skin[actor%skin.size()];
        if(!who.officer) {constexpr std::array shirts{teal,plum,peach,denim};who.shirt=shirts[actor%shirts.size()];}
    }
    float expression=0,lean=0,reach=.12f;
    if(game && actor>=0) {
        auto fabric=[](float r,float g,float b){return Ink{std::sqrt(r),std::sqrt(g),std::sqrt(b),1};};
        const auto skin=std::array{Vec{.45f,.25f,.16f},Vec{.26f,.152f,.099f},Vec{.57f,.342f,.22f},Vec{.39f,.20f,.129f},Vec{.49f,.30f,.20f}}[actor%5];
        who.skin=fabric(skin.x,skin.y,skin.z);
        who.beard=actor%4==2;
        who.glasses=!who.officer && actor%5==1;
        who.shoes=fabric(.056f,.083f,.082f);
        if(who.officer) who.shirt=fabric(.095f,.14f,.21f);
        if(!who.officer) {
            who.trousers=fabric(.079f,.097f,.098f);
            who.shirt=std::array{fabric(.116f,.231f,.29f),fabric(.20f,.33f,.28f),fabric(.32f,.151f,.069f),fabric(.19f,.235f,.232f)}[actor%4];
            if(const auto* stock=game->personalGifts(actor)) for(int n=0;n<garmentCount;++n) if(stock->clothes[n].state==GarmentState::InLocker) {
                auto& c=garments[n].colour;auto& dye=garments[n].kind==GarmentKind::Top ? who.shirt : garments[n].kind==GarmentKind::Shoes ? who.shoes : who.trousers;
                dye=fabric(c[0],c[1],c[2]);
            }
        }
        auto& life=game->socialLife();
        if(life.chatActor==actor) {
            expression=life.stage==Game::ChatStage::Refused ? -.9f : life.stage==Game::ChatStage::Answered ? .92f : .34f;
            lean=expression*.32f;reach=expression<0 ? .52f : .20f;
        } else if(life.caller==actor) {lean=.25f;expression=.45f;reach=.45f;}
    }
    art.cast(0,0,1,who,{.reach=reach,.lift=speaking ? .34f : .15f,.lean=lean,.left=actor>=0,.talking=speaking,.expression=expression});
}

void Interface::galleryTelevision(const Game& game,const Screen& ui,Rect b,int actor) {
    const auto& map=game.plan();
    const auto& motion=game.field().clock.motion;
    const auto& prison=game.prisonMap();
    const auto& feed=actor<0 ? prison.eliFeed : prison.actors[actor].feed;
    const bool global=prison.outside || prison.room>=0 || feed.lost();
    const auto action=global && (feed.lost() || game.tick()<feed.until) ? feed.action : FeedAction::Idle;
    auto& playback=feeds_[actor<0 ? actorCount : actor];
    if(playback.start!=feed.start || playback.serial!=feed.serial) playback={feed.start,feed.serial,uiSeconds_};
    const float duration=std::clamp(float(feed.until-feed.start)/stepsPerSecond,.25f,1.9f);
    const float beat=ui.reduced ? .53f : saturate(std::max(float(game.tick()-feed.start)/stepsPerSecond,uiSeconds_-playback.shownAt)/duration);
    GalleryBody place;
    if(global) {
        const auto p=actor<0 ? prison.position : prison.actors[actor].position;
        const auto past=actor<0 ? prison.previous : prison.actors[actor].previous;
        place.x=p.x;place.y=p.y;place.previousX=past.x;place.previousY=past.y;
        place.running=actor<0 ? (prison.keys&gallerySprint) && prison.breath>1100 :
            prison.actors[actor].searching || prison.actors[actor].running;
        place.winded=actor<0 && prison.breath<=1100;
    }
    const auto& body=global ? place : actor<0 ? motion.eli : motion.crew[actor];
    const bool pursued=global && (actor<0 ? prison.watcher>=0 : prison.actors[actor].pursuitUntil>game.tick());
    const bool alarm=global ? pursued || (prison.alarm && (actor<0 || prison.actors[actor].floor==prison.floor)) : game.field().noticed;
    const bool open=global ? !alarm : game.lawfulSurvey();
    const bool stopped=actor<0 ? game.encounters().duel>=0 : map.members[actor].state==Caught;
    const bool safe=actor>=0 && (global ? prison.actors[actor].room>=0 : map.members[actor].state==Clear);
    const float elapsed=ui.reduced ? 0.f : uiSeconds_;
    const float pulse=ui.reduced ? .6f : .5f+.5f*std::sin(elapsed*5+actor*.3f);
    const bool moving=body.x!=body.previousX || body.y!=body.previousY;
    const float direction=body.x<body.previousX ? -1.f : 1.f;
    const bool crew=actor>=0;
    const Rect glass=crew ? Rect{b.x+2,b.y+2,b.w-4,b.h-25} : Rect{b.x+8,b.y+8,b.w-16,b.h-37};
    if(crew) illustratedCard(b,color(0x485b54),5);
    else {
        illustratedCard(b,color(0xa36a4e),10);
        round({b.x+4,b.y+4,b.w-8,b.h-7},8,color(0xcb9567));
        round({glass.x-2,glass.y-2,glass.w+4,glass.h+4},8,color(0x242e29));
    }
    if(global && feed.lost()) {
        round(glass,4,color(0x313638));
        const int columns=crew ? 23 : 43,rows=crew ? 7 : 14;
        const float dw=(glass.w-6)/columns,dh=(glass.h-5)/rows;
        const unsigned frame=ui.reduced ? 1u : unsigned(uiSeconds_*14);
        for(int j=0;j<rows;++j) for(int i=0;i<columns;++i) {
            unsigned n=frame*0x9e3779b9u+unsigned(i*213+j*379)+unsigned((actor+1)*23);
            n=(n^(n>>14))*0x85ebca6bu;n^=n>>13;
            const float v=.2f+.44f*float(n&255)/255;
            rect({glass.x+3+i*dw,glass.y+2.5f+j*dh,dw-.4f,dh-.5f},Ink{v*.97f,v,v*1.04f,.8f});
        }
        const std::string_view loss=feed.action==FeedAction::Dead ? "Deceased" : feed.action==FeedAction::Caught ? "Detained" : "Disconnected";
        const float width=std::min(glass.w-8,crew ? 76.f : 145.f),height=crew ? 16.f : 36.f;
        const Rect tag{glass.x+(glass.w-width)*.5f,glass.y+(glass.h-height)*.5f,width,height};
        round(tag,3,color(0x20272a,.95f));
        const float size=crew ? 8.f : 13.f;
        label(tag.x+(tag.w-measure("SIGNAL LOST",size,1))/2,tag.y+(crew ? 11 : 15),"SIGNAL LOST",size,color(0xf9d9b7),1);
        const std::string who=actor<0 ? "Eli Mercer" : feed.name.empty() ? game.personName(actor) : feed.name;
        if(!crew) label(tag.x+(tag.w-measure(loss,10,1))/2,tag.y+29,loss,10,color(0xf2a389),1);
        label(b.x+7,b.y+b.h-(crew ? 13 : 12),who,crew ? 9.f : 10.f,color(0xf6ddb6),1);
        if(crew) label(b.x+7,b.y+b.h-3,loss,8,color(0xf2a389),1);
        return;
    }
    round(glass,crew ? 3 : 6,alarm ? color(0x73524c) : open ? color(0x759b87) : color(0x586e70));
    const float sway=(body.x+body.y)/(float(galleryUnit)*3);
    for(int i=0;i<4;++i) {
        const float pole=glass.x+11+i*(glass.w-17)/4+std::sin(sway+i)*4;
        rect({pole,glass.y+6,crew ? 2.f : 4.f,glass.h-12},alarm ? color(0xcf7970,.46f+.23f*pulse) : color(0xb4d3ae,.34f));
        if(!crew) rule(pole+4,glass.y+glass.h-10,7,color(0x334f47,.48f));
    }
    const float lower=glass.y+glass.h;
    const auto lamp=alarm ? color(0xfb9a72,.40f+.28f*pulse) : color(0xdce6b5,.56f);
    const float vanishing=glass.x+glass.w*.54f;
    rule(glass.x+5,glass.y+glass.h*.65f,glass.w-10,color(0x203a34,.48f));
    polygon({{glass.x+5,lower-3},{vanishing,glass.y+glass.h*.61f},{glass.x+glass.w-4,lower-3}},color(0x273b37,.29f));
    const float lightX=glass.x+glass.w*.19f;
    round({lightX-5,glass.y+8,10,4},2,lamp);
    polygon({{lightX-5,glass.y+10},{lightX+5,glass.y+10},{lightX+20,lower-3},{lightX-19,lower-3}},color(0xffe8b7,.12f));
    const float tight=crew ? .32f : .69f;
    const float phase=body.running ? 13.f : 8.f;
    const float bob=moving && !ui.reduced ? std::sin(elapsed*phase)*2.3f : 0.f;
    const float portraitX=glass.x+glass.w*(crew ? .50f : .36f)+bob*direction;
    if(moving && body.running && !ui.reduced) {
        for(int i=0;i<5;++i) {
            const float sweep=std::fmod(elapsed*(pursued ? 1.7f : 1.2f)+i*.19f,1.f);
            const float offset=direction>0 ? 1.f-sweep : sweep;
            const float x=glass.x+6+offset*(glass.w-27);
            round({x,glass.y+10+(glass.h-18)*i/4,7+11*sweep,1.3f},1,color(0xffedb9,.21f+.13f*pulse));
        }
    }
    const float bump=action==FeedAction::ForceDoor && !ui.reduced ? std::sin(beat*55.f)*4.f*std::sin(beat*pi) : 0.f;
    TutorialArt art(*this,portraitX+bump,lower+(crew ? 26.f : 31.f+tight*20),1.f,
        elapsed*(body.running ? 1.38f : 1.f)+actor*.13f,ui.reduced);
    const bool officer=actor>=0 && Game::isWarden(actor);
    Cast who=actor<0 ? eli : officer ? guard : (actor%2 ? noa : vic);
    auto fabric=[](float r,float g,float b){return Ink{std::sqrt(r),std::sqrt(g),std::sqrt(b),1};};
    if(actor>=0) {
        who.skin=std::array{fabric(.45f,.25f,.16f),fabric(.26f,.152f,.099f),fabric(.57f,.342f,.22f),
            fabric(.39f,.20f,.129f),fabric(.49f,.30f,.20f)}[actor%5];
        if(!officer) who.shirt=std::array{fabric(.116f,.231f,.29f),fabric(.20f,.33f,.28f),fabric(.32f,.151f,.069f),fabric(.19f,.235f,.232f)}[actor%4];
        who.glasses=actor%5==1;who.beard=actor%4==2;
        if(const auto* stock=officer ? nullptr : game.personalGifts(actor)) for(int id=0;id<garmentCount;++id)
            if(garments[id].kind==GarmentKind::Top && stock->clothes[id].state==GarmentState::InLocker) {
                const auto& c=garments[id].colour;
                who.shirt=fabric(c[0],c[1],c[2]);
            }
    } else if(int id=game.wornGarment(0);id>=0 && id<garmentCount) {
        const auto& c=garments[id].colour;
        who.shirt=fabric(c[0],c[1],c[2]);
    }
    const auto begin=vertices_->size();
    const float expression=stopped ? -.95f : body.winded ? -.63f : alarm ? -.34f : open || safe ? .53f : .1f;
    CartoonPose pose{.reach=body.running ? .37f : stopped ? .10f : .16f,
        .lift=moving ? .32f+bob*.05f : .23f,.stride=moving ? .55f : 0.f,
        .lean=body.running ? .8f : stopped ? -.26f : body.winded ? .4f : .10f,
        .left=direction<0,.talking=body.winded || stopped,.expression=expression};
    const float swing=ui.reduced ? .68f : std::abs(std::sin(beat*pi*2.25f));
    std::string event;
    switch(action) {
        case FeedAction::PickUp:
            event=crew || feed.subject<0 || feed.subject>=int(findNames.size()) ? "Picking up an item" : std::string("Picked up ")+findNames[feed.subject];pose.sit=.53f*std::sin(beat*pi);pose.lean=.85f;pose.reach=.61f;
            pose.lift=.10f+.43f*beat;pose.held=beat>.37f ? HeldProp::Parcel : HeldProp::None;
            if(beat<.50f) round({portraitX+10,lower-11,12,7},2,color(0xc3a374));
            break;
        case FeedAction::Unlock: event="Turning the key";pose.held=HeldProp::Key;pose.reach=.50f+.16f*swing;pose.lean=.37f;pose.lift=.49f+.12f*swing;break;
        case FeedAction::ForceDoor: event="Forcing the door";pose.reach=.52f*swing;pose.lift=.34f+.44f*swing;pose.expression=-.79f;pose.lean=.55f+.50f*swing;pose.held=HeldProp::Tool;break;
        case FeedAction::OpenDoor: event="Opening the door";pose.reach=.57f;pose.lift=.53f;pose.stride=beat*.70f;break;
        case FeedAction::SlipOut: event="Slipping away";pose.lean=.47f;pose.sit=.24f;pose.stride=.48f;break;
        case FeedAction::Stairs: event="Taking the stairs";pose.stride=.91f;pose.lean=.52f;pose.lift=.40f;break;
        case FeedAction::Speak: event="Talking";pose.reach=.28f+.32f*swing;pose.lift=.30f+.19f*swing;pose.talking=actor>=0 ? beat>.2f : beat<.65f;break;
        case FeedAction::Listen:
            event="Listening";pose.lean=.22f+.28f*swing;pose.lift=.12f+.26f*swing;pose.talking=false;break;
        case FeedAction::Whistle: event="Calling the crew";pose.lift=.89f;pose.reach=.12f;pose.talking=beat<.64f;break;
        case FeedAction::Fight: event="In a confrontation";pose.lift=.59f;pose.reach=.18f+.55f*swing;pose.lean=.62f;pose.expression=-.85f;break;
        case FeedAction::Search: event="Searching";pose.lift=.46f;pose.stride=.65f;pose.lean=.41f;break;
        case FeedAction::Dig: event="Working underground";pose.sit=.37f;pose.reach=.5f;pose.lift=.45f+.15f*(ui.reduced ? .4f : std::sin(elapsed*8));pose.held=HeldProp::Tool;pose.lean=.72f;break;
        case FeedAction::Surrender: event="Hands up";pose.lift=1.17f;pose.reach=.12f;pose.lean=-.43f;pose.expression=-.81f;break;
        default: break;
    }
    const bool usesDoor=action==FeedAction::OpenDoor || action==FeedAction::Unlock || action==FeedAction::ForceDoor;
    if(usesDoor) {
        const float w=std::min(glass.w*.25f,26.f),h=glass.h*.69f;
        const float dx=std::min(glass.x+glass.w-w-4,portraitX+14+bump),dy=lower-h-3;
        round({dx,dy,w,h},3,color(0x302d29));
        const float opening=action==FeedAction::ForceDoor ? smooth(saturate((beat-.46f)*3)) : smooth(saturate((beat-.32f)*2));
        rect({dx+2,dy+2,(w-4)*(1-.67f*opening),h-4},color(alarm ? 0x997062 : 0x81947d));
        point(dx+3+(w-7)*(1-.67f*opening),dy+h*.61f,crew ? 1.3f : 2.f,color(0xffdb89));
    }
    if(action==FeedAction::ForceDoor && !ui.reduced && beat>.32f && beat<.88f) {
        for(int i=0;i<6;++i) {
            const float hit=std::fmod(beat*3+i*.11f,1.f);
            const float x=std::clamp(portraitX+17+hit*(9+i*2),glass.x+5,glass.x+glass.w-6);
            point(x,lower-12-hit*(9+i%3*4),1.25f+(i%2)*.55f,color(0xf7bd79,(1-hit)*.8f));
        }
    }
    if(action==FeedAction::Stairs) for(int i=0;i<4;++i) {
        const float x=std::clamp(portraitX-18+i*7+beat*3,glass.x+4,glass.x+glass.w-15);
        round({x,lower-5-i*3,12,3},1,color(0xb4a887,.75f));
    }
    if(pursued && action==FeedAction::Idle) {
        const float offset=crew ? 21.f : 41.f;
        TutorialArt chase(*this,portraitX-offset,lower+(crew ? 25.f : 33.f+tight*20),1.f,elapsed*1.16f,ui.reduced);
        chase.cast(0,0,tight*.83f,guard,{.reach=.40f,.lift=.30f,.stride=.78f,.lean=.78f,.left=direction<0,.expression=-.78f});
    }
    art.cast(0,0,tight,who,pose);
    if(action==FeedAction::Whistle || action==FeedAction::Speak) {
        const float gap=crew ? 2.5f : 4.7f;
        for(int i=0;i<3;++i) point(portraitX+i*gap+12,glass.y+11-i*.7f,crew ? 1.25f : 1.8f,
            color(0xffe6aa,.3f+.5f*std::abs(std::sin(elapsed*7-i*.9f))));
    }
    for(auto i=begin;i<vertices_->size();++i) {
        auto& v=(*vertices_)[i];
        v.x=std::clamp(v.x,(glass.x+1)*scale_,(glass.x+glass.w-1)*scale_);
        v.y=std::clamp(v.y,(glass.y+1)*scale_,(lower-1)*scale_);
    }
    if(!ui.reduced && !crew) {
        for(float y=glass.y+4;y<lower-2;y+=4) rule(glass.x+4,y,glass.w-8,color(0x17201f,.15f));
        rect({glass.x+4,glass.y+3+std::fmod(elapsed*21,glass.h-9),glass.w-8,2},color(0xd4e9c8,.20f));
    }
    const float statusX=glass.x+glass.w*.57f;
    const std::string status=!event.empty() ? event : stopped ? (actor<0 ? "Stopped by patrol" : "Detained") : safe ? (global ? "Indoors" : "At the exit") :
        body.winded ? "Out of breath" : pursued ? "Evading the patrol" : body.running ? "Running" : moving ? "Moving" : alarm ? "On alert" : "Taking stock";
    const auto colour=stopped || alarm ? color(0xffaa81) : color(0xe1efc4);
    if(crew) {
        const auto shortLabel=[&](std::string words,float y,float size,Ink shade) {
            const float available=b.w-10;
            if(measure(words,size,1)>available) {
                do {words.pop_back();} while(!words.empty() && measure(words+"...",size,1)>available);
                words+="...";
            }
            label(b.x+5,y,words,size,shade,1);
        };
        if(actor==map.leader) {
            round({glass.x+4,glass.y+3,24,11},2,color(0x253a34));
            label(glass.x+7,glass.y+11,"Lead",8,color(0xffe2a7),1);
        }
        shortLabel(game.personName(actor),b.y+b.h-13,10,color(0xf6ddb6));
        shortLabel(std::string(status),b.y+b.h-3,9,colour);
        return;
    }
    const float size=12.f;
    point(statusX+4,glass.y+16,3,colour);
    float baseline=glass.y+33;
    for(const auto& text:wrap(status,size,glass.w*.40f,2)) {
        label(statusX,baseline,text,size,colour,1);
        baseline+=size+2;
    }
    round({b.x+8,b.y+b.h-25,b.w-16,18},4,color(0x342f2c));
    std::string name=actor<0 ? "Eli Mercer" : game.personName(actor)+(actor==map.leader ? " / Lead" : "");
    label(b.x+13,b.y+b.h-12,name,10,color(0xf6ddb6),1);
    point(b.x+b.w-16,b.y+b.h-16,2.7f,colour);
}

void TutorialArt::vignette(int chapter,float t) {
    const auto stepping=[&](float start,float end) {
        return ease(t,start,start+.6f)*(1-ease(t,end-.8f,end));
    };
    constexpr float floor=419;
    switch(chapter) {
    case 0: {
        window(146,190);bed(143,318);door(687,192,"CELL 07",teal,t<4.6f);
        const float entry=ease(t,.35f,5.8f);
        cast(mix(698.f,439.f,entry),floor,1.17f,eli,{.reach=.22f,.lift=.3f+wave(3)*.12f,
            .stride=stepping(.35f,5.8f),.left=t<5.9f,.talking=t>5.9f});
        card(306,212,92,62,10,cream);
        center(352,235,"ADMISSION",11);center(352,257,"DAY ONE",15,brick);
        const float wobble=wave(4)*2;
        card(300,382+wobble,69,35,8,oak);card(317,373+wobble,32,14,6,amber,2);
        break;
    }
    case 1: {
        window(353,172);bed(604,322);door(714,173,"LOCKER",oak);
        card(126,258,119,37,7,cream);stroke({186,287},{186,355},12,denim);
        stroke({185,263},{186,237},7,shade);stroke({186,237},{167,237},7,shade);
        round(126,281,120,18,7,teal);
        bench(367,347,131);
        const bool sink=t<7.2f;
        const float x=sink ? mix(485.f,228.f,ease(t,.35f,3.3f)) : mix(228.f,366.f,ease(t,7.2f,10.6f));
        const float wash=ease(t,3.1f,4.1f)*(1-ease(t,6.5f,7.f));
        const float sip=ease(t,10.5f,11.6f)*(1-ease(t,12.7f,13.7f));
        for(int i=0;i<6 && wash>.15f;++i) {
            const auto drop=reduced ? float(i)/6 : std::fmod(t*2.4f+i*.17f,1.f);
            oval(166+float(i%3)*3,242+drop*36,1.7f,3.4f*wash,denim);
        }
        cast(x,floor,1.01f,eli,{.reach=wash*.91f+ease(t,10,10.7f)*(.75f-sip*.59f),
            .lift=wash*1.34f+sip*1.4f,.stride=stepping(.35f,3.3f)+stepping(7.2f,10.6f),
            .lean=wash*.23f,.left=sink});
        card(416-sip*13,316-sip*46,24,30,6,mint);
        dot(190,257);dot(446,334);dot(756,277);
        const auto target=t<7.2f ? Point{190,257} : t<11.f ? Point{446,334} : Point{756,277};
        pointer(target[0]+9,target[1]+4);
        const float menuX=t<7.2f ? 122 : t<11.f ? 372 : 688;
        card(menuX,166,135,50,8,cream,2);
        text(menuX+12,184,t<7.2f ? "Wash hands" : t<11.f ? "Drink water" : "Open locker",12);
        text(menuX+12,202,t<7.2f ? "Wash face" : t<11.f ? "Take a small sip" : "Use belongings",11,shade);
        break;
    }
    case 2: {
        const bool night=t>8;
        window(608,176,night);bed(541,320);bench(118,342,125);
        card(145,297,75,45,6,oak);disc(167,319,11,shade);
        stroke({199,317},{211,297},2,ink);
        if(!night) {
            const float x=mix(253.f,493.f,ease(t,1.5f,7.7f));
            cast(x,floor,1.03f,eli,{.reach=.25f,.lift=.2f,.stride=stepping(1.5f,7.7f)});
            dot(x+35,300);
        } else {
            card(617,323,149,46,10,teal,2);
            const float breathe=wave(2.1f)*2;
            oval(587,327,26,18,ink);oval(587,327,23,15,eli.skin);
            oval(571,323,11,13,eli.hair);
            path({{586,325},{591,328},{597,325}},1.7f);
            oval(652,329+breathe,48,15,teal);
            for(int i=0;i<3;++i)
                text(601+i*16,297-i*15+wave(2,i)*4,"z",15+i*4,shade);
        }
        card(89,173,221,105,12,cream);
        text(105,195,"ELI'S ACTION QUEUE",12);
        for(int i=0;i<3;++i) {
            const auto row=205.f+i*20;
            round(102,row,194,17,4,i==int(t/4.2f)%3 ? color(0xc8dab9) : color(0xf5e5ba));
            text(110,row+12,std::array{"Wash hands","Read a few pages","Sleep"}[i],11);
            text(278,row+12,i==int(t/4.2f)%3 ? ">" : "x",11,shade);
        }
        if(night) round(77,156,769,274,16,color(0x243453,.21f));
        break;
    }
    case 3: {
        clipboard(140,185,"WALL TIMETABLE",0);
        door(690,194,"CORRIDOR",denim,t>7.f);
        for(int i=0;i<3;++i) {
            const float y=209+i*44.f;
            card(348,y,151,32,9,i==int(t/4)%3 ? mint : cream);
            disc(363,y+16,4,i==int(t/4)%3 ? teal : brick);
            text(375,y+21,std::array{"Canteen","Common area","Showers"}[i],13);
        }
        const float walk=ease(t,3,12.3f);
        cast(mix(457.f,714.f,walk),floor,1.02f,eli,{.reach=.16f,.lift=.1f,.stride=stepping(3,12.3f)});
        dot(730,317);
        break;
    }
    case 4: {
        const bool seated=t>=7.3f;
        card(102,169,271,65,10,shade);
        center(237,193,"TODAY'S CANTEEN MENU",15,cream);
        for(int i=0;i<3;++i) {
            card(120+79*i,202,75,22,5,cream,1.4f);
            center(157+79*i,217,std::array{"MEAL","SOUP","DESSERT"}[i],10);
        }
        if(!seated) {
            const float walk=ease(t,.8f,6.9f);
            bench(98,318,190);tray(132,298);
            cast(193,365,.84f,doctor,{.reach=.52f,.lift=.14f});
            card(98,327,190,66,6,oak);
            cast(392-92*walk,414,1.05f,eli,{.stride=stepping(.8f,6.9f),.left=true});
            cast(542-80*walk,419,.94f,noa,{.stride=stepping(.8f,6.9f),.left=true});
            cast(689-72*walk,416,.93f,vic,{.stride=stepping(.8f,6.9f),.left=true});
            dot(278,307);
        } else {
            const float lift=.29f+(.5f+.5f*wave(3.5f))*.50f;
            card(362,359,336,31,9,teal);
            cast(434,417,.96f,eli,{.reach=.09f,.lift=lift,.sit=.87f,.held=HeldProp::Spoon});
            cast(609,415,.91f,noa,{.reach=.22f,.lift=.56f,.sit=.9f,.left=true,.talking=true,.held=HeldProp::Spoon});
            bench(346,340,373);tray(446,320);tray(606,319);
            for(int i=0;i<2;++i)
                path({{515+i*10.f,314},{520+i*10.f+wave(3,i)*3,301},{516+i*10.f,291}},1.5f,color(0xfff1d7,.80f));
        }
        break;
    }
    case 5: {
        card(111,170,180,81,10,cream);
        text(129,193,t<8.f ? "TALK AT THE DOT" : "IT'S YOUR CALL",13);
        text(129,217,t<8.f ? "Chat     Trade     Ask for a tip" : "Keep talking or meet privately",11);
        card(718,192,79,65,6,cream);card(745,219,28,19,4,peach,1.8f);
        path({{733,255},{744,277},{766,277},{779,255}},2.3f,shade);
        stroke({732,253},{780,253},5,brick);
        box(109,379,673,2,color(0xfcf1ca,.68f));
        oval(550,403,81,13,color(0xffedc8,.34f));
        const bool pass=t>6.6f;
        const float throwAt=ease(t,7.4f,9.2f),returnAt=ease(t,11.2f,13.4f);
        cast(350,418,1.07f,eli,{.reach=.3f,.lift=pass ? .58f : .35f+wave(4)*.2f,.talking=!pass});
        cast(603,418,1.05f,noa,{.reach=.35f,.lift=pass ? .71f : .23f,.left=true,.talking=!pass});
        cast(765,419,.8f,vic,{.left=true});
        dot(650,273);
        if(pass) {
            const float flight=mix(throwAt,0.f,returnAt);
            const float x=mix(394.f,550.f,flight), y=318-98*std::sin(flight*pi);
            disc(x,y,12,ink);disc(x,y,10,peach);
            path({{x-9,y+3},{x-2,y},{x+2,y-8}},1.2f);
        } else {
            card(445,275,66,29,12,cream);
            for(int i=0;i<3;++i) disc(463+i*14.f,290-.8f*wave(5,i),2.2f,shade);
        }
        break;
    }
    case 6: {
        window(119,180);bench(245,338,233);door(690,190,"CELL 07",teal,true);
        cast(343,417,1.04f,eli,{.reach=.31f,.lift=.41f+wave(6)*.05f,.sit=.72f,.lean=.45f,.held=HeldProp::Pencil});
        cast(mix(685.f,621.f,ease(t,.5f,4.f)),418,1.12f,guard,{.reach=.24f,.lift=.3f,
            .stride=stepping(.5f,4.f),.left=true});
        clipboard(449,202,"WORK APPLICATION",int(t>4)+int(t>6)+int(t>8));
        if(t>10.2f) {
            const float stamp=ease(t,10.2f,11.4f);
            card(468,340-42*(1-stamp),128,42,7,stamp>.85f ? mint : amber);
            center(532,367-42*(1-stamp),stamp>.85f ? "FILED" : "PENDING",15);
        }
        break;
    }
    case 7: {
        door(102,196,"WORKSHOP",denim,true);
        card(530,170,270,100,10,shade);
        center(665,191,"STOCKROOM AUDIT",13,cream);
        const int batch=int(t>7.6f)+int(t>10.4f)+int(t>13.5f);
        center(665,209,std::array{"6 parcels / 6 listed","4 parcels / 6 listed","7 parcels / 6 listed","3 checks accepted"}[batch],11,cream);
        for(int i=0;i<3;++i) {
            card(551+i*77.f,219,75,23,6,i==batch && t>5.f ? mint : cream);
            center(588+i*77.f,234,std::array{"MATCH","SHORT","SURPLUS"}[i],10);
            round(551+i*77.f,251,71,5,2,i<batch ? amber : teal);
        }
        const float travel=ease(t,.4f,5.8f);
        cast(mix(268.f,455.f,travel),floor,1.06f,eli,{.reach=t>6 ? .57f : .08f,
            .lift=t>6 ? .37f+.17f*wave(4.5f) : .06f,.stride=stepping(.4f,5.8f)});
        cast(mix(254.f,344.f,ease(t,.3f,3.8f)),408,.89f,guard,{.stride=stepping(.3f,3.8f)});
        bench(522,340,278);
        for(int i=0;i<3;++i) {
            const float start=5.2f+i*2.8f;
            const float slide=ease(t,start,start+2.4f);
            const float x=mix(521.f+i*7,652.f+i*47,slide);
            const float lift=24*std::sin(slide*pi);
            card(x,302-lift,42,38,5,i<batch ? mint : amber);
            stroke({x+20,305-lift},{x+20,321-lift},2,oak);
        }
        if(t>13.5f) for(int i=0;i<3;++i) coin(573+i*28.f,284-wave(4,i)*5);
        break;
    }
    case 8: {
        card(109,177,219,143,12,oak);
        center(219,203,"PRISON SHOP",16,cream);
        for(int i=0;i<3;++i) {
            card(125+i*62.f,223,54,32,6,std::array{mint,peach,denim}[i]);
            text(138+i*62.f,243,std::array{"SOAP","FOOD","GEAR"}[i],9);
        }
        bench(109,320,219);
        door(675,194,"LOCKER",teal);
        cast(mix(374.f,599.f,ease(t,6.5f,11.f)),floor,1.09f,eli,{.reach=.48f,.lift=.3f,.stride=stepping(6.5f,11.f),.left=t<6.5f});
        if(t<6.5f) coin(300,297-18*wave(3.1f));
        else {
            card(626,366,38,41,5,amber);
            path({{634,367},{634,354},{654,354},{654,367}},2.7f);
        }
        card(492,192,143,78,9,cream);
        text(507,214,"FOR THE CELL",12);
        text(507,236,"Lamp  /  laundry bin",12);
        text(507,253,"Books  /  games",11,shade);
        break;
    }
    case 9: {
        card(126,177,133,62,8,cream);
        box(147,195,9,24,brick);box(139,202,25,9,brick);
        text(171,213,"INFIRMARY",11);
        bench(128,338,215);
        cast(353,412,1.05f,doctor,{.reach=.55f,.lift=.46f+wave(5.5f)*.11f,.talking=true});
        cast(517,417,1.04f,eli,{.reach=.32f,.lift=.29f,.sit=.18f,.lean=.15f,.left=true});
        clipboard(652,193,t<7.4f ? "EXAMINATION" : "CLINIC REPORT",0);
        if(t>7.4f) {
            card(675,328,122,32,5,mint);
            center(736,349,"REST IS ADVISED",10);
        }
        break;
    }
    case 10: {
        door(686,191,t<7 ? "STAFF ONLY" : "COURTYARD",shade);
        bench(115,343,211);
        card(153,292,69,50,7,oak);
        card(161,307,52,17,4,cream,1.4f);
        center(186,319,"STOCK",10);
        cast(362+73*ease(t,7,12.6f),floor,1.03f,eli,{.reach=.23f,.lift=.12f,.stride=stepping(7,12.6f),
            .lean=.23f,.left=t<7});
        cast(685-76*ease(t,3.5f,8),417,1.02f,guard,{.stride=stepping(3.5f,8),.left=true});
        card(107,186,194,65,9,cream);
        center(204,210,t<7.f ? "RESTRICTED STOCK" : "ESCAPE IS A RISK",13,brick);
        center(204,232,t<7.f ? "Expect people to notice." : "So is a failed attempt.",12);
        break;
    }
    case 11: {
        card(151,173,508,208,14,shade);
        for(int i=0;i<7;++i) {
            round(185+i*63,201+(i%2)*55,14,75,4,denim);
            disc(222+i*61,316-(i%2)*34,6,amber);
        }
        const int access=t<5 ? 0 : t<9 ? 1 : 2;
        card(209,182,227,24,5,std::array{mint,amber,peach}[access]);
        center(322,197,std::array{"PUBLIC HOURS / PASS OPEN","CLOSING SOON","CLOSED / PATROL ACTIVE"}[access],10,ink);
        const float phase=ease(t,.4f,12);
        disc(193+411*phase,318-22*std::sin(phase*pi*3),13,ink);
        disc(193+411*phase,317-22*std::sin(phase*pi*3),10,peach);
        disc(505+65*wave(.9f),232,13,brick);
        round(493+65*wave(.9f),220,24,5,2,ink);
        card(597,277,42,57,5,mint);center(618,311,"X",20);
        const bool running=t>=6.f && t<10.f;
        cast(740,416,.80f,eli,{.reach=running ? .38f : .18f,.lift=.35f,.stride=running ? .95f : .25f,.left=true});
        card(669,190,143,52,8,oak);card(677,196,128,34,5,teal);
        center(740,212,running ? "SPRINT" : "RECOVER",11,cream);
        round(686,221,105,3,2,shade);
        const float reserve=t<6 ? 1.f : t<10 ? 1-.18f*(t-6) : std::min(1.f,.28f+(t-10)*.22f);
        round(686,221,105*reserve,3,2,amber);
        break;
    }
    case 12: {
        bench(126,347,215);card(129,180,159,45,8,cream);
        center(207,209,t<7 ? "GYM HOURS" : "YOUR TURN",14);
        const float rep=.5f+.5f*wave(2.7f);
        cast(392,417,1.04f,eli,{.reach=.14f,.lift=.22f+.65f*rep,.talking=t>7});
        cast(621,417,1.03f,vic,{.reach=.24f,.lift=.25f,.left=true});
        for(int i=0;i<3;++i) {
            stroke({158+i*59.f,321},{188+i*59.f,321},5,denim);
            for(float d:{158.f,188.f}) card(d+i*59.f-4,310,9,23,3,shade);
        }
        break;
    }
    case 13: {
        card(133,166,468,215,12,oak);
        card(145,175,444,195,7,cream);
        center(360,203,"CREW ASSIGNMENTS",16);
        for(int i=0;i<3;++i) {
            const float px=166+i*140,py=226+(i%2)*14-4*wave(.8f+i);
            card(px,py,116,76,4,i==0 ? mint : i==1 ? amber : peach);
            disc(px+58,py+4,5,brick);
            center(px+58,py+37,std::array{"SCOUT","CARRY","RECOVER"}[i],13);
            stroke({px+17,py+54},{px+97,py+53},2,shade);
        }
        const float slide=ease(t,2,7);
        disc(201+272*slide,329-18*std::sin(slide*pi),9,denim);
        cast(722,416,.9f,vic,{.reach=.30f+.32f*wave(1.5f),.left=true,.talking=true});
        if(t>8.f) {
            const float y=209+25*(1-ease(t,8,8.5f));
            card(635,y,166,58,10,teal);
            card(648,y+12,22,29,4,oak);
            path({{651,y+12},{654,y+7},{663,y+7},{667,y+12}},2,ink);
            text(682,y+23,"FIELD PACK",11,cream);
            text(682,y+41,"Check the weight",10,cream);
        }
        break;
    }
    case 14: {
        window(627,177);bed(588,327);bench(299,347,207);
        tray(366,327);
        cast(394,418,1.09f,eli,{.reach=.24f,.lift=.25f+.25f*wave(2.5f),.sit=.65f,.talking=true});
        card(105,208,159,117,12,cream);
        text(124,232,"QUICK CONTROLS",13);
        text(124,257,"Right-drag to look",12);
        text(124,280,"Scroll to zoom",12);
        text(124,303,"Space to pause",12);
        if(t>8.2f) {
            const float stamp=ease(t,8.2f,9.f);
            card(575,245-20*(1-stamp),221,42,10,mint);
            center(685,272-20*(1-stamp),"GOOD LUCK, ELI.",17);
        }
        break;
    }
    }
}

void TutorialArt::glass(std::size_t firstVertex) {
    // Bend the picture toward the edges of the glass. Captions and the seek bar stay sharp and readable.
    const auto center=pos({462,302});
    for(std::size_t i=firstVertex;i<ui.vertices_->size();++i) {
        auto& v=(*ui.vertices_)[i];
        const float x=v.x-center[0]*ui.scale_, y=v.y-center[1]*ui.scale_;
        const float nx=x/(400*scale*ui.scale_), ny=y/(253*scale*ui.scale_);
        v.x+=x*.025f*ny*ny;
        v.y+=y*.031f*nx*nx;
    }
    for(int row=74;row<559;row+=4) {
        const float curve=(row-316)/245.f;
        const float inset=7+22*std::pow(curve,6);
        box(57+inset,float(row),810-2*inset,1,color(0x304548,.055f));
    }
    for(int layer=0;layer<4;++layer) {
        const float l=float(layer);
        path({{61+l*3,480},{67+l*3,523},{81+l*3,548},{141,559-l*3}},2.f,color(0x264344,.11f));
        path({{858-l*3,159},{852-l*3,116},{838-l*3,90},{775,73+l*3}},2.f,color(0xfff6cb,.16f));
    }
    if(!reduced) {
        const float y=113+379*std::fmod(seconds*.23f,1.f);
        box(72,y-3,779,13,color(0xeffbd5,.045f));
        box(72,y+2,779,1,color(0xe6ffda,.11f));
    }
}

void TutorialArt::timer(const Screen& playback,int chapter) {
    const float time=playback.tutorialTime, duration=tutorialBeats.back();
    constexpr float x=174,y=539,w=565;
    ui.tutorialTrack_=area(x,y-12,w,26);
    const bool hover=ui.bind(area(x-10,y-12,w+20,26),Command::TutorialTimeline) || playback.tutorialScrubbing;
    card(94,524,737,33,13,color(0x314947),1.6f);
    round(x-3,y-5,w+6,10,5,color(0x202e30));
    round(x,y-3,w,6,3,color(0x658278));
    const float head=x+w*time/duration;
    if(head>x) round(x,y-3,head-x,6,3,amber);
    for(std::size_t i=1;i+1<tutorialBeats.size();++i) {
        const float cue=x+w*tutorialBeats[i]/duration;
        stroke({cue,y-5},{cue,y+5},1.2f,int(i)==chapter ? cream : color(0xa4bca4));
    }
    disc(head,y,hover ? 9.f : 7.5f,ink);disc(head,y,hover ? 6.5f : 5.3f,amber);
    disc(head-1,y-1,2,cream);
    center(133,544,timecode(time),14,cream);
    center(777,544,timecode(duration),14,cream);
}

float Interface::tutorialSeekTime(float cursorX) const {
    return tutorialBeats.back()*saturate((cursorX/scale_-tutorialTrack_.x)/tutorialTrack_.w);
}

void Interface::tutorial(const Screen& ui,Rect screen) {
    const auto chapter=std::clamp(int(std::upper_bound(tutorialBeats.begin(),tutorialBeats.end(),ui.tutorialTime)-
        tutorialBeats.begin()-1),0,int(beats.size())-1);
    const float t=ui.tutorialTime-tutorialBeats[chapter];
    const float length=tutorialBeats[chapter+1]-tutorialBeats[chapter];
    const float fit=std::min((screen.w-18)/1120.f,(screen.h-18)/680.f);
    TutorialArt art(*this,screen.x+(screen.w-1120*fit)*.5f,screen.y+(screen.h-680*fit)*.5f,fit,t,ui.reduced);
    rect(screen,color(0x17292b));
    for(float n=screen.x+14;n<screen.x+screen.w;n+=26)
        rect({n,screen.y,1,screen.h},color(0x6b9180,.16f));

    art.oval(561,644,540,22,color(0x101819,.62f));
    art.round(91,581,76,56,10,ink);art.round(952,581,76,56,10,ink);
    art.card(23,27,1075,592,39,color(0xac6a4d),5);
    art.round(36,38,1048,560,29,color(0xd89560));
    for(int i=0;i<6;++i)
        art.path({{71,43+i*2.f},{394,45+i*2.f},{707,42+i*2.f},{1042,48+i*2.f}},1.1f,color(0x7b4b39,.25f));
    art.card(44,52,834,529,47,color(0x587269),6);
    art.round(51,58,820,515,41,color(0x34494a));
    art.round(57,66,810,501,37,beats[chapter].sky);

    const auto firstVertex=vertices_->size();
    art.backdrop(beats[chapter],chapter);
    art.vignette(chapter,t);
    art.glass(firstVertex);
    const float edge=std::min(t,length-t);
    if(chapter>0 && edge<.20f && !ui.reduced)
        art.round(70,151,783,286,20,color(0x627d73,.23f*(1-saturate(edge/.20f))));

    art.card(94,449,737,65,14,color(0x2d4745),1.6f);
    art.box(111,464,3,33,amber);
    const bool opening=t<length*.5f;
    const auto caption=opening ? beats[chapter].first : beats[chapter].second;
    float y=472;
    for(const auto& line:wrap(caption,18,678,1)) {
        art.text(127,y,line,18,cream);
        y+=18;
    }
    art.timer(ui,chapter);

    art.card(889,63,182,520,28,color(0xe2ae76),3);
    art.center(980,98,"WINDOW VISION",16,ink,2);
    art.center(980,116,"ORIENTATION TV",9,shade);
    for(int i=0;i<6;++i) {
        art.round(915,137+i*7,130,4,2,color(0x624d44));
        art.box(922,137+i*7,115,1,color(0x3f3a35));
    }

    const bool complete=ui.tutorialTime>=tutorialBeats.back();
    const bool playing=!ui.tutorialPaused && !complete;
    const auto control=[&](float top,std::string_view words,Command command,int argument,bool active) {
        const bool hot=bind(art.area(908,top,143,49),command,argument);
        art.card(908,top+3,143,49,12,color(0x855a47),2.5f);
        art.card(908,top,143,46,12,active ? color(0xf1c473) : hot ? cream : color(0xf2d9a6),2.5f);
        art.stroke({921,top+6},{1038,top+6},1.6f,color(0xfff4d1,.75f));
        art.text(952,top+28,words,13);
        const float x=928, y=top+23;
        const auto arrow=[&](float start,float direction) {
            art.triangle({start-5*direction,y-6},{start-5*direction,y+6},{start+4*direction,y},ink);
        };
        if(command==Command::TutorialShuttle) {
            arrow(x-4,argument);arrow(x+5,argument);
        } else if(command==Command::ClosePanel) {
            art.path({{923,y-5},{933,y+5}},2.5f);art.path({{923,y+5},{933,y-5}},2.5f);
        } else if(playing) {
            art.box(x-5,y-6,3,12,ink);art.box(x+2,y-6,3,12,ink);
        } else arrow(x,1);
    };
    control(199,"Rewind",Command::TutorialShuttle,-1,playing && ui.tutorialRate<0);
    control(258,complete ? "Replay" : playing ? "Pause" : "Play",Command::TutorialPlay,0,false);
    control(317,"Fast-forward",Command::TutorialShuttle,1,playing && ui.tutorialRate>1);
    art.card(909,386,142,50,9,color(0x344748),2);
    const std::string display=ui.tutorialScrubbing ? "SEEKING" : complete ? "END OF TAPE" :
        !playing ? "PAUSED" : ui.tutorialRate==1 ? "PLAY  1x" :
        (ui.tutorialRate<0 ? "REW  " : "FF  ")+std::to_string(std::abs(ui.tutorialRate))+"x";
    art.disc(923,412,3.6f,playing ? amber : denim);
    art.center(985,417,display,12,cream);
    art.center(980,463,"Space plays or pauses",11);
    art.center(980,481,"Arrow keys skip 10 sec",11);
    control(510,"Close",Command::ClosePanel,0,false);

    art.stroke({80,592},{1049,592},1.2f,color(0x694838,.57f));
    art.center(559,610,"Drag the tape bar to scrub  /  Press rewind or fast-forward again to change speed",12,cream);
}
}
