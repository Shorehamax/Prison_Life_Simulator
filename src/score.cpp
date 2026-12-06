#include "score.hpp"
#include <cmath>
namespace wd {
namespace {
constexpr float rate=22050;
constexpr std::array<std::array<int,16>,8> melodies{{
    {0,-1,2,4,-1,2,1,-1, 0,4,5,-1,4,2,-1,1},
    {0,3,-1,5,4,-1,3,1, -1,0,2,3,-1,1,-1,0},
    {4,-1,-1,2,0,1,-1,0, 5,-1,4,2,-1,3,1,-1},
    {0,0,-1,3,2,-1,0,4, 3,2,-1,5,-1,3,2,0},
    {2,-1,4,-1,6,4,3,-1, 1,-1,-1,3,5,3,1,-1},
    {0,-1,5,-1,3,1,-1,4, 2,2,-1,0,3,-1,1,-1},
    {5,4,-1,2,3,-1,0,2, -1,0,1,-1,4,3,-1,-1},
    {0,2,-1,1,0,-1,4,6, 5,-1,3,-1,2,0,-1,4}
}};
constexpr std::array<std::array<int,4>,4> harmony{{{0,5,3,4},{0,3,5,4},{0,4,2,5},{0,2,3,1}}};
constexpr std::array<std::array<int,7>,4> scales{{{0,2,4,5,7,9,11},{0,2,3,5,7,8,10},{0,2,3,5,7,9,10},{0,2,4,6,7,9,11}}};
float pitch(int midi){return 2*pi*440.f/rate*std::exp2((midi-69)/12.f);}
int cue(const Game& game,bool tutorial) {
    if(tutorial) return 1;
    if(game.phase()!=Phase::Playing) return game.phase()==Phase::Ready ? 0 : 2+int(game.phase());
    if(game.encounters().duel>=0) return game.encounters().maze ? 121 : 120;
    if(game.field().meeting) return 28;
    if(const auto& map=game.prisonMap();map.outside)
        return map.alarm ? 127 : map.operation>=0 ? 123+map.operation : 126;
    if(game.field().survey) return game.field().noticed ? 127 : 126;
    if(game.encounters().maze) return 123+game.plan().kind;
    if(game.theft().item>=0) return 80+game.theft().challenge;
    if(game.atWork()) return (game.shift().round<3 ? 51 : 32)+jobIndex(game.shift().job);
    if(game.shift().job!=Action::Count || game.exitSceneProgress()<1.f || game.marketStage()==MarketStage::Entering || game.marketStage()==MarketStage::Leaving) return 23;
    if(game.confined()) return 24;
    if(game.shopping()) return 22;
    return 10+int(game.publicPlace());
}
}
void Score::Player::start(int cue) {
    *this={};key=cue;
    const int scene=key/12,take=key%3,night=(key/3)%4;
    bpm=(scene>=80 ? 110 : scene>=32 ? 93 : 72)+(scene*3+take*7)%17-(night==3 ? 9 : 0);
}
float Score::Player::play() {
    if(key<0) return 0;
    const int scene=key/12,take=key%3,period=(key/3)%4;
    int length=int(rate*30/bpm);
    if(step<0 || frame>=unsigned(length)) {
        frame=0;step=(step+1)%16;if(step==0) ++bar;
        auto voice=[&](int id,int midi,float level,float damp) {
            phase[id]=0;increment[id]=pitch(midi);envelope[id]=level;decay[id]=damp;
        };
        int root=43+(scene*5+take*2)%12;
        const auto& scale=scales[(scene+take+(period==3))%4];
        int chord=harmony[(scene+take)%4][(bar/2)%4];
        auto note=[&](int degree){return root+scale[degree%7]+12*(degree/7);};
        int motif=melodies[(scene+take*3+(bar/8)%2)%8][step];
        if(motif>=0) voice(0,note(chord+motif)+12,.037f,.99948f);
        if(step%4==0) voice(1,note(chord+(step==12 ? 4 : 0))-12,.042f,.99978f);
        if((step+take)%4==2 || (scene>=80 && step%4==3))
            voice(2,note(chord+((step+bar)%3)*2),.023f,.99964f);
        if((period!=3 || scene>=80) && (step%4==0 || (step+scene)%5==1))
            voice(3,step%4==0 ? 31 : 68,.026f,.9975f);
    }
    float total=0,attack=std::min(1.f,frame/76.f);++frame;
    for(int i=0;i<4;++i) {
        float ph=phase[i];float color=(i==0 ? .22f+.07f*((scene+take)%4) : i==2 ? .38f : .1f);
        total+=envelope[i]*(std::sin(ph)+color*std::sin(ph*(i==2 ? 3 : 2)))*attack;
        phase[i]+=increment[i];if(phase[i]>=2*pi) phase[i]-=2*pi;
        envelope[i]*=decay[i];
    }
    return total;
}
void Score::arrange(const Game& game,bool tutorial,bool quiet) {
    const int scene=cue(game,tutorial);
    const int clock=int((480+game.tick()/game.minuteSteps())%1440);
    const int period=clock<360 || clock>=1200 ? 3 : clock<660 ? 0 : clock<960 ? 1 : 2;
    if(setting_!=scene) {setting_=scene;++passage_;played_=0;}
    unsigned variation=(game.seed()+scene*7u+passage_+unsigned(played_/(22050*80))+unsigned(game.calendarDay()))%3;
    const int track=scene*12+period*3+int(variation);
    if(track!=current_.key) {previous_=current_;current_.start(track);cross_=0;}
    target_=quiet ? 0.f : 1.f;
}
float Score::sample() {
    ++played_;volume_+=(target_-volume_)*.0009f;
    float lead=current_.play();
    if(cross_<1.f) {lead=mix(previous_.play(),lead,smooth(cross_));cross_=std::min(1.f,cross_+1.f/18100);}
    return volume_*lead;
}
}
