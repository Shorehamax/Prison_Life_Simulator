#include "sim.hpp"
#include <algorithm>

namespace wd {
namespace {
unsigned hashCell(unsigned value) {
    value^=value>>16;value*=0x7feb352du;value^=value>>15;value*=0x846ca68bu;return value^(value>>16);
}
void rememberSquare(MapWalker& walker,int district,int cell) {
    if(std::ranges::find(walker.notes,cell)!=walker.notes.end()) return;
    if(walker.notes.size()>=size_t(district==0 ? 24 : 70)) walker.notes.erase(walker.notes.begin());
    walker.notes.push_back(cell);
}
void sketch(FieldMap& map,int cell) {
    for(int y=std::max(0,cell/map.width-2);y<=std::min(map.height-1,cell/map.width+2);++y)
        for(int x=std::max(0,cell%map.width-2);x<=std::min(map.width-1,cell%map.width+2);++x)
            map.chart[y*map.width+x]=1;
}
}
void Game::prepareDistrict(int district) {
    auto& m=field_.maps[district];
    if(m.width>=std::array{95,71,81}[district]) return;
    FieldMap old=std::move(m);m={};
    unsigned rng=hashCell(seed_+district*957u+33);
    auto pick=[&](int n){rng=rng*1664525u+1013904223u;return int((rng>>8)%unsigned(n));};
    const int w=std::array{95,71,81}[district]+2*pick(6),h=std::array{61,45,53}[district]+2*pick(4);
    m.width=w;m.height=h;m.floor.assign(w*h,'#');m.chart.assign(w*h,0);m.spent=m.pins=m.chart;
    std::vector<int> trail{w+1};m.floor[w+1]='.';
    while(!trail.empty()) {
        int at=trail.back(),count=0;std::array<int,4> exits{};
        for(int d:{-w,1,w,-1}) {
            int n=at+2*d;
            if(n<=w || n>=(h-1)*w || std::abs(n%w-at%w)>2 || n%w<1 || n%w>=w-1 || m.floor[n]!='#') continue;
            exits[count++]=d;
        }
        if(!count){trail.pop_back();continue;}
        int d=exits[pick(count)];m.floor[at+d]=m.floor[at+2*d]='.';trail.push_back(at+2*d);
    }
    std::vector<int> open;
    for(int y=1;y<h-1;++y) for(int x=1;x<w-1;++x) {
        int i=y*w+x;if(m.floor[i]=='#' && pick(7)==0 && ((m.floor[i-1]=='.' && m.floor[i+1]=='.') || (m.floor[i-w]=='.' && m.floor[i+w]=='.'))) m.floor[i]='.';
        if(m.floor[i]=='.' && x+y>8 && i!=(h-2)*w+w-2) open.push_back(i);
    }
    for(size_t n=open.size();n>1;--n) std::swap(open[n-1],open[pick(int(n))]);
    int n=0;for(char c:std::string("123LLBBPP")) m.floor[open[n++]]=c;
    for(int k=0;k<w*h/60;++k) m.floor[open[n++]]=char('a'+pick(cashFind+1));
    if(!old.floor.empty()) {
        // Extend a visited legacy district around its original block. Keep its landmarks, pins and collected caches.
        for(char& tile:m.floor) if(tile>='1' && tile<='3') tile='.';
        for(int y=0;y<old.height;++y) for(int x=0;x<old.width;++x) {
            int from=y*old.width+x,to=y*w+x;
            m.floor[to]=old.floor[from]=='X' ? '.' : old.floor[from];
            m.chart[to]=old.chart[from];m.pins[to]=old.pins[from];m.spent[to]=old.spent[from];
        }
        for(int y=1;y<old.height-1;y+=4) m.floor[y*w+old.width-1]='.';
        for(int x=1;x<old.width-1;x+=4) m.floor[(old.height-1)*w+x]='.';
    }
    m.floor[(h-2)*w+w-2]='X';
}
bool Game::visitorHours(int k) const {
    if(!field_.clock.enabled || prison_.lockdown || k<0 || k>1) return false;
    const int minute=int((tick_/minuteSteps()+480)%1440);
    return (k==0 ? prison_.plan.common : prison_.plan.shop).contains(minute);
}
bool Game::lawfulSurvey() const {return field_.survey && visitorHours(plan_.kind) && !field_.noticed && !field_.clock.offence;}
int Game::renovationDistrict(Tick day) const {
    if(!field_.clock.enabled || day<3 || (day-3)%5!=int(seed_%3)) return -1;
    return int((unsigned(day/5)+seed_)%3);
}
void Game::renovateDistrict(int k,bool helped) {
    if(atlas_.enabled) {mapConstruction(helped);return;}
    auto& d=field_.clock;auto& m=field_.maps[k];
    if(d.renovatedDay!=calendarDay()) {
        d.renovatedDay=int(calendarDay());++d.edition[k];auto& changes=d.changes[k];changes.clear();
        unsigned first=hashCell(seed_+d.edition[k]*43u+k*173u)%m.floor.size();
        for(size_t j=0;j<m.floor.size() && changes.size()<9;++j) {
            int i=int((first+j)%m.floor.size()),x=i%m.width,y=i/m.width;
            if(x<2 || y<2 || x>=m.width-2 || y>=m.height-2 || m.floor[i]!='#') continue;
            if(!((m.floor[i-1]=='.' && m.floor[i+1]=='.') || (m.floor[i-m.width]=='.' && m.floor[i+m.width]=='.'))) continue;
            char tile=changes.size()%4==2 ? '!' : '.';
            m.floor[i]=tile;m.chart[i]=0;changes.push_back(i);
            if(plan_.live && plan_.kind==k) {plan_.tiles[i]=tile;plan_.seen[i]=0;}
        }
        const auto& crew=service_.today.crews[8];
        for(int id=0;id<actorCount;++id) {
            const auto& contact=communityState_.contacts[id];
            if(!contact.onRoster) continue;
            auto& walker=d.walkers[id][k];
            if(walker.generation!=contact.generation) {walker={};walker.generation=contact.generation;}
            // A sketch describes the neighbourhood around each remembered square.
            std::erase_if(walker.notes,[&](int cell) {
                return std::ranges::any_of(changes,[&](int i) {
                    return std::abs(cell%m.width-i%m.width)<=2 && std::abs(cell/m.width-i/m.width)<=2;
                });
            });
            if(crew.officer==id || (id<inmateCount && crew.residents[id] && prison_.people[id].alive() && !prison_.people[id].penalty))
                for(int i:changes) rememberSquare(walker,k,i);
        }
        log(Kind::ServicePerk,{Action::Repair,0},0);
    }
    if(helped) for(int i:d.changes[k]) sketch(m,i);
    if(plan_.live && plan_.kind==k && helped) for(size_t i=0;i<m.chart.size();++i) plan_.seen[i]|=m.chart[i];
}
void Game::walkDistricts(int minute) {
    if(minute%9) return;
    const int id=int((tick_/minuteSteps()/9+seed_)%actorCount);
    const auto& c=communityState_.contacts[id];
    if(field_.clock.motion.enabled && id<inmateCount && c.onRoster && visitorHours(0) &&
        (id+calendarDay())%3==0 && actorMovement(id).activity==ActorRoutine::Leisure) {
        auto& fitness=field_.clock.motion.conditioning[id];
        fitness=std::min(40,fitness+1);
    }
    if(!c.onRoster || (!isWarden(id) && (!prison_.people[id].alive() || prison_.people[id].penalty || actorMovement(id).activity==ActorRoutine::Working))) return;
    const unsigned roll=hashCell(seed_+unsigned(tick_/minuteSteps())+id*731u);
    int k=roll%3;bool permitted=isWarden(id) || visitorHours(k);
    if(!permitted && (c.courage<48 || roll%5!=0)) return;
    if(!permitted && roll%19==0) {prison_.people[id].penalty=std::max(prison_.people[id].penalty,1);return;}
    auto& walk=field_.clock.walkers[id][k];auto& map=field_.maps[k];
    if(walk.generation!=c.generation) {walk={};walk.generation=c.generation;}
    if(walk.cell<0) {
        walk.cell=int(hashCell(seed_+id*191u+k*7u)%map.floor.size());
        while(map.floor[walk.cell]=='#') walk.cell=(walk.cell+1)%int(map.floor.size());
    }
    for(int n=0;n<7;++n) {
        int dirs[4]={-map.width,1,map.width,-1},valid[4],count=0;
        for(int dir:dirs) if(map.floor[walk.cell+dir]!='#') valid[count++]=dir;
        if(count) walk.cell+=valid[hashCell(roll+n)%count];
        rememberSquare(walk,k,walk.cell);
    }
}
std::string Game::shareSketch(int id,int k,bool paid) {
    auto& c=communityState_.contacts[id];auto& m=field_.maps[k];auto& walk=field_.clock.walkers[id][k];
    if(c.regard<-35 || (paid && isWarden(id) && refusesPayment(id))) return "Keep your credits. I'm keeping my sketchbook.";
    std::vector<int> notes;
    if(walk.generation==c.generation) notes=walk.notes;
    if(!paid && c.personality==1 && c.regard<24) return "A drawing takes time. I'd part with a few squares for three credits.";
    int additions=0;for(int n:notes) {
        bool fresh=false;
        for(int y=std::max(0,n/m.width-2);y<=std::min(m.height-1,n/m.width+2);++y)
            for(int x=std::max(0,n%m.width-2);x<=std::min(m.width-1,n%m.width+2);++x) fresh|=!m.chart[y*m.width+x];
        if(!fresh) continue;
        sketch(m,n);if(++additions>=(paid ? 6 : 2)) break;
    }
    if(!additions) return "I can't add anything to that chart today.";
    if(paid) {credits_-=3;(isWarden(id) ? c.credits : prison_.people[id].earnings)+=3;}
    return personName(id)+" pencils a stretch onto the "+planTargets[k]+" chart. The rest is beyond their notes.";
}
void Game::patrolRuling() {
    if(!field_.clock.reported) return;
    field_.clock.reported=false;
    int extra=1+int(seed_+field_.heat)%3;days_=std::min(9999,days_+extra);
    log(Kind::DisciplinaryExtension,{},extra);applySanction(3);
}
void Game::districtBeat() {
    auto& d=field_.clock;auto& e=encounters_;
    if(e.duel>=0) {
        if(tick_>=d.opponentAt) {
            d.opponentAt=tick_+48;
            int hit=e.charges ? 120 : 375;e.charges=0;
            if(health_<=hit+800) {health_=std::max(1,health_-hit);endMaze(true);}
            else {health_-=hit;e.line="The patrol pressed forward. Brace, respond, or surrender.";}
        }
        return;
    }
    if(d.motion.enabled) {
        moveThroughGallery();
        if(!e.maze) return;
        moveGalleryCrew();
    }
    if(tick_-e.lastBeat<mazeStride) return;
    d.previous=e.cell;
    for(int i=0;i<int(e.guards.size());++i) d.previousGuard[i]=e.guards[i].cell;
    mazeTurn(d.direction);
}
}
