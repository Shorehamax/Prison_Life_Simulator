#include "physics.hpp"
#include "care.hpp"
#include <array>
#include <limits>
#include <queue>
#include <stdexcept>

namespace wd {
namespace {
struct Contact { Vec normal; float depth; };
float radius(const Body& b,int axis) { return b.shape==Shape::Sphere ? b.half.x : b.half.at(axis); }
bool overlap(const Body& a,const Body& b) {
    for(int i=0;i<3;++i)
        if(std::abs(a.center.at(i)-b.center.at(i))>=radius(a,i)+radius(b,i)) return false;
    return true;
}
std::optional<Contact> contact(const Body& a,const Body& b) {
    const Vec delta=b.center-a.center;
    if(a.shape==Shape::Sphere && b.shape==Shape::Sphere) {
        const float distance=length(delta), depth=a.half.x+b.half.x-distance;
        if(depth<=0) return {};
        return Contact{distance>1e-6f ? delta/distance : Vec{0,1,0},depth};
    }
    if(a.shape==Shape::Box && b.shape==Shape::Sphere) {
        auto result=contact(b,a);
        if(result) result->normal=-result->normal;
        return result;
    }
    if(a.shape==Shape::Sphere) {
        const Vec difference=a.center-b.center;
        const Vec closest=b.center+Vec{std::clamp(difference.x,-b.half.x,b.half.x),
            std::clamp(difference.y,-b.half.y,b.half.y),std::clamp(difference.z,-b.half.z,b.half.z)};
        const Vec direction=closest-a.center;
        const float distance=length(direction);
        if(distance>1e-6f) {
            if(distance>=a.half.x) return {};
            return Contact{direction/distance,a.half.x-distance};
        }
    }
    int axis=0;
    float depth=std::numeric_limits<float>::max();
    for(int i=0;i<3;++i) {
        const float candidate=radius(a,i)+radius(b,i)-std::abs(delta.at(i));
        if(candidate<=0) return {};
        if(candidate<depth) { depth=candidate; axis=i; }
    }
    constexpr Vec axes[]={{1,0,0},{0,1,0},{0,0,1}};
    return Contact{axes[axis]*(delta.at(axis)<0 ? -1.f : 1.f),depth};
}
void resolve(Body& a,Body& b,Contact c) {
    const float total=a.inverseMass+b.inverseMass;
    const Vec difference=b.velocity-a.velocity;
    const float closing=dot(difference,c.normal);
    const float bounce=closing<-.65f ? std::min(a.restitution,b.restitution) : 0;
    const float j=std::max(0.f,-(1+bounce)*closing/total);
    const Vec tangent=difference-c.normal*closing;
    const float friction=std::min(length(tangent)/total,j*std::sqrt(a.friction*b.friction));
    const Vec impulse=c.normal*j-unit(tangent)*friction;
    const Vec correction=c.normal*(std::max(0.f,c.depth-.00025f)*.78f/total);
    a.velocity-=impulse*a.inverseMass;
    b.velocity+=impulse*b.inverseMass;
    a.center-=correction*a.inverseMass;
    b.center+=correction*b.inverseMass;
    if(j>.13f) {
        if(a.asleep && a.inverseMass) { a.asleep=false; a.quietTime=0; }
        if(b.asleep && b.inverseMass) { b.asleep=false; b.quietTime=0; }
    }
}
bool blocked(Vec a,Vec b,Bounds obstacle) {
    constexpr float radius=.175f;
    const Vec delta=b-a;
    float enter=0, leave=1;
    for(int axis : {0,2}) {
        const float lo=obstacle.center.at(axis)-obstacle.half.at(axis)-radius;
        const float hi=obstacle.center.at(axis)+obstacle.half.at(axis)+radius;
        const float start=a.at(axis), velocity=delta.at(axis);
        if(std::abs(velocity)<1e-6f) {
            if(start<=lo || start>=hi) return false;
            continue;
        }
        float t0=(lo-start)/velocity, t1=(hi-start)/velocity;
        if(t0>t1) std::swap(t0,t1);
        enter=std::max(enter,t0); leave=std::min(leave,t1);
        if(enter>=leave) return false;
    }
    return true;
}
}

void Physics::step(float dt) {
    std::vector<std::pair<std::size_t,std::size_t>> candidates;
    for(int sub=0;sub<3;++sub) {
        const float seconds=dt/3;
        for(auto& b:bodies) if(b.inverseMass && !b.asleep) {
            b.velocity.y-=9.81f*seconds;
            b.center+=b.velocity*seconds;
        }
        candidates.clear();
        for(std::size_t a=0;a<bodies.size();++a) for(std::size_t b=a+1;b<bodies.size();++b) {
            const auto& first=bodies[a]; const auto& second=bodies[b];
            if(!(first.mask&second.layer) || !(second.mask&first.layer) ||
                ((!first.inverseMass || first.asleep) && (!second.inverseMass || second.asleep))) continue;
            if(overlap(first,second)) candidates.emplace_back(a,b);
        }
        for(int iteration=0;iteration<5;++iteration) for(auto [a,b]:candidates)
            if(auto touching=contact(bodies[a],bodies[b])) resolve(bodies[a],bodies[b],*touching);
    }
    for(auto& b:bodies) if(b.inverseMass && !b.asleep) {
        b.quietTime=length(b.velocity)<.025f ? b.quietTime+dt : 0;
        if(b.quietTime>.45f) { b.velocity={}; b.asleep=true; }
    }
}
void Physics::hold(std::size_t id,Vec center) {
    auto& body=bodies.at(id);
    body.center=center; body.velocity={}; body.inverseMass=0; body.mask=0; body.asleep=false; body.quietTime=0;
}
void Physics::release(std::size_t id,Vec velocity) {
    auto& body=bodies.at(id);
    body.velocity=velocity; body.inverseMass=1; body.mask=Structure|Furnishing|Prop;
    body.asleep=false; body.quietTime=0;
}
void Hinge::step(float target,float dt) {
    speed+=(target-angle)*32*dt-speed*8*dt;
    angle+=speed*dt;
    if(angle>maximum) { angle=maximum; speed=std::min(0.f,speed); }
    if(angle<minimum) { angle=minimum; speed=std::max(0.f,speed); }
    if(std::abs(target-angle)<.0002f && std::abs(speed)<.003f) { angle=target; speed=0; }
}

const std::vector<Bounds>& furniture(bool fixtures) {
    static const std::vector<Bounds> objects={
        {{-1.99f,.31f,-.69f},{.62f,.31f,1.18f}},
        {{1.34f,.46f,.16f},{.39f,.46f,.32f}},
        {{1.42f,.46f,-1.99f},{.63f,.46f,.42f}},
        {{-2.85f,.42f,1.47f},{.32f,.42f,.38f}},
        {{-2.87f,.43f,-2.05f},{.32f,.43f,.34f}},
        {{-3.30f,1,0},{.09f,1,2.62f},Structure},
        {{-.705f,1,-2.65f},{2.765f,1,.09f},Structure},
        {{3.245f,1,-2.65f},{.185f,1,.09f},Structure},
    };
    static const auto furnished=[] {
        auto detailed=objects;
        detailed.push_back({toiletBowl+Vec{0,.23f,0},{.29f,.23f,.236f}});
        return detailed;
    }();
    return fixtures ? furnished : objects;
}
Physics roomPhysics(bool fixtures) {
    Physics world;
    world.bodies.push_back({cupRest,{.073f,.115f,.073f},{},1,.74f,.12f,Prop});
    world.bodies.push_back({{0,-.14f,0},{3.43f,.14f,2.75f}});
    for(auto& b:furniture(fixtures)) world.bodies.push_back({b.center,b.half,{},0,.7f,.27f,b.layer});
    return world;
}
bool clearWalk(Vec from,Vec to,bool fixtures) {
    for(auto box:furniture(fixtures)) if(blocked(from,to,box)) return false;
    return true;
}
Vec walkStep(Vec from,Vec goal,float distance) {
    const Vec delta=goal-from;
    const float remaining=length(delta);
    return remaining<=distance ? goal : from+delta*(distance/remaining);
}
std::vector<Vec> walkingRoute(Vec from,Vec to,bool fixtures) {
    if(clearWalk(from,to,fixtures)) return {to};
    constexpr int width=26, height=23, count=width*height;
    constexpr float cell=.245f;
    auto point=[](int index){ return Vec{-3.0f+cell*static_cast<float>(index%width),0,
        -2.48f+cell*static_cast<float>(index/width)}; };
    std::array<float,count> cost;
    std::array<int,count> previous;
    cost.fill(std::numeric_limits<float>::max()); previous.fill(-2);
    using Candidate=std::pair<float,int>;
    std::priority_queue<Candidate,std::vector<Candidate>,std::greater<>> open;
    for(int i=0;i<count;++i) {
        const Vec p=point(i);
        if(length(from-p)>.58f || !clearWalk(from,p,fixtures)) continue;
        cost[i]=length(from-p); previous[i]=-1; open.emplace(cost[i]+length(p-to),i);
    }
    while(!open.empty()) {
        const auto [rank,i]=open.top();
        open.pop();
        const Vec p=point(i);
        if(rank>cost[i]+length(p-to)+1e-5f) continue;
        if(clearWalk(p,to,fixtures)) {
            std::vector<Vec> path{to};
            for(int j=i;j>=0;j=previous[j]) path.push_back(point(j));
            std::reverse(path.begin(),path.end());
            std::vector<Vec> smoothed;
            Vec start=from;
            for(std::size_t next=0;next<path.size();) {
                auto furthest=next;
                while(furthest+1<path.size() && clearWalk(start,path[furthest+1],fixtures)) ++furthest;
                start=path[furthest]; smoothed.push_back(start); next=furthest+1;
            }
            return smoothed;
        }
        for(int j:{i-1,i+1,i-width,i+width}) {
            if(j<0 || j>=count || (std::abs(j-i)==1 && j/width!=i/width)) continue;
            const float next=cost[i]+cell;
            if(next>=cost[j] || !clearWalk(p,point(j),fixtures)) continue;
            cost[j]=next; previous[j]=i; open.emplace(next+length(point(j)-to),j);
        }
    }
    return {};
}
}
