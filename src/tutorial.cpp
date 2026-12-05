#include "ui.hpp"
#include <algorithm>
#include <cmath>

namespace wd {
namespace {
constexpr Ink carbon{.13f,.18f,.17f}, plum{.43f,.22f,.23f}, graphite{.34f,.36f,.31f};
constexpr Ink sheet{.975f,.94f,.84f}, light{.99f,.965f,.9f}, chalk{.92f,.87f,.74f};
constexpr Ink rust{.68f,.34f,.21f}, olive{.35f,.51f,.44f}, blue{.37f,.55f,.60f};
struct Lesson {const char* title; std::array<const char*,2> lines;};
constexpr std::array lessons{
    Lesson{"Welcome to Window Diary",{"You're looking after Eli Mercer. Keep him alive until release, or attempt an escape.",
        "On a death sentence, escape is his only way out. Management has declined to call that a perk."}},
    Lesson{"Hover over the dots",{"Hover over a fixture or person to see what Eli can do. Try the bed, sink, locker and door.",
        "Eat, drink, wash and rest. Turn the lights off to sleep. The radio has about three good songs."}},
    Lesson{"The wing has a schedule",{"The wall timetable and the icons along the bottom show when public areas are open.",
        "Queue in the canteen for a tray. The kitchen's definition of 'first come' is surprisingly literal."}},
    Lesson{"Congratulations. It's work.",{"An officer brings a form for tomorrow's work. Pick a shift, then show up if you're approved.",
        "Finish the work to earn credits for food and supplies. Prison has somehow found a way to include paperwork."}},
    Lesson{"Pay attention to Eli",{"His dialogue and the medical reports in his locker give you clues about what he needs.",
        "Space pauses time. Right-drag to look around. Hover over Eli to stop or queue activities. The rest is up to you."}}
};
}

void Interface::tutorial(const Screen& ui,Rect screen) {
    const float elapsed=std::clamp(ui.tutorialTime,0.f,tutorialBeats.back());
    const auto lesson=std::clamp(int(std::upper_bound(tutorialBeats.begin(),tutorialBeats.end(),elapsed)-
        tutorialBeats.begin()-1),0,int(lessons.size())-1);
    const float t=elapsed-tutorialBeats[lesson];
    const float motion=ui.reduced ? .72f : t;
    const float period=std::floor(motion*9.f)/9.f;
    const auto& copy=lessons[lesson];
    rect(screen,carbon);
    const float x=screen.x+30,y=screen.y+18,w=screen.w-60,h=screen.h-36;
    round({x,y,w,h},11,sheet);
    label(x+28,y+32,"WINDOW DIARY / ORIENTATION",12,graphite,1);
    label(x+27,y+73,copy.title,32,carbon,2);
    button({x+w-99,y+20,78,30},"Close",Command::ClosePanel,0,false,true);
    rule(x+26,y+89,w-52,graphite);

    const Rect art{x+27,y+100,w-54,h-263};
    round(art,8,light);
    const float scale=std::min(art.w/760.f,art.h/390.f);
    const float ox=art.x+(art.w-760*scale)*.5f, oy=art.y+(art.h-390*scale)*.5f;
    using V=std::array<float,2>;
    const auto mark=[&](float a,float b,float r,Ink colour){point(ox+a*scale,oy+b*scale,r*scale,colour);};
    const auto block=[&](float a,float b,float ww,float hh,Ink colour){
        rect({ox+a*scale,oy+b*scale,ww*scale,hh*scale},colour);
    };
    const auto pen=[&](V a,V b,float thick,Ink colour) {
        const auto dx=b[0]-a[0],dy=b[1]-a[1];
        const float len=std::max(1.f,std::hypot(dx,dy));
        const V n{-thick*dy/len*.5f,thick*dx/len*.5f};
        const auto v=[&](V p,float f) {
            return V{ox+(p[0]+n[0]*f)*scale,oy+(p[1]+n[1]*f)*scale};
        };
        polygon({v(a,1),v(b,1),v(b,-1),v(a,-1)},colour);
    };
    const auto line=[&](std::initializer_list<V> points,float thick=3.f,Ink colour=carbon) {
        if(points.size()<2) return;
        const auto* p=points.begin();
        for(std::size_t i=1;i<points.size();++i) {
            const V a=p[i-1],b=p[i];
            const float jitter=std::sin(period*1.7f+a[0]*.041f+b[1]*.047f)*1.05f;
            const V mid{(a[0]+b[0])*.5f+jitter,(a[1]+b[1])*.5f-jitter};
            pen(a,mid,thick,colour);pen(mid,b,thick,colour);
        }
    };
    const auto frame=[&](float a,float b,float ww,float hh,Ink fill) {
        block(a,b,ww,hh,fill);
        line({{a,b},{a+ww,b},{a+ww,b+hh},{a,b+hh},{a,b}},3);
    };
    const auto note=[&](float a,float b,std::string_view words,float sz=18,Ink colour=carbon) {
        label(ox+a*scale,oy+b*scale,words,sz*scale,colour,1);
    };
    const auto hatch=[&](float a,float b,int amount,Ink colour) {
        for(int i=0;i<amount;++i) line({{a+i*11,b+7},{a+i*11+6,b-1}},1.4f,colour);
    };
    const auto bubble=[&](float a,float b,float ww,std::string_view words) {
        frame(a,b,ww,35,light);line({{a+17,b+35},{a+9,b+48},{a+39,b+35}},2.f);
        note(a+10,b+23,words,15);
    };
    const auto person=[&](float a,float base,Ink outfit,float walk,float gesture) {
        const float swing=std::sin(motion*7.f)*walk;
        const float bob=std::abs(swing)*5;
        mark(a,base-146-bob,22,chalk);
        line({{a-20,base-151-bob},{a-12,base-165-bob},{a+10,base-165-bob},{a+21,base-154-bob}},4.f);
        mark(a-7,base-147-bob,2.4f,carbon);mark(a+9,base-148-bob,2.4f,carbon);
        line({{a+1,base-145-bob},{a+5,base-136-bob},{a-3,base-135-bob}},1.4f,graphite);
        line({{a+3,base-131-bob},{a+12,base-131-bob}},1.6f);
        frame(a-24,base-122-bob,48,67,outfit);
        line({{a,base-114-bob},{a-2,base-65-bob}},2.f,graphite);
        line({{a-23,base-112-bob},{a-34,base-86-bob},{a-31-10*swing,base-65}},7.f,outfit);
        line({{a+23,base-112-bob},{a+35,base-93-bob},{a+34+19*gesture,base-72-24*gesture}},7.f,outfit);
        line({{a-12,base-53-bob},{a-17+16*swing,base-25},{a-17+27*swing,base-3}},8.f,carbon);
        line({{a+12,base-53-bob},{a+16-16*swing,base-25},{a+16-27*swing,base-3}},8.f,carbon);
        line({{a-19+27*swing,base-3},{a-5+27*swing,base-3}},5.f);
        line({{a+14-27*swing,base-3},{a+28-27*swing,base-3}},5.f);
    };
    const auto circledDot=[&](float a,float b,float phase) {
        const float pulse=std::sin(period*4.f+phase);
        mark(a,b,10+pulse*2,blue);mark(a,b,6,light);mark(a,b,3,carbon);
    };
    for(int i=0;i<107;++i) {
        const float gx=float((i*179+79)%748+6), gy=float((i*79+31)%374+8);
        mark(gx,gy,i%4==1 ? .78f : .43f,chalk);
    }

    if(lesson==0) {
        line({{56,323},{705,323}},2.f,graphite);hatch(90,327,45,chalk);
        frame(559,98,114,223,blue);
        for(int i=0;i<5;++i) line({{569+i*22.f,102},{569+i*22.f,316}},3.1f);
        line({{566,166},{672,171}},3);
        mark(619,215,4,rust);
        const float walk=1-smooth(motion/4.4f);
        person(mix(125.f,398.f,1-walk),321,rust,walk,.3f);
        frame(95,78,131,69,chalk);
        note(111,104,"THE SENTENCE",15);note(111,130,"DAY ONE",20,plum);
        if(t>2.9f) bubble(353,103,155,t<5.6f ? "So. Here we are." : "Nice door, though.");
    } else if(lesson==1) {
        frame(68,217,207,71,blue);frame(87,196,178,34,olive);frame(82,192,65,33,chalk);
        frame(580,195,99,45,blue);line({{593,245},{593,313},{664,313},{664,245}},4.f);
        frame(600,107,66,40,chalk);line({{603,145},{662,145},{633,177},{603,145}},3.f,rust);
        line({{47,317},{708,317}},2.f,graphite);
        const float walk=std::sin(saturate(motion/6)*pi);
        person(mix(458.f,339.f,smooth(motion/5.2f)),315,rust,.74f*walk,.65f);
        circledDot(188,201,.2f);circledDot(617,209,1.2f);circledDot(639,124,2.2f);
        const auto dot=t<3.f ? V{618,210} : t<6.f ? V{188,201} : V{637,124};
        line({{dot[0]+35,dot[1]-25},{dot[0],dot[1]},{dot[0]+38,dot[1]-7},{dot[0]+30,dot[1]-13}},3.f,plum);
        bubble(285,146,200,t<3.f ? "Wash hands" : t<6.f ? "Sleep" : "Switch off light");
    } else if(lesson==2) {
        frame(91,93,603,103,blue);
        for(int i=0;i<3;++i) {
            const float a=120+i*191.f;
            frame(a,116,158,49,chalk);
            note(a+13,145,std::array{"CANTEEN","COMMON ROOM","SHOP"}[i],16);
            if(int(t/3.f)%3==i) mark(a+143,129,5,olive);
        }
        frame(76,257,177,66,olive);
        for(int i=0;i<3;++i) {
            mark(113+i*54.f,253,20,chalk);line({{98+i*54.f,252},{127+i*54.f,252}},2.f,rust);
        }
        const float move=smooth(std::min(motion,6.f)/6.f);
        for(int i=2;i>=0;--i) person(328+i*92.f-60*move,320,std::array{rust,olive,blue}[i],.42f,.2f);
        if(t>3.f) bubble(393,196,187,"It looks like soup.");
    } else if(lesson==3) {
        frame(92,101,221,238,chalk);
        note(108,130,"WORK APPLICATION",15);
        line({{111,145},{284,144}},2.f);
        for(int i=0;i<4;++i) {
            const float a=169+i*37.f;
            frame(115,a,20,19,light);
            line({{150,a+7},{288,a+5}},1.5f,graphite);
            if(t>1.0f+i*.75f && i<2) line({{120,a+8},{125,a+14},{135,a-2}},3.f,olive);
        }
        frame(486,252,167,69,olive);
        line({{501,274},{634,275},{639,291},{498,290}},3.f);
        person(394,320,rust,.24f,t>3.f ? .7f : .15f);
        if(t>4.f) {
            const float shift=14*std::sin(motion*2.f);
            mark(557,222+shift,24,rust);mark(557,222+shift,19,chalk);
            note(551,229+shift,"C",21);
        }
        bubble(485,127,174,"Actual paperwork.");
    } else {
        frame(90,110,219,190,chalk);
        note(108,145,"CLINIC REPORT",17);
        line({{106,159},{280,158}},2.f);
        for(int i=0;i<6;++i) line({{112,183+i*15.f},{279-i%2*27.f,183+i*15.f}},1.8f,graphite);
        person(439,322,rust,0,.45f);
        bubble(418,90,222,t<5.f ? "I could use some sleep." : "Where's the door again?");
        frame(552,201,124,93,olive);
        note(566,231,"SPACE",17);
        note(568,263,"Pause",15);
    }

    const float textY=art.y+art.h+30;
    for(int i=0;i<int(copy.lines.size());++i) {
        const auto textLines=wrap(copy.lines[i],17,w-74,i==0 ? 0 : 3);
        float yy=textY+i*34.f;
        for(const auto& words:textLines) {label(x+28,yy,words,17,carbon,i==0 ? 0 : 3);yy+=20;}
    }
    const float transport=y+h-52;
    const float timeline=x+152, timelineWidth=w-178;
    button({x+28,transport,104,29},elapsed>=tutorialBeats.back() ? "Replay" : ui.tutorialPaused ? "Play" : "Pause",
        Command::TutorialPlay,0,false,true);
    rect({timeline,transport+13,timelineWidth,4},chalk);
    rect({timeline,transport+13,timelineWidth*elapsed/tutorialBeats.back(),4},olive);
    for(std::size_t i=0;i<lessons.size();++i) {
        const float mx=timeline+timelineWidth*tutorialBeats[i]/tutorialBeats.back();
        bind({mx-8,transport+6,16,19},Command::TutorialSeek,int(i));
        point(mx,transport+15,i==std::size_t(lesson) ? 5.5f : 4.f,i==std::size_t(lesson) ? rust : graphite);
    }
}
}
