#include "scene.hpp"
#include <utility>
#include <fstream>
#include <stdexcept>

namespace wd {
namespace {
struct Matl { Vec color; float rough=.82f,metal=0,emit=0,texture=-1; };
constexpr Matl plaster{{.52f,.48f,.39f},.91f,0,0,0}, wallGreen{{.205f,.30f,.26f},.84f,0,0,0},
    trim{{.144f,.221f,.194f}}, steel{{.106f,.171f,.168f},.42f,.40f},
    iron{{.056f,.083f,.082f},.40f,.55f}, wood{{.275f,.147f,.083f},.62f,0,0,2},
    endGrain{{.188f,.092f,.052f},.71f,0,0,2}, brass{{.45f,.29f,.108f},.38f,.62f},
    linen{{.58f,.53f,.413f},.95f}, quilt{{.20f,.33f,.28f},.92f},
    blue{{.116f,.231f,.29f},.87f}, maroon{{.30f,.105f,.071f},.88f},
    paper{{.79f,.674f,.46f},.94f}, ceramic{{.55f,.65f,.55f},.26f},
    dark{{.047f,.056f,.047f},.88f};

struct Mesh {
    std::vector<Vertex>& vertices;
    void vertex(Vec p,Vec n,Matl material) {
        vertices.push_back({p,n,material.color,material.rough,material.metal,material.emit,material.texture});
    }
    void tri(Vec a,Vec b,Vec c,Matl m) {
        const auto n=unit(cross(b-a,c-a));
        vertex(a,n,m); vertex(b,n,m); vertex(c,n,m);
    }
    void quad(Vec a,Vec b,Vec c,Vec d,Matl m) { tri(a,b,c,m);tri(a,c,d,m); }
    void box(Vec center,Vec size,Matl mat,float angle=0) {
        const Vec h=size*.5f;
        const auto p=[&](int x,int y,int z){return center+yaw({h.x*x,h.y*y,h.z*z},angle);};
        quad(p(-1,-1,1),p(1,-1,1),p(1,1,1),p(-1,1,1),mat);
        quad(p(1,-1,-1),p(-1,-1,-1),p(-1,1,-1),p(1,1,-1),mat);
        quad(p(1,-1,1),p(1,-1,-1),p(1,1,-1),p(1,1,1),mat);
        quad(p(-1,-1,-1),p(-1,-1,1),p(-1,1,1),p(-1,1,-1),mat);
        quad(p(-1,1,1),p(1,1,1),p(1,1,-1),p(-1,1,-1),mat);
        quad(p(-1,-1,-1),p(1,-1,-1),p(1,-1,1),p(-1,-1,1),mat);
    }
    void bevelBox(Vec center,Vec size,float edge,Matl mat) {
        const Vec h=size*.5f;
        const float r=std::min({edge,h.x,h.y,h.z});
        const Vec inner=h-Vec{r,r,r};
        for(int axis=0;axis<3;++axis) for(float sign:{-1.f,1.f}) {
            const auto face=[&](float u,float v) {
                if(axis==0) return center+Vec{h.x*sign,inner.y*u,inner.z*v};
                if(axis==1) return center+Vec{inner.x*u,h.y*sign,inner.z*v};
                return center+Vec{inner.x*u,inner.y*v,h.z*sign};
            };
            const Vec a=face(-1,-1),b=face(1,-1),c=face(1,1),d=face(-1,1);
            if((axis!=1)==(sign>0)) quad(a,b,c,d,mat);
            else quad(d,c,b,a,mat);
        }
        for(float x:{-1.f,1.f}) for(float y:{-1.f,1.f}) for(float z:{-1.f,1.f}) {
            const Vec cx{inner.x*x,inner.y*y,inner.z*z};
            const Vec ex{x*r,0,0},ey{0,y*r,0},ez{0,0,z*r};
            const auto corner=[&](Vec a,Vec b,Vec c,Vec n) {
                if(dot(cross(b-a,c-a),n)<0) std::swap(b,c);
                tri(a,b,c,mat);
            };
            corner(center+cx+ex,center+cx+ey,center+cx+ez,{x,y,z});
            if(x>0) {
                Vec a=center+cx+ey,b=center+cx+ez;
                if(y*z>0) std::swap(a,b);
                quad(a,b,b-Vec{2*inner.x,0,0},a-Vec{2*inner.x,0,0},mat);
            }
            if(y>0) {
                Vec a=center+cx+ez,b=center+cx+ex;
                if(x*z>0) std::swap(a,b);
                quad(a,b,b-Vec{0,2*inner.y,0},a-Vec{0,2*inner.y,0},mat);
            }
            if(z>0) {
                Vec a=center+cx+ex,b=center+cx+ey;
                if(x*y>0) std::swap(a,b);
                quad(a,b,b-Vec{0,0,2*inner.z},a-Vec{0,0,2*inner.z},mat);
            }
        }
    }
    void ellipsoid(Vec center,Vec radii,Matl m,float angle=0,float tilt=0,int rings=7,int sectors=14) {
        auto point=[&](int j,int i) {
            const float a=2*pi*i/sectors,b=pi*j/rings;
            const Vec dirs{std::cos(a)*std::sin(b),std::cos(b),std::sin(a)*std::sin(b)};
            const Vec p{dirs.x*radii.x,dirs.y*radii.y,dirs.z*radii.z};
            const Vec n=unit({dirs.x/radii.x,dirs.y/radii.y,dirs.z/radii.z});
            vertex(center+yaw(pitch(p,tilt),angle),yaw(pitch(n,tilt),angle),m);
        };
        for(int j=0;j<rings;++j) for(int i=0;i<sectors;++i) {
            point(j,i); point(j+1,i+1); point(j+1,i);
            point(j,i); point(j,i+1); point(j+1,i+1);
        }
    }
    void rod(Vec a,Vec b,float ar,float br,Matl m,int sectors=10) {
        const Vec direction=unit(b-a);
        if(length(direction)<.1f) return;
        const Vec tangent=unit(cross(direction,std::abs(direction.y)>.91f ? Vec{1,0,0} : Vec{0,1,0}));
        const Vec bitangent=cross(direction,tangent);
        const auto normal=[&](int i){const float t=2*pi*i/sectors; return tangent*std::cos(t)+bitangent*std::sin(t);};
        for(int i=0;i<sectors;++i) {
            const auto u=normal(i),v=normal(i+1);
            vertex(a+u*ar,u,m); vertex(b+u*br,u,m); vertex(b+v*br,v,m);
            vertex(a+u*ar,u,m); vertex(b+v*br,v,m); vertex(a+v*ar,v,m);
            vertex(a,-direction,m);vertex(a+u*ar,-direction,m);vertex(a+v*ar,-direction,m);
            vertex(b,direction,m);vertex(b+v*br,direction,m);vertex(b+u*br,direction,m);
        }
    }
    template<class F> void surface(int w,int h,F point,Matl m) {
        auto evaluate=[&](int i,int j) {
            const float x=static_cast<float>(i)/w,y=static_cast<float>(j)/h;
            const auto n=unit(cross(point(x,y+.001f)-point(x,y-.001f),point(x+.001f,y)-point(x-.001f,y)));
            vertex(point(x,y),n,m);
        };
        for(int j=0;j<h;++j) for(int i=0;i<w;++i) {
            evaluate(i,j);evaluate(i,j+1);evaluate(i+1,j+1);
            evaluate(i,j);evaluate(i+1,j+1);evaluate(i+1,j);
        }
    }
    void book(Vec base,Vec size,Matl cover,float angle=0) {
        box(base,size,cover,angle);
        box(base+Vec{0,.001f,0}+yaw({.013f,0,0},angle),{size.x-.009f,size.y*.63f,size.z-.015f},paper,angle);
        box(base+yaw({-size.x*.45f,0,0},angle),{size.x*.14f,size.y+.006f,size.z+.006f},cover,angle);
    }
    void profile(Vec center,std::initializer_list<std::pair<float,float>> stops,Matl m,float tilt=0,int sectors=22) {
        auto a=stops.begin();
        for(auto b=a+1;b!=stops.end();a=b++) for(int i=0;i<sectors;++i) {
            const float t=2*pi*i/sectors, u=2*pi*(i+1)/sectors;
            const Vec radial{std::cos(t),0,std::sin(t)}, next{std::cos(u),0,std::sin(u)};
            const float rise=b->second-a->second, run=b->first-a->first;
            auto put=[&](const auto& stop,Vec r) {
                const auto n=unit(r*rise+Vec{0,-run,0});
                vertex(center+pitch(r*stop.first+Vec{0,stop.second,0},tilt),pitch(n,tilt),m);
            };
            put(*a,radial); put(*b,radial); put(*b,next);
            put(*a,radial); put(*b,next); put(*a,next);
        }
    }
};
Vec rgb(unsigned hex) { return {
    std::pow(((hex>>16)&255)/255.f,2.2f),std::pow(((hex>>8)&255)/255.f,2.2f),std::pow((hex&255)/255.f,2.2f)};
}
void frameBox(Mesh& m,Vec center,float width,float height,Matl material) {
    for(float s:{-1.f,1.f}) {
        m.box(center+Vec{s*width*.5f,0,0},{.075f,height,.11f},material);
        m.box(center+Vec{0,s*height*.5f,0},{width+.075f,.077f,.11f},material);
    }
}
constexpr float windowL=-2.83f,windowR=-.70f,windowBottom=1.49f,windowTop=2.88f,wallZ=-2.61f;
constexpr float doorL=2.06f,doorR=3.06f,doorHeight=2.33f;
void ceilingBand(Mesh& m,Vec a,Vec b) { m.rod(a,b,.033f,.033f,trim,4); }
void wall(Mesh& m,float x0,float x1,float y0,float y1) {
    m.box({(x0+x1)*.5f,(y0+y1)*.5f,wallZ},{x1-x0,y1-y0,.157f},plaster);
    if(y0<1.12f) m.box({(x0+x1)*.5f,(y0+1.12f)*.5f,wallZ+.08f},{x1-x0,1.12f-y0,.015f},wallGreen);
}
void bedding(Mesh& m,bool open,float blanket,float tuck) {
    const Vec center{-1.99f,.625f,-.60f};
    const float ripple=open ? .035f : .023f;
    m.surface(24,33,[&](float u,float v){
        const float across=(u-.5f)*1.26f;
        const float edge=smooth((std::abs(across)-.48f)/.18f);
        const float ridge=std::sin(u*31.f+v*2.7f)*(.55f+.45f*std::sin(v*4.f)*std::sin(v*4.f));
        const float draw=std::sin(v*19.f+u*7.2f)*.012f+ridge*ripple;
        return center+Vec{across,.047f-edge*.178f+draw+tuck*.107f*std::exp(-21*(1-u)*(1-u)-12*(v-.43f)*(v-.43f)),-.44f+v*mix(1.23f,1.56f,blanket)};
    },quilt);
    for(float u:{.085f,.155f,.845f,.915f}) {
        Vec previous{};
        for(int i=0;i<=26;++i) {
            const float v=i/26.f, across=(u-.5f)*1.26f;
            const float edge=smooth((std::abs(across)-.48f)/.18f);
            const float ridge=std::sin(u*31.f+v*2.7f)*(.55f+.45f*std::pow(std::sin(v*4.f),2));
            const Vec p=center+Vec{across,.049f-edge*.178f+std::sin(v*19.f+u*7.2f)*.012f+ridge*ripple+tuck*.107f*std::exp(-21*(1-u)*(1-u)-12*(v-.43f)*(v-.43f)),
                -.44f+v*mix(1.23f,1.56f,blanket)};
            if(i) m.rod(previous,p,.003f,.003f,Matl{{.46f,.46f,.327f}},4);
            previous=p;
        }
    }
}
void decorate(Mesh& m,bool care) {
    m.box({0,-.135f,0},{6.92f,.27f,5.50f},Matl{{.35f,.319f,.257f}});
    m.box({0,-.266f,0},{7.01f,.045f,5.59f},iron);
    for(int z=0;z<9;++z) for(int x=0;x<11;++x) {
        const float tone=.97f+.025f*std::sin((x*41+z*47)*1.78f);
        const Vec color=Vec{.374f,.351f,.281f}*tone;
        m.bevelBox({-3.165f+x*.63f,.003f,-2.405f+z*.60f},{.619f,.019f,.588f},.004f,Matl{color,.86f,0,0,1});
    }
    m.box({-3.38f,1.63f,-.46f},{.17f,3.26f,4.42f},plaster);
    m.box({-3.285f,.572f,-.46f},{.026f,1.14f,4.42f},wallGreen);
    m.box({-3.260f,1.135f,-.46f},{.058f,.045f,4.42f},trim);
    m.box({-3.26f,.07f,-.46f},{.10f,.14f,4.42f},trim);
    for(auto [l,r]:{std::pair{-3.47f,windowL},std::pair{windowR,doorL},std::pair{doorR,3.43f}}) wall(m,l,r,0,3.25f);
    wall(m,windowL,windowR,0,windowBottom); wall(m,windowL,windowR,windowTop,3.25f);
    wall(m,doorL,doorR,doorHeight,3.25f);
    m.box({-.62f,3.245f,wallZ},{5.76f,.074f,.275f},trim);
    m.box({-3.38f,3.245f,-.46f},{.25f,.074f,4.42f},trim);
    m.box({-.60f,1.135f,wallZ+.09f},{5.29f,.045f,.063f},trim);
    m.box({-.62f,.06f,wallZ+.109f},{5.30f,.12f,.095f},trim);
    const float mid=(windowL+windowR)*.5f;
    frameBox(m,{mid,(windowTop+windowBottom)*.5f,-2.54f},windowR-windowL,windowTop-windowBottom,trim);
    m.box({mid,windowBottom-.059f,-2.476f},{2.31f,.076f,.36f},Matl{{.40f,.452f,.362f}});
    for(int i=1;i<9;++i) {
        const float x=mix(windowL,windowR,i/9.f);
        m.rod({x,windowBottom,-2.527f},{x,windowTop,-2.527f},.022f,.022f,iron,8);
    }
    m.box({mid,2.253f,-2.527f},{2.124f,.035f,.041f},iron);
    for(float y:{.1f,1.12f,2.31f})
        m.box({(doorL+doorR)*.5f,y,wallZ-.31f},{1.38f,.045f,.86f},iron);
    frameBox(m,{(doorL+doorR)*.5f,doorHeight*.5f,-2.48f},doorR-doorL,doorHeight,iron);
    m.box({(doorL+doorR)*.5f,1.24f,-2.98f},{1.03f,2.45f,.06f},Matl{{.063f,.096f,.077f}});
    for(float x:{-2.54f,-1.44f}) for(float z:{-1.76f,.41f}) {
        m.rod({x,.016f,z},{x,z<0 ? .94f : .68f,z},.027f,.027f,steel,10);
        m.ellipsoid({x,z<0 ? .94f : .68f,z},{.030f,.030f,.030f},brass,0,0,5,8);
    }
    for(float z:{-1.76f,.41f}) {
        for(float y:{.39f,z<0 ? .86f : .61f}) m.rod({-2.54f,y,z},{-1.44f,y,z},.023f,.023f,steel);
        for(int i=0;i<6;++i) m.rod({-2.47f+i*.19f,.38f,z},{-2.47f+i*.19f,z<0 ? .85f : .61f,z},.012f,.012f,steel,7);
    }
    for(float x:{-2.55f,-1.43f}) m.box({x,.40f,-.685f},{.052f,.079f,2.15f},steel);
    m.bevelBox({-1.99f,.52f,-.68f},{1.12f,.21f,2.10f},.064f,linen);
    m.ellipsoid({-2.0f,.648f,-1.40f},{.455f,.104f,.285f},Matl{{.69f,.649f,.53f}},0,.15f);
    m.ellipsoid({-2.0f,.67f,-1.41f},{.395f,.097f,.249f},linen,0,.15f);
    m.box({-1.32f,.195f,-.26f},{.17f,.22f,.46f},Matl{{.208f,.163f,.096f}},-.13f);

    m.bevelBox({1.34f,.881f,.16f},{.79f,.078f,.64f},.017f,wood);
    m.box({1.34f,.279f,.16f},{.74f,.051f,.58f},endGrain);
    for(float x:{.99f,1.68f}) for(float z:{-.109f,.429f})
        m.box({x,.449f,z},{.057f,.87f,.054f},endGrain);
    m.book({1.44f,.312f,.21f},{.29f,.06f,.29f},maroon,-.12f);
    m.book({1.48f,.364f,.19f},{.31f,.041f,.25f},blue,.19f);
    m.box({1.57f,.927f,.024f},{.227f,.014f,.197f},Matl{{.428f,.323f,.182f}},.25f);
    m.rod({1.48f,.946f,.103f},{1.66f,.946f,.092f},.013f,.012f,brass,7);

    m.bevelBox({1.42f,.894f,-1.99f},{1.33f,.066f,.84f},.013f,wood);
    for(float x:{.818f,2.02f}) for(float z:{-2.33f,-1.64f}) m.box({x,.443f,z},{.060f,.879f,.059f},endGrain);
    m.box({1.44f,.748f,-1.638f},{1.147f,.191f,.103f},endGrain);
    m.box({1.58f,.757f,-1.576f},{.659f,.131f,.028f},wood);
    m.rod({1.49f,.753f,-1.552f},{1.67f,.753f,-1.552f},.011f,.011f,brass,8);
    m.box({1.40f,.931f,-1.83f},{.525f,.015f,.39f},paper,.09f);
    m.book({1.76f,.97f,-2.20f},{.29f,.066f,.26f},maroon,.17f);
    m.book({1.74f,1.015f,-2.19f},{.305f,.034f,.28f},blue,-.12f);
    m.rod({1.36f,.951f,-1.71f},{1.61f,.951f,-1.80f},.009f,.006f,maroon,7);
    for(int i=0;i<5;++i) m.box({1.31f,.941f,-1.77f-i*.039f},{.235f,.002f,.005f},Matl{{.31f,.249f,.156f}},.09f);
    m.rod({1.96f,.927f,-1.84f},{1.96f,.952f,-1.84f},.105f,.083f,iron);
    m.rod({1.96f,.943f,-1.84f},{1.94f,1.343f,-1.89f},.014f,.014f,brass);
    m.rod({1.94f,1.343f,-1.89f},{1.774f,1.392f,-1.88f},.015f,.015f,brass);
    m.profile({1.76f,1.375f,-1.88f},{{.146f,-.100f},{.127f,-.07f},{.057f,.065f},{0,.066f}},
        Matl{{.136f,.285f,.225f},.38f,.29f},-.17f);

    m.box({-.06f,1.20f,-2.40f},{.844f,.07f,.38f},wood);
    for(float x:{-.39f,.28f}) m.box({x,1.12f,-2.489f},{.05f,.16f,.139f},endGrain);
    m.bevelBox({-.11f,1.366f,-2.413f},{.476f,.263f,.252f},.02f,Matl{{.227f,.111f,.058f},.52f});
    m.box({-.162f,1.366f,-2.275f},{.324f,.202f,.023f},Matl{{.118f,.124f,.093f}});
    for(int i=0;i<10;++i)
        m.box({-.307f+.033f*i,1.369f,-2.259f},{.008f,.162f,.010f},Matl{{.335f,.367f,.256f}},.06f);
    for(float y:{1.31f,1.40f}) m.rod({.081f,y,-2.292f},{.081f,y,-2.251f},.025f,.024f,brass,12);
    m.rod({-.305f,1.50f,-2.445f},{-.419f,1.72f,-2.47f},.007f,.004f,steel,6);
    for(float x:{.262f,.325f,.385f}) m.book({x,1.291f,-2.442f},{.056f,.119f,.198f},x<.32f ? blue : maroon);
    m.box({.383f,2.14f,-2.49f},{.63f,.074f,.20f},endGrain);
    m.box({.395f,2.31f,-2.51f},{.39f,.271f,.081f},Matl{{.194f,.121f,.071f}});
    m.box({.395f,2.314f,-2.46f},{.336f,.225f,.024f},paper);
    for(int i=0;i<9;++i) {
        const float x=.253f+.033f*i;
        m.box({x,2.311f+.037f*std::sin(i*.55f),-2.442f},{.016f,.008f,.003f},blue);
    }
    m.rod({.962f,2.496f,-2.54f},{.962f,2.496f,-2.452f},.202f,.202f,endGrain,30);
    m.rod({.962f,2.496f,-2.452f},{.962f,2.496f,-2.443f},.174f,.174f,paper,30);
    for(int n=0;n<12;++n) {
        const float a=2*pi*n/12;
        m.rod({.962f+.156f*std::sin(a),2.496f+.156f*std::cos(a),-2.438f},
              {.962f+.145f*std::sin(a),2.496f+.145f*std::cos(a),-2.438f},.0045f,.0045f,iron,5);
    }

    m.profile({-2.85f,.87f,1.47f},{{.13f,-.18f},{.269f,-.10f},{.32f,.006f},{.31f,.024f},{.279f,.023f},
        {.245f,-.005f},{.17f,-.106f},{0,-.126f}},ceramic);
    m.rod({-2.85f,.03f,1.47f},{-2.85f,.727f,1.47f},.17f,.108f,ceramic);
    m.rod({-2.85f,.871f,1.253f},{-2.85f,1.069f,1.253f},.021f,.021f,brass);
    m.rod({-2.85f,1.066f,1.253f},{-2.85f,1.066f,1.407f},.022f,.023f,brass);
    m.rod({-2.85f,1.066f,1.407f},{-2.85f,1.022f,1.407f},.023f,.023f,brass);
    m.box({-3.263f,1.524f,1.42f},{.05f,.477f,.346f},iron);
    m.box({-3.235f,1.524f,1.42f},{.014f,.435f,.307f},Matl{{.355f,.433f,.421f},.14f,.68f,.09f});
    if(!care) {
    m.box({-2.88f,.864f,-2.031f},{.62f,.05f,.612f},wood);
    m.box({-2.88f,.425f,-2.031f},{.60f,.845f,.572f},Matl{{.142f,.226f,.192f}});
    m.box({-2.87f,.525f,-1.729f},{.536f,.56f,.023f},trim);
    m.rod({-2.716f,.515f,-1.702f},{-2.716f,.608f,-1.702f},.011f,.011f,brass);
    m.box({-2.87f,.894f,-2.03f},{.49f,.044f,.388f},linen,-.05f);
    m.box({-2.91f,.929f,-2.06f},{.38f,.033f,.33f},blue,.08f);
    m.box({-2.91f,.952f,-2.07f},{.315f,.023f,.26f},linen,.12f);
    }
    // Low wall pipes and the edge trim read as part of the room at any camera distance.
    ceilingBand(m,{-3.268f,.20f,-2.48f},{-3.268f,.20f,1.52f});
    ceilingBand(m,{-3.251f,.20f,1.52f},{-3.251f,.69f,1.52f});
    for(int i=0;i<8;++i) {
        const float x=-1.276f+.074f*i;
        m.box({x,.522f,-2.456f},{.054f,.437f,.14f},Matl{{.284f,.340f,.281f},.64f,.25f});
    }
    m.rod({-1.43f,.30f,-2.455f},{-.707f,.30f,-2.455f},.020f,.020f,steel);
    m.rod({-1.43f,.736f,-2.455f},{-.707f,.736f,-2.455f},.022f,.022f,steel);
}
void door(Mesh& m,float opening) {
    const Vec hinge{doorR-.03f,0,-2.53f};
    const auto p=[&](Vec v){return hinge+yaw(v,opening);};
    const Matl green{{.097f,.196f,.16f},.67f,.16f};
    m.box(p({-.47f,1.16f,0}),{.945f,2.29f,.094f},green,opening);
    for(float y:{.53f,1.57f}) {
        m.box(p({-.47f,y,.053f}),{.76f,.71f,.028f},trim,opening);
        m.box(p({-.47f,y,.069f}),{.69f,.64f,.015f},green,opening);
    }
    m.box(p({-.47f,1.79f,.083f}),{.239f,.082f,.024f},brass,opening);
    m.box(p({-.47f,1.79f,.098f}),{.174f,.032f,.013f},iron,opening);
    m.rod(p({-.80f,1.09f,.056f}),p({-.80f,1.09f,.112f}),.023f,.023f,brass);
    m.rod(p({-.80f,1.09f,.112f}),p({-.70f,1.09f,.112f}),.016f,.013f,brass,8);
}
void sash(Mesh& m,float opening) {
    const Vec origin{windowL+.062f,(windowTop+windowBottom)*.5f,-2.59f};
    const auto p=[&](Vec v){return origin+yaw(v,-opening);};
    for(float y:{-.583f,0.f,.583f}) m.box(p({.50f,y,0}),{1.009f,.041f,.051f},steel,-opening);
    for(float x:{.003f,1.001f}) m.box(p({x,0,0}),{.043f,1.20f,.051f},steel,-opening);
    m.rod(p({.941f,-.041f,.027f}),p({.941f,.081f,.092f}),.013f,.013f,brass,8);
}
void mug(Mesh& m,Vec position,float tilt,float scale) {
    const auto first=m.vertices.size();
    constexpr Matl enamel{{.33f,.59f,.51f},.28f,.07f}, rim{{.74f,.78f,.64f},.23f,.20f};
    m.profile(position,{{0,-.115f},{.054f,-.115f},{.068f,-.101f},{.081f,.097f},
        {.080f,.107f},{.068f,.106f},{.065f,-.085f},{0,-.093f}},enamel,tilt,20);
    m.profile(position,{{.081f,.096f},{.082f,.104f},{.077f,.111f},{.068f,.107f}},rim,tilt,20);
    m.profile(position,{{0,.044f},{.072f,.045f}},Matl{{.088f,.175f,.156f},.12f,.36f},tilt,20);
    Vec last{};
    for(int i=0;i<=12;++i) {
        const float t=-pi*.5f+i*pi/12;
        const auto p=position+pitch({(scale<1 ? 1.f : -1.f)*(.069f+.076f*std::cos(t)),.010f+.061f*std::sin(t),0},tilt);
        if(i) m.rod(last,p,.012f,.012f,enamel,7);
        last=p;
    }
    for(auto i=first;i<m.vertices.size();++i) m.vertices[i].position=position+(m.vertices[i].position-position)*scale;
}
Vec elbow(Vec shoulder,Vec wrist,Vec pole,float upper,float lower) {
    const auto ray=unit(wrist-shoulder);
    const float d=std::clamp(length(wrist-shoulder),.04f,upper+lower-.0001f);
    const float along=(upper*upper-lower*lower+d*d)/(2*d);
    const float h=std::sqrt(std::max(0.f,upper*upper-along*along));
    return shoulder+ray*along+unit(pole-ray*dot(pole,ray))*h;
}
struct JointFrame {
    Vec origin, rest, axis, turn;
    float lengthScale, cosine;
    Vec rotate(Vec v) const {
        if(cosine<-.9999f) return turn*(2.f*dot(turn,v))-v;
        return v+cross(turn,v)+cross(turn,cross(turn,v))/(1.f+cosine);
    }
};
void dress(Mesh& mesh,const Uniform& uniform,const std::array<std::array<Vec,2>,9>& posed,
           float facing, float sleep,Matl top,Matl pants,int garment) {
    std::array<JointFrame,9> frames;
    const auto orient=[&](Vec v){return lerp(yaw(v,facing),Vec{v.x,v.z,-v.y},sleep);};
    for(unsigned i=0;i<frames.size();++i) {
        auto& f=frames[i];
        auto& bind=uniform.bones[i];
        Vec ray=posed[i][1]-posed[i][0],rest=bind[1]-bind[0];
        f.origin=posed[i][0]; f.rest=bind[0]; f.axis=unit(orient(rest));
        auto direction=unit(ray);
        f.turn=cross(f.axis,direction); f.cosine=std::clamp(dot(f.axis,direction),-1.f,1.f);
        if(f.cosine<-.9999f) f.turn=unit(cross(f.axis,std::abs(f.axis.x)<.8f ? Vec{1,0,0} : Vec{0,0,1}));
        f.lengthScale=length(ray)/length(rest);
    }
    std::vector<Vertex> posedVertices; posedVertices.reserve(uniform.vertices.size());
    for(auto& v:uniform.vertices) {
        auto apply=[&](const JointFrame& f){
            Vec offset=orient(v.position-f.rest);
            return f.origin+f.rotate(offset+f.axis*((f.lengthScale-1)*dot(offset,f.axis)));
        };
        const auto& first=frames[v.first];const auto& second=frames[v.second];
        auto n=orient(v.normal);
        Vec pos=lerp(apply(first),apply(second),v.blend);
        Vec normal=unit(lerp(first.rotate(n),second.rotate(n),v.blend));
        Matl mat=v.trousers>.5f ? pants : top;
        const bool front=v.normal.z>.13f;
        int fabric=v.trousers>.5f ? 10 : 5+garment;
        posedVertices.push_back({pos,normal,mat.color*v.tone,mat.rough,mat.metal,0,float(fabric),
            v.position.x, v.position.y+(front ? 0.f : 4.f)});
    }
    for(auto idx:uniform.indices) mesh.vertices.push_back(posedVertices[idx]);
}
void builtInFixtures(Mesh& m) {
    const Vec bowl=toiletBowl;
    m.profile(bowl,{{.13f,0},{.15f,.045f},{.132f,.185f},{.205f,.28f},{.264f,.387f},
        {.263f,.423f},{.214f,.430f},{.201f,.393f},{.143f,.31f},{.060f,.27f},{0,.265f}},ceramic,0,30);
    m.bevelBox(bowl+Vec{-.234f,.642f,0},{.185f,.34f,.388f},.035f,ceramic);
    m.bevelBox(bowl+Vec{-.239f,.817f,0},{.213f,.048f,.411f},.012f,linen);
    m.rod(bowl+Vec{-.246f,.425f,0},bowl+Vec{-.246f,.535f,0},.039f,.031f,steel);
    m.rod(bowl+Vec{0,.426f,-.23f},bowl+Vec{0,.426f,.23f},.011f,.011f,steel,12);
    m.profile(bowl+Vec{0,.428f,0},{{.213f,0},{.245f,0},{.245f,.018f},{.211f,.026f},{.205f,.007f}},linen,0,32);
    m.rod({-2.11f,.01f,1.975f},{-2.11f,1.28f,1.975f},.025f,.025f,iron);
    m.rod({-3.21f,1.28f,1.975f},{-2.11f,1.28f,1.975f},.014f,.014f,steel);
    for(float side:{-1.f,1.f}) {
        m.bevelBox({-2.88f,.431f,-2.08f+side*.291f},{.61f,.834f,.043f},.012f,trim);
        m.bevelBox({-2.88f,.446f+side*.386f,-2.08f},{.61f,.044f,.62f},.012f,wood);
    }
    m.bevelBox({-2.88f,.44f,-2.08f},{.61f,.036f,.586f},.009f,wood);
    m.bevelBox({-3.167f,.47f,-2.08f},{.035f,.79f,.58f},.007f,trim);
    m.bevelBox({-2.88f,.875f,-2.08f},{.661f,.067f,.659f},.017f,wood);
    m.profile(laundryHamper-Vec{0,.47f,0},{{.105f,0},{.141f,.09f},{.164f,.446f},{.162f,.458f},{.143f,.458f},{.137f,.43f},{.11f,.055f},{0,.055f}},endGrain,0,24);
    for(int i=0;i<12;++i) {
        const float a=i*2*pi/12;
        const Vec ray{std::cos(a),0,std::sin(a)};
        m.rod(laundryHamper+ray*.139f-Vec{0,.38f,0},laundryHamper+ray*.162f-Vec{0,.025f,0},.005f,.005f,wood,6);
    }
    m.rod(washclothHook+Vec{-.10f,.068f,0},washclothHook+Vec{.09f,.068f,0},.014f,.014f,steel);
    m.bevelBox({-2.91f,.909f,1.706f},{.122f,.03f,.090f},.009f,steel);
    m.bevelBox({-2.91f,.94f,1.706f},{.095f,.026f,.067f},.012f,Matl{{.46f,.55f,.42f}});
    m.rod({-2.85f,.845f,1.48f},{-2.85f,.61f,1.48f},.042f,.033f,steel);
    m.rod({-2.85f,.61f,1.48f},{-3.18f,.61f,1.48f},.034f,.034f,steel);
}
Matl shirtMaterial(int id) {
    constexpr std::array shirts{Matl{{.33f,.155f,.070f},.90f},blue,quilt,Matl{{.41f,.406f,.345f},.94f}};
    return shirts[std::clamp(id,0,3)];
}
void foldedFabric(Mesh& m,Vec p,Vec dims,Matl cloth,float facing) {
    m.box(p,dims,cloth,facing);
    m.box(p+Vec{0,dims.y*.36f,0},dims*.94f,Matl{cloth.color*1.12f,.93f},facing);
}
void activeFixtures(Mesh& m,const Game& game,const Visual& v,float time) {
    const auto& care=v.care;
    const bool meals=care.fixture==Fixture::Dining, washing=care.fixture==Fixture::Washbasin;
    const bool bathroom=care.fixture==Fixture::Toilet, clothes=care.fixture==Fixture::Wardrobe;
    const float basinFlow=v.routine.site==Site::Basin ? v.routine.flow : care.water;
    const float chair=meals ? care.chair : 0.f;
    const Vec stool{mix(1.14f,.54f,chair),.465f,.085f};
    m.bevelBox(stool,{.37f,.058f,.33f},.019f,wood);
    for(float x:{-.121f,.121f}) for(float z:{-.107f,.107f})
        m.rod(stool+Vec{x,-.455f,z},stool+Vec{x,-.034f,z},.022f,.020f,iron);
    m.rod(stool+Vec{-.122f,-.27f,-.107f},stool+Vec{.122f,-.27f,-.107f},.013f,.013f,iron);

    if(game.trayServed() || meals) {
        m.bevelBox(diningTray,{.334f,.021f,.377f},.010f,steel);
        const auto food=tableMeal(v.activity) ? v.activity : game.trayFood();
        const int eaten=meals && care.progress<.075f ? 0 : game.trayBites();
        if(food==Action::Fruit) {
            const Vec apple=meals && care.propVisible ? care.objectTip : diningTray+Vec{0,.087f,.024f};
            const float size=mix(.043f,.020f,eaten/float(bitesPerMeal));
            m.ellipsoid(apple,{size,.043f,size*.95f},maroon,0,.13f,10,16);
            m.rod(apple+Vec{0,.037f,0},apple+Vec{.004f,.056f,0},.0035f,.002f,endGrain,6);
            if(eaten>0) m.ellipsoid(apple+Vec{.005f,.002f,.019f},{size*.83f,.034f,size*.61f},linen,0,0,7,12);
        } else {
            if(food==Action::Oats) m.profile(diningTray+Vec{0,.017f,.022f},
                {{.068f,0},{.097f,.025f},{.113f,.083f},{.105f,.086f},{.091f,.065f},{.070f,.027f},{0,.026f}},ceramic,0,24);
            else m.profile(diningTray+Vec{0,.017f,.022f},
                {{.073f,0},{.118f,.020f},{.131f,.042f},{.115f,.044f},{.091f,.027f},{0,.025f}},ceramic,0,24);
            for(int i=eaten;i<bitesPerMeal;++i) {
                const Matl color=food==Action::Oats ? linen : i%2 ? Matl{{.39f,.201f,.07f}} : Matl{{.255f,.283f,.108f}};
                m.ellipsoid(mealPiece(i),{.034f,.023f,.032f},color,.1f*i,0,6,12);
            }
            const Vec tip=meals && care.propVisible ? care.objectTip : diningTray+Vec{.006f,.023f,-.183f};
            const Vec grip=meals && care.propVisible ? care.object : tip+Vec{-.147f,0,0};
            const Vec spoonAxis=unit(tip-grip);
            m.rod(grip-spoonAxis*.038f,tip-spoonAxis*.020f,.008f,.004f,steel,10);
            m.ellipsoid(tip,{.033f,.006f,.020f},steel,std::atan2(spoonAxis.x,spoonAxis.z)+pi*.5f,0,8,16);
            if(meals && care.propVisible && tip.y>1.042f && care.jaw<.37f && eaten<bitesPerMeal)
                m.ellipsoid(tip+Vec{0,.014f,0},{.021f,.014f,.013f},food==Action::Oats ? linen : Matl{{.46f,.25f,.10f}},0,0,6,12);
        }
        if(meals && care.progress<.075f && v.activity==Action::Meal) m.bevelBox(diningTray+Vec{0,.073f,.025f},{.291f,.033f,.299f},.014f,steel);
    }
    m.rod(basinHandle+Vec{-.092f,-.008f,0},basinHandle,.012f,.012f,steel);
    const float tap=washing ? care.tap : basinFlow;
    m.rod(basinHandle,tapGrip(tap),.013f,.010f,brass);
    if(basinFlow>.01f) {
        const Matl water{{.59f,.71f,.73f},.14f,.24f};
        constexpr int segments=9;
        for(int i=0;i<segments;++i) {
            const float p=(i+.25f)/segments,q=(i+.94f)/segments;
            auto stream=[&](float t){return basinOutlet+Vec{.009f*std::sin(time*14+t*10)*t,-.175f*t,.035f*t*t};};
            m.rod(stream(p),stream(q),.006f*(1-p*.70f)*basinFlow,.004f*basinFlow,water,8);
        }
        const Vec pool{-2.833f,.846f,1.459f};
        m.profile(pool,{{0,0},{.13f,0}},Matl{{.36f,.49f,.48f},.17f,.28f},0,24);
        for(int i=0;i<6;++i) {
            const float phase=std::fmod(time*2.8f+i*.15f,1.f);
            const Vec arc{std::cos(i*2.39f)*.085f*phase,.085f*std::sin(pi*phase),std::sin(i*2.39f)*.085f*phase};
            m.ellipsoid(pool+arc,{.004f,.007f,.004f},water,0,0,5,8);
        }
    }
    const bool towelHeld=washing && care.propVisible;
    const Vec towel=towelHeld ? care.object : washclothHook;
    m.surface(12,12,[&](float u,float t){
        const float span=(u-.5f)*(towelHeld ? .24f : .196f);
        return towel+Vec{-.038f*std::sin(u*19.f+t*3),-.232f*t,span+.015f*std::sin(u*16.f)*t};
    },linen);
    if(washing && !towelHeld && care.progress>.33f && care.progress<.63f) {
        for(int i=0;i<3;++i) {
            const float t=std::fmod(time*3.3f+i*.29f,1.f);
            const Vec hand=i%2 ? care.leftHand : care.rightHand;
            if(hand.y>1.06f) m.ellipsoid(hand+Vec{.03f*t,-.12f*t,.021f*(i-1)},{.0035f,.011f,.0035f},Matl{{.49f,.64f,.68f},.13f,.23f},0,0,5,8);
        }
    }

    const float flush=bathroom ? care.flush : 0.f;
    m.rod(flushHandle-Vec{.030f,0,0},flushGrip(flush),.014f,.012f,brass,10);
    const Vec inBowl=toiletBowl+Vec{0,.351f,0};
    m.profile(inBowl,{{0,0},{.108f,.001f}},Matl{{.34f,.46f,.48f},.22f,.22f},0,22);
    if(flush>.04f) for(int i=0;i<4;++i) {
        const float t=std::fmod(time*3.7f+i*.25f,1.f);
        const float rr=.010f+.121f*t;
        m.profile(inBowl+Vec{0,.005f+i*.001f,0},{{rr-.006f,0},{rr,0}},Matl{{.62f,.71f,.67f},.21f,.24f},0,24);
    }
    const float screen=bathroom ? care.screen : 0.f;
    m.surface(24,14,[&](float u,float t){
        return Vec{-3.21f+u*(.20f+.90f*screen),1.263f-t*.92f,1.982f+.041f*std::sin(u*37.f+t*1.5f)};
    },Matl{{.245f,.245f,.196f},.96f});

    const Vec frame=cabinetHinge;
    const float angle=clothes ? -1.21f*care.hinge : 0.f;
    auto panel=[&](Vec p){return frame+yaw(p,angle);};
    m.box(panel({0,0,.284f}),{.042f,.766f,.572f},trim,angle);
    m.box(panel({.026f,.008f,.284f}),{.014f,.692f,.488f},wallGreen,angle);
    m.rod(panel({.044f,.00f,.48f}),panel({.044f,.14f,.48f}),.015f,.015f,brass,10);
    const int next=(game.outfit()+1)%(game.stock(7) ? 3 : 2);
    if(!clothes || care.progress<.29f || care.progress>.83f)
        foldedFabric(m,foldedShirt,{.29f,.047f,.275f},shirtMaterial(next),.03f);
    if(clothes && care.propVisible) {
        if(care.clothSpread<.38f) foldedFabric(m,care.object,{.15f,.046f,.22f},shirtMaterial(care.garment),-pi/2);
        else m.surface(19,23,[&](float u,float t){
            const float width=.39f-.105f*smooth((t-.35f)/.24f);
            const float sway=.025f*std::sin(time*4.f+u*17.f)*(1-t*.49f);
            return care.object+Vec{-.042f*std::sin(u*15.f+t*5.f)+sway,-.318f*t,(u-.5f)*width};
        },shirtMaterial(care.garment));
    }
    if(clothes && care.progress>=.76f && care.progress<.845f)
        foldedFabric(m,care.rightHand+Vec{0,-.069f,0},{.127f,.055f,.166f},shirtMaterial(care.priorOutfit),.22f);
    if(game.hamperShirt()>=0)
        foldedFabric(m,laundryHamper-Vec{0,.080f,0},{.173f,.053f,.190f},shirtMaterial(game.hamperShirt()),.19f);
}

void stoolAt(Mesh& m,Vec feet,float seat,float facing) {
    m.bevelBox(feet+Vec{0,seat,0},{.39f,.056f,.34f},.018f,wood);
    for(float x:{-.126f,.126f}) for(float z:{-.108f,.108f}) {
        const auto leg=yaw({x,0,z},facing);
        m.rod(feet+leg,feet+leg+Vec{0,seat-.021f,0},.022f,.020f,steel);
    }
}
void progressionFixtures(Mesh& m) {
    m.bevelBox({-1.25f,.025f,2.31f},{.84f,.068f,.69f},.037f,ceramic);
    for(float x:{-.060f,.060f}) m.box({-1.25f+x,.063f,2.34f},{.017f,.006f,.11f},iron);
    m.rod({-1.62f,.068f,2.62f},{-1.62f,2.27f,2.62f},.021f,.020f,steel);
    m.rod({-1.62f,2.27f,2.62f},{-1.25f,2.27f,2.45f},.024f,.027f,steel);
    m.profile({-1.25f,2.229f,2.45f},{{.010f,.033f},{.041f,.014f},{.062f,0},{.058f,-.010f}},steel,0,20);
    m.rod({-1.62f,2.25f,2.60f},{-.87f,2.25f,2.60f},.014f,.014f,steel);
    m.bevelBox({2.52f,1.26f,-2.403f},{.24f,.335f,.092f},.022f,iron);
    for(int i=0;i<9;++i)
        m.box({2.474f+(i%3)*.046f,1.28f-(i/3)*.041f,-2.35f},{.022f,.026f,.012f},brass);
    m.box({-.72f,1.235f,-2.517f},{.62f,.21f,.015f},Matl{{.31f,.42f,.40f},.9f,0,0,0});
}
void renovatedCell(Mesh& m) {
    const Matl oak{{.18f,.082f,.039f},.57f,0,0,2};
    const Matl enamel{{.084f,.16f,.15f},.43f,.38f,0,13};
    const Matl joint{{.23f,.25f,.205f},.93f,0,0,12};
    const Matl porcelain{{.58f,.63f,.61f},.27f,.02f,0,12};
    // Beveled window reveals, drain holes and mounting plates sit in front of the old rough opening.
    const float mid=(windowL+windowR)*.5f;
    m.bevelBox({mid,1.447f,-2.409f},{2.31f,.076f,.26f},.018f,joint);
    for(float x:{windowL,windowR}) m.bevelBox({x,2.185f,-2.489f},{.093f,1.39f,.155f},.018f,enamel);
    for(int i=1;i<9;++i) {
        const float x=mix(windowL,windowR,i/9.f);
        for(float y:{1.542f,2.831f}) {
            m.bevelBox({x,y,-2.534f},{.067f,.045f,.069f},.008f,enamel);
            m.rod({x,y,-2.502f},{x,y,-2.491f},.010f,.009f,iron,6);
        }
    }
    const Matl painted{{.15f,.28f,.263f},.75f,.10f,0,13};
    for(float z:{-2.44f,-1.58f,-.71f,.15f,1.01f,1.69f}) {
        m.bevelBox({-3.262f,1.141f,z},{.059f,.049f,.831f},.009f,painted);
        m.bevelBox({-3.262f,.090f,z},{.061f,.097f,.840f},.010f,painted);
    }
    for(float x:{-2.82f,-1.90f,-.98f,-.06f,.86f,1.73f})
        m.bevelBox({x,1.144f,-2.468f},{.892f,.049f,.065f},.009f,painted);
    // Ceramic splashback with individual glazed tiles, conduit and a capped water outlet.
    m.box({-3.38f,1.625f,2.207f},{.17f,3.25f,.925f},plaster);
    m.box({-3.264f,1.14f,1.726f},{.053f,1.32f,1.93f},joint);
    for(int y=0;y<7;++y) for(int z=0;z<11;++z) {
        const float shade=.87f+.10f*std::sin(y*9.3f+z*4.2f);
        const Matl glaze{porcelain.color*shade,.31f,.02f,0,12};
        m.bevelBox({-3.230f,.576f+y*.186f,.849f+z*.174f},{.032f,.178f,.166f},.005f,glaze);
    }
    for(float x:{-1.53f,-1.43f}) {
        m.rod({x,.13f,2.63f},{x,.87f,2.63f},.018f,.018f,enamel);
        m.rod({x,.87f,2.63f},{x,.89f,2.63f},.030f,.027f,brass,8);
    }
    for(float x:{-.47f,1.95f}) {
        m.rod({x,.19f,-2.456f},{x,2.95f,-2.456f},.012f,.012f,enamel);
        for(float y:{.29f,1.18f,2.45f,2.92f}) m.bevelBox({x,y,-2.45f},{.054f,.028f,.036f},.005f,iron);
    }
    m.bevelBox({2.52f,1.22f,-2.477f},{.086f,.105f,.030f},.012f,enamel);
    for(float x:{2.499f,2.541f}) m.rod({x,1.22f,-2.459f},{x,1.22f,-2.451f},.008f,.007f,steel,6);
    for(float z:{-1.74f,.39f}) for(float x:{-2.54f,-1.44f}) {
        m.bevelBox({x,.039f,z},{.10f,.060f,.10f},.012f,iron);
        for(float y:{.404f,.587f})
            m.rod({x,y,z-.041f},{x,y,z-.057f},.014f,.012f,steel,8);
    }
    m.bevelBox({1.443f,.738f,-1.579f},{1.19f,.038f,.042f},.009f,oak);
    for(float x:{.835f,2.005f})
        m.rod({x,.47f,-2.29f},{x,.82f,-1.66f},.016f,.013f,enamel);
    for(int i=0;i<7;++i) {
        const Vec book{-1.03f+.061f*i,1.278f+i*.005f,-2.30f};
        m.bevelBox(book,{.042f,.19f,.172f},.005f,std::array{wood,maroon,blue,quilt}[i%4]);
        m.box(book+Vec{0,-.048f,.091f},{.029f,.025f,.008f},linen);
    }
    m.bevelBox({-.85f,1.167f,-2.352f},{.52f,.040f,.32f},.012f,oak);
}
void installedFittings(Mesh& m,const Game& game,const Visual& v) {
    using U=CellUpgrade;
    using M=Motion;
    const Matl cotton{{.41f,.46f,.42f},.99f,0,0,11};
    const Matl mat{{.069f,.245f,.245f},.94f,0,0,14};
    const Matl enamel{{.075f,.15f,.15f},.45f,.30f,0,13};
    if(game.installed(U::Mattress)) {
        m.bevelBox({-1.99f,.631f,-.68f},{1.095f,.073f,2.08f},.036f,cotton);
        for(float x:{-2.536f,-1.444f}) m.rod({x,.632f,-1.65f},{x,.632f,.28f},.008f,.008f,linen,7);
        for(float z:{-.94f,.19f}) for(float x:{-2.541f,-1.439f})
            m.bevelBox({x,.608f,z},{.017f,.087f,.050f},.007f,quilt);
    }
    if(game.installed(U::Training)) {
        const bool use=v.routine.motion==M::Exercise || v.routine.motion==M::Balance || v.routine.motion==M::Stretch;
        const Vec station=location(Site::Exercise).feet;
        if(!use) {
            const Vec roll{.14f,.128f,-2.21f};
            m.rod(roll+Vec{-.31f,0,0},roll+Vec{.31f,0,0},.116f,.116f,mat,28);
            for(float x:{-.21f,.21f}) m.rod(roll+Vec{x-.018f,0,0},roll+Vec{x+.018f,0,0},.12f,.12f,iron,24);
            for(float r:{.024f,.049f,.076f,.098f})
                m.rod(roll+Vec{.310f,0,0},roll+Vec{.313f,0,0},r,r,Matl{mat.color*(.90f+r)},24);
        } else {
            const float spread=smooth(v.routine.progress/.13f)*smooth((1-v.routine.progress)/.095f);
            const float half=.19f+.53f*spread;
            m.bevelBox(station+Vec{0,.021f,0},{.88f,.026f,half*2},.012f,mat);
            const Vec curl=station+Vec{0,.031f+.054f*(1-spread),half-.026f};
            m.rod(curl-Vec{.43f,0,0},curl+Vec{.43f,0,0},.015f+.054f*(1-spread),.015f+.054f*(1-spread),mat,16);
            for(float x:{-.382f,.382f})
                m.rod(station+Vec{x,.035f,-half+.047f},station+Vec{x,.035f,half-.047f},.003f,.003f,cotton,5);
        }
    }
    if(game.installed(U::Desk)) {
        m.bevelBox({1.30f,.937f,-1.89f},{.92f,.014f,.55f},.006f,enamel);
        m.bevelBox({1.47f,.979f,-2.214f},{.71f,.087f,.137f},.013f,wood);
        for(int i=0;i<4;++i)
            m.bevelBox({1.24f+i*.136f,1.022f,-2.212f},{.101f,.025f,.092f},.006f,i%2 ? paper : blue);
        m.rod({1.015f,.99f,-2.13f},{1.015f,1.078f,-2.13f},.037f,.039f,brass,16);
        for(int i=0;i<5;++i)
            m.rod({.995f+i*.010f,1.04f,-2.13f},{.989f+i*.012f,1.159f+i*.012f,-2.12f},.0045f,.0038f,i%2 ? maroon : wood);
    }
    if(game.installed(U::Shower)) {
        m.bevelBox({-1.25f,.032f,2.31f},{.82f,.057f,.67f},.023f,ceramic);
        m.bevelBox({-1.25f,.059f,2.365f},{.17f,.012f,.13f},.008f,steel);
        for(int i=0;i<5;++i) m.box({-1.304f+i*.027f,.066f,2.365f},{.012f,.002f,.103f},dark);
        m.rod({-1.53f,.88f,2.63f},{-1.53f,2.235f,2.63f},.019f,.020f,steel);
        m.rod({-1.53f,2.235f,2.63f},{-1.25f,2.225f,2.43f},.023f,.024f,steel);
        m.profile({-1.25f,2.20f,2.43f},{{.016f,.045f},{.043f,.03f},{.083f,0},{.077f,-.012f},{0,-.012f}},steel,0,26);
        m.rod({-1.62f,2.205f,2.60f},{-.87f,2.205f,2.60f},.014f,.014f,steel);
        for(float x:{-1.43f,-1.53f}) {
            m.rod({x,.98f,2.63f},{x,.98f,2.55f},.033f,.029f,brass,10);
            m.rod({x-.06f,.98f,2.54f},{x+.06f,.98f,2.54f},.012f,.012f,enamel,8);
        }
    }
    if(game.installed(U::Phone)) {
        const Vec panel{2.52f,1.261f,-2.395f};
        m.bevelBox(panel,{.25f,.339f,.115f},.023f,enamel);
        m.bevelBox(panel+Vec{.044f,.057f,.061f},{.136f,.156f,.011f},.004f,iron);
        for(int i=0;i<12;++i)
            m.bevelBox(panel+Vec{.004f+(i%3)*.041f,.115f-(i/3)*.038f,.073f},{.026f,.024f,.014f},.005f,i<9 ? linen : brass);
        if(v.routine.motion!=M::Phone) {
            m.bevelBox(panel+Vec{-.081f,.013f,.083f},{.054f,.256f,.055f},.023f,dark);
            for(float y:{-.094f,.119f})
                m.ellipsoid(panel+Vec{-.082f,y,.101f},{.038f,.034f,.031f},dark,0,0,7,12);
        }
        m.bevelBox(panel+Vec{.016f,-.135f,.063f},{.156f,.023f,.016f},.004f,linen);
    }
}

void vinylDeck(Mesh& m,Vec p,float turn) {
    m.bevelBox(p,{.30f,.056f,.233f},.015f,endGrain);
    m.rod(p+Vec{-.033f,.030f,0},p+Vec{-.033f,.039f,0},.095f,.095f,iron,30);
    m.rod(p+Vec{-.033f,.039f,0},p+Vec{-.033f,.043f,0},.027f,.027f,maroon,22);
    m.rod(p+Vec{.091f,.034f,-.066f},p+Vec{.067f-turn*.080f,.065f,.018f},.008f,.005f,steel,8);
    for(int i=0;i<3;++i) m.box(p+Vec{.102f,.041f,.024f+i*.023f},{.023f,.012f,.013f},paper);
}
void chessBoard(Mesh& m,Vec p,float move) {
    m.bevelBox(p,{.258f,.025f,.258f},.008f,wood);
    for(int x=0;x<8;++x) for(int z=0;z<8;++z) m.box(
        p+Vec{-.111f+x*.0316f,.014f,-.111f+z*.0316f},{.031f,.005f,.031f},(x+z)%2 ? iron : linen);
    for(int i=0;i<12;++i) {
        Vec piece=p+Vec{-.11f+(i%6)*.038f,.015f,i<6 ? -.079f : .079f};
        if(i==2) piece+=Vec{.018f*move,.048f*std::sin(pi*move),.104f*move};
        const auto tone=i<6 ? ceramic : steel;
        m.profile(piece,{{.011f,0},{.013f,.004f},{.006f,.022f},{.011f,.031f},{.003f,.038f}},tone,0,10);
    }
}
void pottedPlant(Mesh& m,Vec p,float wind) {
    m.profile(p,{{.077f,0},{.111f,.14f},{.109f,.167f},{.090f,.170f},{.081f,.145f},{0,.14f}},maroon,0,22);
    for(int i=0;i<9;++i) {
        Vec root=p+Vec{0,.14f,0}, spread=yaw({.105f+.012f*(i%3),0,0},i*2.4f);
        Vec tip=root+spread+Vec{.022f*wind,.15f+.039f*(i%4),0};
        m.rod(root,tip,.006f,.002f,quilt,6);
        for(int j=1;j<=3;++j) {
            Vec base=lerp(root,tip,.30f+j*.18f);
            auto leaf=yaw({spread.x*.44f,.025f,spread.z*.44f},j%2 ? 1.35f : -1.66f);
            auto edge=cross(leaf,{0,1,0})*.34f;
            m.quad(base,base+leaf*.48f+edge,base+leaf,base+leaf*.42f-edge,
                Matl{{.064f+.012f*i,.22f+.015f*j,.091f},.67f});
        }
    }
}
void cassette(Mesh& m,Vec p,float turn) {
    m.bevelBox(p,{.308f,.138f,.16f},.018f,iron);
    m.bevelBox(p+Vec{0,.009f,.082f},{.16f,.081f,.009f},.003f,blue);
    for(float x:{-.051f,.051f}) {
        const Vec hub=p+Vec{x,.010f,.091f};
        m.rod(hub,hub+Vec{0,0,.007f},.020f,.020f,steel,14);
        m.rod(hub+Vec{.012f*std::cos(turn),.012f*std::sin(turn),.009f},hub+Vec{0,0,.009f},.003f,.003f,linen,5);
    }
    m.box(p+Vec{.099f,.023f,.085f},{.025f,.021f,.008f},maroon);
}
void catalogueFittings(Mesh& m,const Game& game,const Visual& v,float time) {
    using U=CellUpgrade;
    const Vec desk{1.39f,.975f,-1.77f};
    if(game.installed(U::Hooks)) {
        m.bevelBox({2.88f,1.35f,-2.405f},{.36f,.077f,.038f},.009f,wood);
        for(int i=0;i<4;++i) {
            const Vec p{2.75f+i*.084f,1.33f,-2.38f};
            m.rod(p,p+Vec{0,-.041f,.05f},.010f,.010f,brass,9);
            m.rod(p+Vec{0,-.041f,.05f},p+Vec{0,-.006f,.067f},.009f,.006f,brass,9);
        }
    }
    if(game.installed(U::Stool)) {
        const Vec at{1.35f,.537f,-1.646f+(v.routine.site==Site::Desk ? v.routine.blend*.41f : 0.f)};
        m.bevelBox(at,{.379f,.064f,.331f},.034f,Matl{{.33f,.12f,.085f},.92f,0,0,11});
    }
    if(game.installed(U::Tray)) m.bevelBox({1.57f,.322f,.21f},{.30f,.063f,.31f},.014f,brass);
    if(game.installed(U::Rug)) {
        m.bevelBox({-1.30f,.015f,.24f},{.91f,.023f,1.87f},.009f,Matl{{.25f,.12f,.11f},.96f,0,0,11});
        for(float x:{-1.70f,-.90f}) m.rod({x,.027f,-.65f},{x,.027f,1.13f},.006f,.006f,linen,6);
    }
    if(game.installed(U::Plant)) pottedPlant(m,{-2.32f,1.488f,-2.415f},game.windowOpen() ? std::sin(time*1.7f) : 0);
    if(game.installed(U::Magazines)) {
        const Vec at{2.01f,.34f,-2.21f};
        m.bevelBox(at,{.30f,.51f,.23f},.019f,dark);
        for(int i=0;i<5;++i) m.book(at+Vec{.016f*i,.24f+.011f*i,.023f},{.20f,.021f,.22f},std::array{maroon,blue,quilt,paper,linen}[i],.19f*i);
    }
    if(game.installed(U::Chess) && v.activity!=Action::Chess) chessBoard(m,{1.11f,.301f,.184f},0);
    if(game.installed(U::Records) && v.activity!=Action::Records) vinylDeck(m,{.29f,1.27f,-2.26f},0);
    if(game.installed(U::Tape)) cassette(m,{-2.29f,.969f,-1.72f},v.activity==Action::Tape ? time*8 : 0);
    if(game.installed(U::Coffee)) {
        const Vec p{1.67f,.997f,-2.252f};
        m.profile(p,{{.042f,-.04f},{.062f,-.012f},{.068f,.070f},{.079f,.079f},{.053f,.085f},{.045f,.13f},{0,.155f}},steel,0,21);
        m.rod(p+Vec{.076f,.065f,0},p+Vec{.130f,.029f,0},.012f,.010f,iron);
    }
    if(game.installed(U::Bookshelf)) {
        m.bevelBox({.67f,1.965f,-2.39f},{1.22f,.06f,.35f},.013f,wood);
        for(int i=0;i<13;++i) {
            const Vec p{.112f+i*.086f,2.102f+.013f*(i%4),-2.39f};
            m.bevelBox(p,{.067f,.20f+.021f*(i%4),.215f},.007f,std::array{quilt,blue,wood,maroon}[i%4]);
            m.box(p+Vec{0,-.048f,.109f},{.054f,.027f,.007f},paper);
        }
    }
    if(game.installed(U::Craft)) {
        m.bevelBox(desk+Vec{.25f,-.009f,.12f},{.41f,.017f,.30f},.005f,blue);
        for(int i=0;i<5;++i) m.rod(desk+Vec{.09f+i*.051f,.017f,.22f},desk+Vec{.13f+i*.047f,.023f,.27f},.008f,.006f,wood,6);
    }
    if(game.installed(U::AirFilter)) {
        const Vec p{.31f,.24f,-2.17f};
        m.bevelBox(p,{.34f,.44f,.24f},.045f,ceramic);
        for(int i=0;i<9;++i) m.box(p+Vec{0,-.12f+i*.024f,.123f},{.23f,.007f,.011f},steel);
        m.ellipsoid(p+Vec{.09f,.165f,.125f},{.014f,.011f,.007f},Matl{{.08f,.57f,.47f},.41f,0,.68f});
    }
    if(game.installed(U::Armchair)) {
        const Vec p{-.09f,0,-1.48f};
        const Matl fabric{{.165f,.26f,.20f},.90f,0,0,11};
        m.bevelBox(p+Vec{0,.30f,0},{.72f,.42f,.59f},.064f,fabric);
        m.bevelBox(p+Vec{0,.79f,-.242f},{.72f,.66f,.19f},.058f,fabric);
        for(float x:{-.315f,.315f}) m.bevelBox(p+Vec{x,.58f,-.015f},{.16f,.25f,.63f},.062f,fabric);
        m.bevelBox(p+Vec{0,.51f,.072f},{.49f,.15f,.45f},.045f,quilt);
    }
    if(game.installed(U::Television)) {
        const Vec p{.08f,1.655f,-2.39f};
        const float glow=v.activity==Action::Television ? 1.2f+.25f*std::sin(time*12) : .055f;
        m.bevelBox(p,{.61f,.342f,.16f},.036f,iron);
        m.bevelBox(p+Vec{0,0,.081f},{.541f,.274f,.011f},.006f,Matl{{.15f,.34f,.39f},.16f,.05f,glow});
        if(v.activity==Action::Television) for(int i=0;i<23;++i) {
            auto scan=p+Vec{0,-.126f+i*.011f,.089f};
            m.box(scan,{.51f,.002f,.003f},Matl{{.21f,.36f,.41f},.45f,0,.38f+glow*.18f});
        }
    }
    if(game.installed(U::Soundproof))
        for(int row=0;row<2;++row) for(int i=0;i<6;++i) {
            Vec p{-3.265f,1.58f+row*.241f,-.99f+i*.31f};
            m.bevelBox(p,{.055f,.222f,.288f},.019f,Matl{{.12f,.24f,.25f},.92f,0,0,11});
            for(int j=0;j<4;++j) m.rod(p+Vec{.030f,-.084f+.050f*j,-.117f},p+Vec{.030f,-.084f+.050f*j,.117f},.005f,.005f,steel,5);
        }
}

void openBook(Mesh& m,Vec center,float angle,float open,float turn,Matl cover,Object purpose) {
    const auto p=[&](Vec local){return center+yaw(local,angle);};
    const float scale=purpose==Object::Letter || purpose==Object::Paper ? .85f : 1.f;
    for(float side:{-1.f,1.f}) {
        const float lift=(1-open)*.081f;
        const Vec spineA=p({0,.018f,-.143f*scale}),spineB=p({0,.018f,.147f*scale});
        const Vec outerA=p({side*.162f*scale,lift,-.143f*scale}),outerB=p({side*.162f*scale,lift,.147f*scale});
        m.quad(spineA,outerA,outerB,spineB,cover);
        const float h=.011f;
        m.quad(spineA+Vec{0,h,0},outerA+Vec{0,h,0},outerB+Vec{0,h,0},spineB+Vec{0,h,0},paper);
        for(int line=0;line<7;++line) {
            const float z=(-.095f+.029f*line)*scale;
            const float length=.081f+.026f*(line%3)*scale;
            const Vec start=p({side*.021f,.030f,z}),end=p({side*(.021f+length),.019f+.65f*lift,z});
            m.rod(start,end,.00145f,.0011f,Matl{{.28f,.268f,.211f}},4);
        }
    }
    if(turn>.02f && turn<.98f) {
        const float tilt=pi*(1-turn);
        const Vec direction{-.149f*std::cos(tilt),.149f*std::sin(tilt),0};
        const Vec a=p({0,.035f,-.131f}),b=p({0,.035f,.139f});
        m.surface(9,10,[&](float u,float v) {
            const float curl=.035f*std::sin(pi*u)*std::sin(pi*turn);
            return lerp(a,b,v)+yaw(direction*u+Vec{0,curl,0},angle);
        },linen);
    }
}
bool paperObject(Object object) {
    switch(object) {
        case Object::Book: case Object::Letter: case Object::Photo: case Object::Notebook: case Object::Sketchbook:
        case Object::Puzzle: case Object::Primer: case Object::Paper: case Object::Cards:
        case Object::Signatures: case Object::Proof: case Object::Mail: return true;
        default: return false;
    }
}
void routineObject(Mesh& m,const RoutinePose& pose,float facing) {
    const Vec at=pose.prop;
    const float angle=facing+pose.propAngle;
    const auto p=[&](Vec local){return at+yaw(local,angle);};
    if(paperObject(pose.object)) {
        if(pose.object==Object::Photo) {
            m.box(at,{.19f,.011f,.152f},paper,angle);
            m.box(at+Vec{0,.009f,0},{.15f,.008f,.127f},blue,angle);
            for(float x:{-.041f,.045f}) m.ellipsoid(p({x,.017f,.01f}),{.021f,.005f,.029f},linen,angle,0,5,9);
        } else if(pose.object==Object::Cards) {
            for(int i=0;i<6;++i) {
                auto point=p({-.14f+.13f*(i%3),i==2 ? .042f*pose.turn : 0.f,.03f+.082f*(i/3)});
                m.box(point,{.086f,.009f,.057f},(i<2 || pose.turn>.55f) ? linen : blue,angle);
                m.box(point+Vec{0,.007f,0},{.044f,.004f,.021f},i%2 ? brass : maroon,angle+.14f*i);
            }
        } else if(pose.motion==Motion::Origami) {
            const auto middle=p({0,.017f,0});
            const float fold=pose.turn;
            m.tri(p({-.143f,.033f*fold,-.115f}),middle,p({.026f,.029f,.14f}),paper);
            m.tri(p({.143f,.085f*fold,-.13f}),middle,p({.026f,.024f,.14f}),linen);
            m.tri(p({0,.015f,.015f}),p({.041f,.049f,.12f}),p({.08f,.025f,.17f}),paper);
        } else if(pose.object==Object::Proof || pose.object==Object::Mail || pose.object==Object::Signatures) {
            for(int i=0;i<4;++i) m.box(at+Vec{.008f*i,.007f*i,0},{.20f,.006f,.17f},
                pose.object==Object::Mail && i%2 ? linen : paper,angle+.08f*i);
            m.box(p({.052f,.033f,-.021f}),{.031f,.003f,.024f},pose.object==Object::Proof ? maroon : brass,angle);
        } else {
            const auto cover=pose.object==Object::Primer ? quilt : pose.object==Object::Letter ? paper :
                pose.object==Object::Notebook ? maroon : blue;
            openBook(m,at,angle,pose.open,pose.turn,cover,pose.object);
        }
        if(pose.motion>=Motion::Write && pose.motion<=Motion::List) {
            const auto hand=pose.right;
            m.rod(hand+Vec{0,-.011f,0},hand+Vec{.045f,.034f,.026f},.0043f,.0031f,brass,6);
        }
        return;
    }
    switch(pose.object) {
        case Object::RecordDeck: vinylDeck(m,at,pose.open);break;
        case Object::ChessSet: chessBoard(m,at,pose.turn);break;
        case Object::Pillow: m.ellipsoid(at,{.21f,.061f,.14f},linen,angle,0,9,15);break;
        case Object::Box: case Object::Crate:
            m.bevelBox(at,{.25f,.133f,.21f},.010f,wood);
            m.box(p({0,.032f,.106f}),{.081f,.041f,.008f},paper,angle);
            for(int i=0;i<3;++i) m.box(p({-.076f+i*.068f,.087f,.02f}),{.044f,.060f,.073f},
                i%2 ? blue : linen,angle);
            break;
        case Object::Cloth: case Object::Uniform: case Object::Patch: case Object::Sock:
            m.surface(12,10,[&](float u,float t) {
                const float scale=pose.object==Object::Uniform ? 1.43f : pose.object==Object::Sock ? .73f : 1.f;
                return p({(u-.5f)*.21f*scale,.019f*std::sin(u*18.f+t*4)+.025f*pose.open,-.095f+t*.19f*scale});
            },pose.object==Object::Uniform ? blue : pose.object==Object::Patch ? maroon : linen);
            break;
        case Object::Brush: case Object::Comb: case Object::File: {
            const bool comb=pose.object==Object::Comb;
            m.rod(p({0,0,-.043f}),p({0,0,.067f}),comb ? .013f : .007f,.005f,pose.object==Object::File ? steel : wood,7);
            if(comb || pose.object==Object::Brush) for(int i=0;i<10;++i) {
                const float z=(comb ? -.033f : .025f)+i*(comb ? .010f : .004f);
                m.rod(p({.001f,0,z}),p({.007f,.018f,z}),.0014f,.0012f,comb ? dark : linen,5);
            }
            break;
        }
        case Object::Floss: m.rod(pose.right,pose.left,.0016f,.0016f,linen,5);break;
        case Object::Cup:
            mug(m,at,pose.propAngle,.58f);break;
        case Object::Tin:
            m.profile(at,{{.033f,0},{.037f,.029f},{.036f,.035f},{0,.035f}},steel,0,16);
            m.profile(at+Vec{.057f*pose.open,.030f,0},{{0,0},{.038f,.002f},{.038f,.008f},{0,.008f}},brass,0,16);
            break;
        case Object::FootTub:
            m.profile(at,{{.168f,0},{.204f,.085f},{.205f,.104f},{.181f,.106f},{.166f,.028f},{0,.021f}},blue);
            m.profile(at+Vec{0,.073f,0},{{0,0},{.178f,0}},Matl{{.48f,.63f,.66f},.16f,.24f});
            break;
        case Object::Shoe:
            m.ellipsoid(at,{.064f,.051f,.132f},iron,angle,0,9,16);
            m.ellipsoid(p({0,-.032f,.006f}),{.069f,.021f,.139f},dark,angle,0,7,14);
            m.rod(pose.right,pose.right+Vec{.06f,0,-.04f},.012f,.010f,wood,8);
            break;
        case Object::Broom: {
            const Vec handle=pose.right;
            const Vec toe{pose.prop.x+pose.propAngle*.63f,.061f,pose.prop.z+.22f};
            m.rod(toe,handle+Vec{0,.21f,0},.017f,.014f,wood,10);
            m.box(toe,{.235f,.059f,.087f},endGrain,pose.propAngle);
            for(int i=0;i<15;++i)
                m.rod(toe+Vec{-.101f+i*.014f,0,0},toe+Vec{-.106f+i*.015f,-.045f,.023f},.006f,.004f,brass,5);
            break;
        }
        case Object::Mat:
            m.bevelBox(at+Vec{0,.015f,.055f},{.91f,.028f,1.22f},.011f,quilt);
            for(int i=0;i<7;++i) m.box(at+Vec{0,.030f,-.48f+i*.167f},{.79f,.003f,.008f},Matl{{.33f,.39f,.315f}});
            break;
        case Object::Phone:
            m.box(at,{.046f,.147f,.039f},iron,angle);
            for(float y:{-.075f,.075f})
                m.ellipsoid(at+Vec{0,y,0},{.039f,.036f,.024f},dark,angle,0,6,14);
            break;
        case Object::Harmonica:
            m.box(at,{.139f,.027f,.042f},steel,angle);
            for(int i=0;i<8;++i) m.box(p({-.054f+i*.015f,0,.022f}),{.007f,.012f,.003f},dark,angle);
            break;
        case Object::WateringCan: {
            m.profile(at-Vec{0,.071f,0},{{.070f,0},{.092f,.019f},{.085f,.143f},{.074f,.162f}},blue,-pose.propAngle,20);
            const Vec lip=p({-.179f,.037f+pose.open*.024f,.007f});
            m.rod(p({-.054f,-.035f,0}),lip,.030f,.020f,steel);
            m.rod(p({.040f,.085f,0}),p({.112f,.111f,0}),.016f,.015f,steel,8);
            if(pose.open>.58f) m.rod(lip,lip+Vec{-.022f,-.18f,.018f},.005f,.003f,Matl{{.58f,.72f,.76f},.18f,.35f},8);
            break;
        }
        case Object::Dish:
            m.profile(at,{{.041f,0},{.075f,.014f},{.112f,.061f},{.101f,.065f},{.075f,.039f},{0,.035f}},ceramic);
            m.ellipsoid(at+Vec{0,.042f,0},{.071f,.012f,.069f},brass,0,0,5,12);
            break;
        case Object::Lamp:
            m.rod(at-Vec{0,.051f,0},at+Vec{0,.135f,0},.019f,.014f,brass);
            m.profile(at+Vec{0,.111f,0},{{.080f,0},{.043f,.083f},{0,.093f}},quilt);
            break;
        case Object::Basket:
            m.profile(at,{{.069f,-.061f},{.101f,.057f},{.095f,.058f},{.073f,-.041f},{0,-.044f}},endGrain);
            for(int i=0;i<3;++i) m.box(p({-.052f+.046f*i,.058f,0}),{.05f,.053f,.091f},i%2 ? paper : quilt,angle);
            break;
        default: break;
    }
}
void routineFurnishings(Mesh& m,const Visual& v,bool training) {
    const auto& p=v.routine;
    const auto desk=location(Site::Desk);
    stoolAt(m,desk.feet+Vec{0,0,mix(-.31f,.10f,p.site==Site::Desk ? p.blend : 0.f)},.50f,pi);
    if(p.motion==Motion::None || p.site==Site::None) return;
    const auto station=location(p.site);
    if(p.motion==Motion::WindowSit) stoolAt(m,station.feet+Vec{0,0,.092f},.465f,pi);
    if(p.motion==Motion::Soak) stoolAt(m,station.feet-Vec{0,0,.09f},.472f,0);
    if(p.motion==Motion::Drawer) {
        const Vec drawer{1.46f,.810f,-1.548f+.159f*p.open};
        m.bevelBox(drawer,{.488f,.121f,.238f},.013f,wood);
        m.rod(drawer+Vec{-.076f,0,.129f},drawer+Vec{.076f,0,.129f},.012f,.012f,brass,10);
    }
    if(p.motion==Motion::Phone) {
        const Vec jack{2.49f,1.106f,-2.327f};
        const Vec handset=p.prop-Vec{0,.091f,0};
        Vec prior=jack;
        for(int i=1;i<=22;++i) {
            const float t=i/22.f;
            const float coil=t*17*pi;
            const Vec cord=lerp(jack,handset,t)+Vec{.014f*std::cos(coil),-.18f*std::sin(pi*t),.014f*std::sin(coil)};
            m.rod(prior,cord,.0041f,.0041f,dark,6);
            prior=cord;
        }
    }
    if(p.motion==Motion::Shower) {
        m.surface(20,14,[&](float u,float t) {
            return Vec{-1.62f+u*.73f,2.228f-t*1.87f,2.63f+.035f*std::sin(u*35.f)};
        },Matl{{.29f,.35f,.33f},.94f});
        if(p.flow>.01f) for(int i=0;i<13;++i) {
            const float spread=i*2.399f;
            const float fall=std::fmod((v.activityPhase*90.f)+i*.11f,1.f);
            const Vec stream{-1.25f+std::sin(spread)*.108f*fall,2.223f-fall*1.61f,2.43f+std::cos(spread)*.081f*fall};
            m.rod(stream,stream+Vec{-.008f,-.07f,.013f},.0032f*p.flow,.0018f,Matl{{.54f,.66f,.72f},.16f,.25f},6);
        }
    }
    if(p.object!=Object::Quilt && p.object!=Object::Pillow && !(training && p.object==Object::Mat)) routineObject(m,p,station.heading);
    if(p.motion==Motion::Turn || p.motion==Motion::Sock || p.motion==Motion::FeetUp) {
        const Vec position=lerp(station.anchor,p.prop,p.blend*.85f);
        m.ellipsoid(position,{.210f,.056f,.135f},linen,station.heading,p.turn*.27f,8,16);
    }
    if(p.motion==Motion::Mattress) {
        const float lift=.35f*p.turn;
        const Vec start{-2.55f,.633f,-1.72f};
        const Vec a=start+Vec{1.11f,lift,0}, b=a+Vec{0,0,2.10f};
        m.quad(start,a,b,start+Vec{0,0,2.10f},linen);
    }
}

void character(Mesh& m,const std::vector<PortraitVertex>& portrait,const Uniform& uniform,Visual v,float time,float hush,bool doctor,Stage visit,Aid aid,bool walkingStaff,bool officer=false) {
    Matl cloth=officer ? Matl{{.062f,.095f,.141f}} : doctor ? Matl{{.505f,.558f,.477f}} : shirtMaterial(v.care.underlayer ? 3 : v.outfit);
    const auto tailor=[&](int part,Matl base) {
        if(doctor || officer || v.garments[part]<0 || (part==0 && v.care.underlayer)) return base;
        const auto& c=garments.at(v.garments[part]).colour;
        const auto dirt=smooth(v.garmentSoil[part]/5300.f)*.58f;
        base.color=lerp(Vec{c[0],c[1],c[2]},Vec{.19f,.16f,.116f},dirt);
        return base;
    };
    cloth=tailor(0,cloth);
    const Matl seam=doctor ? Matl{{.298f,.352f,.309f}} : Matl{cloth.color*.55f};
    const Matl pants=tailor(1,doctor ? Matl{{.127f,.219f,.209f}} : Matl{v.outfit==1 ? Vec{.065f,.071f,.071f} : Vec{.085f,.116f,.135f},.93f});
    const Matl soles=tailor(2,Matl{{.051f,.058f,.050f},.90f});
    const Matl skin=doctor ? Matl{rgb(0xa77c62),.65f} : Matl{{.48f,.26f,.17f},.67f};
    const Matl shaded{skin.color*.73f,.73f}, palms{skin.color*1.07f,.72f}, hair=doctor ? Matl{rgb(0x373630)} :
        Matl{rgb(0x514c43),.82f};
    const float sleep=doctor ? 0 : v.restBlend;
    const float sit=doctor ? 0 : v.seatBlend;
    const bool usingFixture=!doctor && v.care.fixture!=Fixture::None;
    const bool usingRoutine=!doctor && v.routine.motion!=Motion::None;
    const auto& routine=v.routine;
    const bool atBed=!doctor && length(v.resident-bedside)<.30f;
    const float facing=doctor ? v.staffFacing : atBed ? angleLerp(v.facing,pi*.5f,saturate(sit*1.16f)) : v.facing;
    const float breath=(1-hush)*(.009f*std::sin(time*(v.weariness>.64f ? 3.43f : 2.11f)));
    const float gait=doctor ? (walkingStaff ? 1.f : 0.f) : v.gait*(1-hush);
    const bool walk=doctor ? walkingStaff : v.pose==Pose::Walking;
    const float stride=doctor ? time*13.5f : v.step;
    const float cue=doctor ? 0.f : v.cueAmount*(.34f+.66f*smooth(.5f+.5f*std::sin(time*2.03f)));
    const float bend=doctor ? (visit==Stage::Assessment || visit==Stage::Treatment ? .125f : .025f) :
        v.bend+v.readBlend*.105f+sit*.08f+hush*.31f*(1-sleep)+cue*.10f;
    const float back=usingFixture ? v.care.seatBack : usingRoutine && routine.site==Site::Desk ? .12f : 0.f;
    const Vec floor=doctor ? v.staff : v.resident+Vec{atBed ? -.56f*sit : 0.f,0,0}
        -yaw({0,0,back*sit},facing)+(usingRoutine ? routine.bodyOffset : Vec{});
    const float restRoll=v.activity==Action::Nap ? .16f : -.055f;
    const auto world=[&](Vec p) {
        const Vec upright=floor+yaw(p,facing);
        const Vec flat{p.x*std::cos(restRoll)-p.z*std::sin(restRoll),
                       p.x*std::sin(restRoll)+p.z*std::cos(restRoll),-p.y};
        return lerp(upright,Vec{-1.99f,.765f,.27f}+flat,sleep);
    };
    const Vec hipLocal{.017f*gait*std::sin(stride),mix(.90f+.019f*gait*std::cos(stride*2),usingFixture ? v.care.seatHeight : .64f,sit)-hush*.13f*(1-sleep)-(usingRoutine ? routine.hipDrop : 0.f),0};
    const Vec hip=world(hipLocal);
    const Vec chestLocal=hipLocal+Vec{0,.351f+breath,bend+breath*sleep};
    const Vec chest=world(chestLocal);
    std::array<std::array<Vec,2>,9> posed;
    posed[0]={hip,world(chestLocal+Vec{0,.104f,0})};
    for(float s:{-1.f,1.f}) {
        const float phase=std::fmod(stride+(s>0 ? pi : 0),2*pi);
        const float swing=saturate(phase/pi);
        const float z=(phase<pi ? mix(-.112f,.112f,smooth(swing)) : mix(.112f,-.112f,(phase-pi)/pi))*gait;
        const float lift=phase<pi ? std::pow(std::max(0.f,std::sin(pi*swing)),1.35f)*.113f*gait : 0;
        const float extraLift=usingRoutine ? std::max(0.f,routine.raiseFoot*s)*.21f : 0.f;
        const float squat=usingRoutine ? routine.hipDrop : 0.f;
        const Vec foot=world({s*.112f,.091f+lift+extraLift,z+.055f+sit*.38f});
        const Vec top=world(hipLocal+Vec{s*.106f,0,0});
        const Vec knee=world({s*.122f,.477f-sit*.11f-squat*.48f+extraLift*.48f,z*.58f+.042f+gait*.061f*std::max(0.f,std::cos(phase))+sit*.29f+squat*.55f});
        const int side=s<0 ? 1 : 5;
        posed[side+2]={top,knee}; posed[side+3]={knee,foot};
        const float ankle=phase<pi ? -.29f*std::sin(2*pi*swing)*gait : 0.f;
        const Vec toe=yaw({0,-.037f,.054f},facing)*(1-sleep);
        m.ellipsoid(foot+toe,{.071f,.050f,.135f},soles,facing,mix(ankle,-pi*.5f,sleep),9,18);
        m.ellipsoid(foot+toe+Vec{0,-.037f*(1-sleep),0},{.073f,.013f,.131f},
            Matl{{.028f,.031f,.028f},.88f,0,0,14},facing,mix(ankle,-pi*.5f,sleep),6,16);

        for(int l=0;l<3;++l) {
            auto lace=foot+yaw({0,.007f,.072f-l*.023f},facing)*(1-sleep);
            m.rod(lace+yaw({-.036f,0,0},facing),lace+yaw({.036f,.002f,.009f},facing),.004f,.003f,seam,6);
        }
        const Vec shoulder=world(chestLocal+Vec{s*.203f,.067f,.001f});
        const float stretch=doctor ? 0.f : v.stretchBlend;
        const Vec relaxed=world({s*.249f,.763f-sit*.08f+hush*.04f,.125f-z*.46f+sit*.12f});
        Vec wrist=lerp(relaxed,world({s*.399f,1.56f,.14f}),stretch);
        if(usingFixture && !walk) {
            wrist=lerp(wrist,s>0 ? v.care.rightHand : v.care.leftHand,s>0 ? v.care.rightWeight : v.care.leftWeight);
        } else if(usingRoutine && !walk) {
            const float mixIn=(s>0 ? routine.rightContact : routine.leftContact)*(1-sleep*.8f);
            wrist=lerp(wrist,s>0 ? routine.right : routine.left,mixIn);
        } else if(!doctor && v.activity==Action::Clothes && !walk) {
            const float phase=v.activityPhase*2*pi;
            wrist=world({s*(.08f-.14f*std::sin(phase)),1.17f+.17f*std::sin(phase),.19f});
        } else if(!doctor && !walk && isJob(v.activity)) {
            float wave=.26f*std::sin(time*1.8f+s)+.74f*std::sin(pi*v.gesture)*s;
            float z=v.activity==Action::Print ? .30f+.08f*wave : .34f;
            wrist=world({s*(.15f+.046f*wave),.98f+(v.activity==Action::Grow ? .095f : .047f)*wave,z});
        } else if(!doctor && v.engaged && !walk) {
            const float age=time*2.5f;
            const float t=smooth(v.activityPhase*13)*smooth((1-v.activityPhase)*13);
            Vec gesture{0,0,0};
            switch(v.activity) {
                case Action::Hands: case Action::Wash: case Action::CoolFace: case Action::RinseCup:
                case Action::Basin: case Action::Shower: gesture={s*.07f+.06f*std::sin(age),1.04f+.045f*std::cos(age),.36f}; break;
                case Action::Comb: case Action::Brush: case Action::Floss:
                    gesture={s*.10f,1.43f+(v.activity==Action::Comb ? .15f : .045f)*std::sin(age),.21f}; break;
                case Action::WipeDesk: case Action::CleanMirror: case Action::ScrubFloor: case Action::Sweep:
                    gesture={s*.17f+.12f*std::sin(age),v.activity==Action::CleanMirror ? 1.35f : .93f,.35f+.075f*std::cos(age)}; break;
                case Action::HandStretch: case Action::WallPush: case Action::ShadowShapes:
                    gesture={s*.225f,1.24f+.13f*std::sin(age+s),.30f}; break;
                case Action::Origami: case Action::Mend: case Action::CopyPoem: case Action::MakeCalendar:
                case Action::StoryDraft: case Action::Draw: case Action::Study: case Action::SortDrawer:
                    gesture={s*.085f+.04f*std::sin(age+s),1.016f,.36f}; break;
                case Action::WarmHands: gesture={s*.061f+.025f*std::sin(age),1.15f,.23f}; break;
                case Action::Photo: case Action::Music: case Action::Fruit:
                    gesture={s*.115f,1.27f+.055f*std::sin(age),.24f}; break;
                default: break;
            }
            if(gesture.y>0) wrist=lerp(wrist,world(gesture),t);
        }
        if(sleep>.01f) {
            const Vec settled=s>0 ? Vec{.055f,1.035f,.148f+breath} : Vec{-.241f,.929f,.033f};
            wrist=lerp(wrist,world(settled),smooth((sleep-.39f)/.61f));
        }
        if(!doctor && v.readBlend>.01f) wrist=lerp(wrist,world({s*.138f,1.148f,.338f}),v.readBlend);
        if(!doctor && !v.engaged && !hush) {
            if(v.cue==Cue::Cold) wrist=lerp(wrist,world({-s*.124f,1.21f,.215f}),cue*.78f);
            if((v.cue==Cue::Hunger || v.cue==Cue::Ill) && s>0)
                wrist=lerp(wrist,world({.065f,1.005f,.164f}),cue*.8f);
            if(v.cue==Cue::Drowsy && s>0) wrist=lerp(wrist,world({.034f,1.443f,.188f}),cue*.77f);
        }
        if(!doctor && v.tuck>.001f && atBed)
            wrist=lerp(wrist,Vec{-1.41f,.78f,-.62f+s*.18f},v.tuck*.73f);
        if(!doctor && s>0 && v.rightGrip>.001f && sleep<.1f) wrist=v.hand;
        if(!doctor && s>0 && visit==Stage::Treatment && (aid==Aid::Food || aid==Aid::Water))
            wrist=lerp(wrist,v.support+yaw({.075f,-.02f,0},facing),v.medicalContact*.89f);
        if(doctor && s<0 && (visit==Stage::Assessment || visit==Stage::Treatment)) {
            const float reach=visit==Stage::Assessment ? .36f : .18f+.75f*v.medicalContact;
            const Vec target=aid==Aid::Bedding ? v.resident+Vec{.14f,.89f,.20f} : v.support;
            wrist=lerp(wrist,target,reach);
        }
        const Vec joint=elbow(shoulder,wrist,yaw({s*.78f,-1,-.46f},facing),.276f,.268f);
        const Vec cuff=lerp(joint,wrist,.76f);
        posed[side]={shoulder,joint}; posed[side+1]={joint,wrist};
        m.rod(lerp(joint,wrist,.45f),wrist,.047f,.027f,skin,14);
        const bool shortSleeve=!doctor && !officer && v.outfit==1;
        auto end=shortSleeve ? lerp(joint,wrist,.52f) : cuff;
        m.rod(lerp(joint,wrist,.42f),end,.052f,shortSleeve ? .049f : .041f,cloth,16);
        m.rod(lerp(end,joint,.08f),end,.044f,.044f,seam,14);
        m.ellipsoid(wrist,{.052f,.038f,.048f},palms,facing,0,6,11);
        m.ellipsoid(wrist+yaw({s*-.035f,.016f,.024f},facing),{.018f,.025f,.017f},skin,facing,0,5,9);
        for(int i=0;i<4;++i) {
            const auto root=wrist+yaw({-.029f+i*.018f,-.014f,.024f},facing);
            const float curl=usingFixture ? (s>0 ? v.care.rightWeight*.75f : v.care.leftWeight*.45f) : std::max({v.gesture,s>0 ? v.rightGrip : 0.f,usingRoutine ? (s>0 ? routine.rightContact : routine.leftContact)*.64f : 0.f});
            const auto jointFinger=root+yaw({0,-.024f,.008f+.014f*curl},facing);
            const auto tip=jointFinger+yaw({0,-.017f+.004f*std::abs(i-1),.006f-.027f*curl},facing);
            m.rod(root,jointFinger,.009f,.0078f,skin,7);m.rod(jointFinger,tip,.0078f,.0058f,skin,7);
        }
        if(doctor && s>0) {
            const Vec bag=wrist+Vec{0,-.159f,0};
            m.box(bag,{.243f,.218f,.152f},Matl{{.124f,.110f,.079f}},facing);
            m.box(bag+Vec{0,.063f,0},{.252f,.035f,.155f},seam,facing);
            m.rod(bag+Vec{0,.109f,0},wrist,.018f,.016f,iron,8);
        }
        if(doctor && s<0 && visit==Stage::Treatment && aid==Aid::Water) {
            m.profile(wrist+Vec{0,.042f,.031f},{{0,-.05f},{.037f,-.05f},{.042f,.044f},{.035f,.044f},{.034f,-.036f},{0,-.036f}},
                ceramic,0,12);
        }
        if(doctor && s<0 && visit==Stage::Treatment && aid==Aid::Food) {
            m.profile(wrist+Vec{0,.044f,.021f},{{.026f,-.043f},{.060f,-.034f},{.097f,.030f},
                {.086f,.033f},{.038f,-.02f},{0,-.02f}},ceramic,0,14);
        }
    }
    dress(m,uniform,posed,facing,sleep,cloth,pants,doctor ? 4 : officer ? 3 : v.outfit);
    if(!doctor && (v.activity==Action::Kitchen || v.activity==Action::Tailor || v.activity==Action::Grow || v.activity==Action::Repair) && !walk) {
        const auto fabric=v.activity==Action::Kitchen ? linen : v.activity==Action::Grow ? quilt : blue;
        m.surface(12,15,[&](float u,float down){
            const float x=(u-.5f)*mix(.22f,.34f,down);
            return world(hipLocal+Vec{x,.364f-down*.46f,.147f+bend*(1-down)+.011f*std::sin(u*29.f+down*2)});
        },fabric);
        for(float side:{-1.f,1.f})
            m.rod(world(hipLocal+Vec{side*.092f,.353f,bend+.145f}),
                  world(hipLocal+Vec{side*.12f,.44f,bend+.071f}),.008f,.009f,fabric,6);
    }
    if(!doctor && !walk && !usingRoutine && v.activityPhase>0.12f && v.activityPhase<.95f) {
        switch(v.activity) {
            case Action::CopyPoem: case Action::Draw: case Action::Study: case Action::MakeCalendar: case Action::StoryDraft: {
                const Vec book=world({-.031f,.97f,.374f});
                m.book(book,{.275f,.028f,.22f},maroon,facing);
                const Vec a=world({.082f,.991f,.36f}),b=world({.132f,1.052f,.30f});
                m.rod(a,b,.006f,.007f,endGrain,7);
                break;
            }
            case Action::Origami: {
                const Vec center=world({0,1.051f,.36f});
                m.tri(center,center+yaw({.13f,.055f,-.06f},facing),center+yaw({.018f,0,.09f},facing),paper);
                m.tri(center,center+yaw({-.15f,.041f,-.06f},facing),center+yaw({.018f,0,.09f},facing),linen);
                break;
            }
            case Action::CoolFace: case Action::WipeDesk: case Action::CleanMirror: {
                const Vec center=world({.09f,1.019f,.38f});
                m.surface(8,6,[&](float u,float w){return center+yaw({(u-.5f)*.17f,.025f*std::sin(u*13.f+w*3.f),(w-.5f)*.13f},facing);},linen);
                break;
            }
            default: break;
        }
    }
    const float headYaw=doctor ? facing : facing+std::clamp(std::remainder(
        std::atan2(v.gaze.x-v.resident.x,v.gaze.z-v.resident.z)-facing,2*pi),-.70f,.70f)*.57f;
    const float focus=usingRoutine && routine.site!=Site::Bed ?
        std::clamp((v.gaze.y-1.47f)*.42f,-.24f,.22f)*routine.blend : 0.f;
    const float nod=doctor ? -bend*.8f : mix(-bend*.59f-v.readBlend*.22f+focus,-pi*.5f,sleep);
    const auto orient=[&](Vec p){return yaw(pitch(p,nod),headYaw);};
    Vec head=world(hipLocal+Vec{0,.60f+breath,bend+.018f});
    if(!doctor && v.rightGrip>.001f && v.engaged && !v.readBlend && !sleep)
        head=lerp(head,v.mouth-orient({0,-.058f,.125f}),smooth(v.rightGrip)*.98f);
    if(usingFixture && v.care.fixture==Fixture::Dining && v.care.mouthFollow>.02f) {
        const Vec desired=v.care.objectTip-orient({0,-.051f,.122f});
        const Vec correction=desired-head;
        const float distance=length(correction);
        if(distance>.0001f) head+=correction*(std::min(distance,.063f)/distance)*smooth(v.care.mouthFollow);
    }
    m.rod(chest,head+orient({0,-.071f,0}),.069f,.065f,skin,11);
    const Vec nape=head+orient({0,-.106f,-.014f});
    const Vec collar=lerp(chest,nape,.77f);
    if(!officer) {
        m.surface(26,4,[&](float u,float t){
            const float a=u*2*pi;
            const float radius=mix(.105f,.084f,t);
            return collar+orient({std::cos(a)*radius,-.045f+.031f*t+.007f*std::sin(a),std::sin(a)*radius});
        },Matl{cloth.color*.83f,.91f});
    }
    for(const auto& vertex:portrait) {
        Vec point=vertex.position;
        if(point.y<-.102f) {
            const float taper=mix(.80f,1.0f,smooth((point.y+.145f)/.043f));
            point.x*=taper; point.z*=taper;
        }
        const float jaw=usingFixture ? v.care.jaw : usingRoutine ? routine.jaw : 0.f;
        if(jaw>.001f && point.y<-.039f && point.z>.049f)
            point.y-=jaw*.015f*smooth((-point.y-.039f)/.042f);
        Vec color=doctor ? vertex.color*.74f : vertex.color;
        m.vertex(head+orient(point),orient(vertex.normal),Matl{color,.72f});
    }
    const float blinkPhase=std::fmod(time+(doctor ? 1.5f : .81f),4.3f);
    const float lid=hush>.22f || (sleep>.65f && !v.awakeRest) ? 1.f : 1-smooth(blinkPhase/.16f);
    const bool blink=lid>.55f;
    for(float side:{-1.f,1.f}) {
        const float glance=std::clamp(std::remainder(std::atan2(v.gaze.x-v.resident.x,v.gaze.z-v.resident.z)-headYaw,2*pi),-.65f,.65f);
        auto eye=head+orient({side*.032f,.020f,.1087f});
        m.ellipsoid(eye,{.0122f,.0121f*(1-.58f*lid),.0121f},blink ? skin : Matl{{.48f,.42f,.34f},.32f},headYaw,nod,7,13);
        if(!blink) {
            auto pupil=eye+orient({.0044f*glance,.003f*focus,.0111f});
            m.ellipsoid(pupil,{.0059f,.0059f,.0023f},hair,headYaw,nod,6,11);
            m.ellipsoid(pupil+orient({0,0,.0018f}),{.0029f,.0032f,.0012f},dark,headYaw,nod,5,9);
        }
    }
    if(officer) {
        m.ellipsoid(head+orient({0,.100f,-.01f}),{.104f,.063f,.118f},iron,headYaw,nod);
        m.ellipsoid(head+orient({0,.083f,.066f}),{.102f,.010f,.095f},dark,headYaw,nod);
        m.box(world(chestLocal+Vec{-.088f,.013f,.130f}),{.043f,.047f,.011f},brass,facing);
    }
    if(!doctor && v.held!=Held::None && v.held!=Held::Cup && !v.soupVisible) {
            const auto p=world({0,1.132f,.335f});
            if(v.held==Held::Letter) {
                m.box(p,{.266f,.011f,.202f},paper,facing);
                for(int i=0;i<4;++i) m.box(p+yaw({0,.006f,.063f-i*.032f},facing),{.145f,.002f,.005f},shaded,facing);
            } else if(v.held==Held::Bowl) {
                m.profile(p,{{.045f,-.073f},{.088f,-.059f},{.153f,.046f},{.142f,.051f},{.049f,-.05f},{0,-.05f}},ceramic,0,20);
                m.profile(p,{{0,-.015f},{.114f,-.015f}},Matl{{.426f,.264f,.103f},.72f},0,20);
            } else m.book(p,{.273f,.043f,.205f},v.held==Held::Diary ? maroon : blue,facing);
    }
}

void workshop(Mesh& m,int room) {
    const Matl wallPaint[]={Matl{{.29f,.32f,.26f}},Matl{{.32f,.43f,.43f}},Matl{{.28f,.42f,.35f}},Matl{{.29f,.25f,.23f}},Matl{{.34f,.35f,.34f}}};
    Matl paint=wallPaint[room]; paint.texture=0;
    m.box({0,-.10f,0},{10,.20f,9},Matl{{.26f,.235f,.205f},.85f,0,0,1});
    if(room==2 || room==4) {
        m.box({0,2.2f,-3.2f},{12,5,.1f},Matl{room==2 ? Vec{.42f,.65f,.65f} : Vec{.21f,.32f,.43f},1,0,1.0f,4});
        for(int i=0;i<11;++i) {
            const float x=-5+i;
            if(room==2) {
                m.box({x,1.65f,-2.9f},{.05f,3.3f,.07f},steel);
                m.rod({x,3.3f,-2.9f},{x,3.85f,-.2f},.025f,.025f,steel);
            } else {
                m.box({x,1.2f,-2.86f},{.985f,2.4f,.3f},paint);
                m.box({x,2.4f,-2.86f},{1.01f,.1f,.4f},trim);
            }
        }
        if(room==2) for(float y:{.1f,1.25f,2.4f,3.25f}) m.box({0,y,-2.86f},{10,.045f,.055f},steel);
        if(room==4) {
            for(int i=0;i<3;++i) {
                float x=-2.3f+2.4f*i;
                m.rod({x,.01f,-1.93f},{x,2.9f,-1.93f},.038f,.028f,iron);
                m.ellipsoid({x,2.85f,-1.89f},{.15f,.09f,.09f},Matl{{.97f,.68f,.33f},.4f,0,2});
            }
            return;
        }
    } else {
        m.box({0,1.65f,-2.7f},{9,3.3f,.15f},paint);
        m.box({0,.48f,-2.60f},{9,.96f,.035f},trim);
        for(int i=-3;i<=3;++i) {
            float x=i*1.25f;
            m.box({x,2.75f,-2.57f},{1.13f,.82f,.06f},Matl{{.39f,.55f,.58f},1,0,0,15});
            frameBox(m,{x,2.75f,-2.50f},1.13f,.82f,iron);
            m.box({x,2.75f,-2.50f},{.034f,.82f,.037f},iron);
        }
    }
    auto bench=[&](float x,float z,float width,float height,float depth,Matl surface) {
        m.bevelBox({x,height,z},{width,.085f,depth},.017f,surface);
        for(float side:{-1.f,1.f}) for(float end:{-1.f,1.f})
            m.box({x+side*(width*.5f-.08f),height*.5f,z+end*(depth*.5f-.09f)},{.075f,height,.075f},steel);
    };
    bench(.1f,.68f,2.2f,.85f,.67f,room==1 ? ceramic : wood);
    if(room==0) {
        for(int e:{-1,1}) {
            float x=e*1.52f;
            for(int k=0;k<3;++k) {
                float y=.55f+k*.50f;
                bench(x,-1.75f,2.3f,y,.48f,endGrain);
                for(int i=0;i<13;++i) {
                    float height=.22f+.10f*(.5f+.5f*std::sin(i*8.3f+k));
                    m.box({x-.92f+i*.149f,y+.045f+height*.5f,-1.73f},{.126f,height,.26f},
                        std::array{blue,maroon,quilt,endGrain}[(i+k)%4]);
                    m.box({x-.92f+i*.149f,y+.10f,-1.59f},{.09f,.021f,.008f},brass);
                }
            }
        }
        for(int i=0;i<5;++i) m.book({-.63f,.914f+i*.032f,.68f},{.31f,.032f,.23f},i%2 ? blue : maroon,i*.044f);
        m.box({0,.90f,.52f},{.38f,.013f,.26f},paper);
        for(float x:{.46f,.84f}) m.rod({x,.9f,.68f},{x,1.32f,.68f},.024f,.024f,iron);
        m.box({.65f,1.29f,.68f},{.48f,.067f,.17f},iron);
        m.box({.65f,.97f,.68f},{.47f,.076f,.30f},endGrain);
        m.rod({.65f,.97f,.68f},{.65f,1.39f,.68f},.028f,.028f,brass);
        m.rod({.51f,1.40f,.68f},{.80f,1.40f,.68f},.019f,.019f,wood);
    } else if(room==1) {
        for(int j=0;j<3;++j) {
            float x=-1.68f+j*1.53f;
            m.bevelBox({x,.65f,-1.72f},{1.24f,1.30f,.79f},.048f,ceramic);
            m.ellipsoid({x,.63f,-1.31f},{.46f,.46f,.08f},steel);
            m.ellipsoid({x,.63f,-1.25f},{.36f,.36f,.06f},dark);
            m.ellipsoid({x-.04f,.58f,-1.21f},{.27f,.21f,.043f},blue);
            m.rod({x-.34f,1.12f,-1.30f},{x+.08f,1.12f,-1.30f},.023f,.023f,iron);
        }
        for(int j=0;j<3;++j) for(int i=0;i<4-j;++i)
            m.box({-.65f+j*.61f,.928f+i*.054f,.70f},{.41f,.056f,.33f},std::array{linen,blue,quilt}[j],.02f*i);
    } else if(room==2) {
        auto herb=[&](float x,float y,float z,float h,int seed) {
            m.profile({x,y,z},{{.057f,0},{.088f,.13f},{.093f,.14f},{.093f,.155f},{.078f,.155f},{.075f,.13f},{0,.13f}},maroon);
            m.rod({x,y+.13f,z},{x,y+.14f+h,z},.007f,.004f,quilt,6);
            for(int i=0;i<9;++i) {
                auto d=yaw({.085f,0,0},i*2.40f+seed);
                Vec a{x,y+.15f+i*h/10,z}, tip=a+d+Vec{0,.042f,0},w{-d.z*.35f,.01f,d.x*.35f};
                auto mid=(a+tip)*.5f; m.quad(a,mid+w,tip,mid-w,Matl{{.085f+.012f*i,.23f+.018f*i,.096f}});
            }
        };
        for(int k=0;k<2;++k) {
            bench(0,-1.8f+k*.46f,5.0f,.78f+k*.26f,.39f,wood);
            for(int i=0;i<12;++i) herb(-2.18f+i*.40f,.824f+k*.26f,-1.8f+k*.46f,.18f+(i%3)*.06f,i+k);
        }
        for(int i=0;i<4;++i) herb(-.72f+i*.35f,.893f,.67f,.20f,i);
        m.profile({.74f,.895f,.70f},{{.095f,0},{.11f,.03f},{.10f,.22f},{.083f,.23f}},blue);
        m.rod({.68f,.99f,.70f},{.51f,1.13f,.70f},.038f,.023f,steel);
    } else {
        for(int i=0;i<7;++i) {
            float x=-2.6f+.82f*i;
            m.box({x,1.7f,-2.55f},{.63f,.86f,.025f},paper);
            m.box({x,1.76f,-2.52f},{.46f,.46f,.014f},i%2 ? maroon : blue);
            m.ellipsoid({x+.08f,1.81f,-2.50f},{.145f,.145f,.012f},i%2 ? paper : brass);
            for(int j=0;j<3;++j) m.box({x,1.42f-.027f*j,-2.51f},{.43f-j*.07f,.009f,.013f},iron);
        }
        m.box({.28f,.94f,.65f},{.83f,.085f,.48f},iron);
        for(float x:{-.1f,.64f}) m.box({x,1.07f,.67f},{.055f,.26f,.30f},steel);
        for(float z:{.57f,.76f}) m.rod({-.07f,1.12f,z},{.61f,1.12f,z},.075f,.075f,dark,24);
        m.rod({.64f,1.14f,.66f},{.82f,1.32f,.67f},.02f,.02f,brass);
        for(int i=0;i<3;++i) m.profile({-.68f+i*.17f,.895f,.72f},{{.063f,0},{.066f,.11f},{0,.115f}},std::array{maroon,blue,brass}[i]);
        m.box({-.10f,.996f,.75f},{.36f,.014f,.32f},paper);
    }
}

void hall(Mesh& m) {
    m.box({0,-.10f,-.3f},{7,.20f,8},Matl{{.24f,.235f,.20f},.88f,0,0,1});
    m.box({0,1.6f,-2.2f},{7.5f,3.2f,.14f},plaster);
    m.box({0,.54f,-2.12f},{7.5f,1.08f,.022f},wallGreen);
    m.box({0,1.08f,-2.10f},{7.5f,.04f,.035f},trim);
    for(int i=-2;i<=2;++i) {
        const float x=i*1.48f;
        m.box({x,1.10f,-2.088f},{.85f,2.20f,.11f},steel);
        frameBox(m,{x,1.10f,-1.997f},.87f,2.20f,iron);
        m.box({x,1.64f,-1.98f},{.39f,.32f,.033f},dark);
        for(int bar=-2;bar<=2;++bar)
            m.rod({x+bar*.075f,1.49f,-1.95f},{x+bar*.075f,1.80f,-1.95f},.013f,.013f,steel);
        m.box({x,2.63f,-1.99f},{.335f,.10f,.10f},Matl{{.84f,.68f,.40f},.6f,0,2.2f});
    }
    for(float z:{-1.0f,.5f,2.f}) m.box({0,.006f,z},{7,.006f,.013f},dark);
}
void newStation(Mesh& m,int room) {
    const auto color=std::array{ceramic,quilt,blue,wood,steel,wallGreen}[room-4];
    m.box({0,-.10f,-.3f},{9,.20f,8},Matl{{.28f,.265f,.22f},.88f,0,0,1});
    m.box({0,1.65f,-2.63f},{9,3.3f,.16f},plaster);
    m.box({0,.61f,-2.54f},{9,1.22f,.018f},Matl{color.color*.62f,.74f,0,0,0});
    m.box({0,1.23f,-2.52f},{9,.045f,.06f},trim);
    for(int i=-2;i<=2;++i) {
        float x=i*1.14f;
        m.box({x,2.64f,-2.51f},{1.0f,.67f,.06f},Matl{{.42f,.56f,.61f},1,0,0,15});
        frameBox(m,{x,2.64f,-2.47f},1,.67f,steel);
    }
    for(float x:{-1.04f,1.04f}) for(float z:{.43f,.94f})
        m.rod({x,0,z},{x,.85f,z},.04f,.041f,iron);
    m.bevelBox({0,.84f,.69f},{2.24f,.082f,.65f},.015f,room==4 ? steel : wood);
    for(int row=0;row<3;++row) {
        const float y=.52f+.40f*row;
        m.box({0,y,-1.89f},{5.2f,.048f,.51f},room==4 ? steel : wood);
        for(float x:{-2.55f,-.84f,.84f,2.55f}) m.box({x,.75f,-1.91f},{.048f,1.53f,.42f},iron);
        for(int column=-5;column<=5;++column) {
            const float x=column*.44f;
            const auto accent=std::array{color,linen,steel,maroon}[(column+row+8)%4];
            if(room==4) {
                m.profile({x,y+.031f,-1.86f},{{.094f,0},{.115f,.035f},{.136f,.125f},{.125f,.13f},{.10f,.05f},{0,.04f}},ceramic,0,16);
                if(column%3==0) m.profile({x,y+.13f,-1.87f},{{.11f,0},{.114f,.16f},{.089f,.17f}},steel);
            } else if(room==5) {
                m.rod({x-.16f,y+.135f,-1.86f},{x+.17f,y+.135f,-1.86f},.099f,.099f,accent,16);
                m.rod({x+.17f,y+.135f,-1.86f},{x+.178f,y+.135f,-1.86f},.035f,.035f,wood,12);
            } else if(room==6) {
                for(int i=0;i<5;++i) m.box({x,y+.039f+i*.025f,-1.85f},{.27f,.023f,.27f},paper,.016f*i);
                m.box({x-.17f,y+.12f,-1.85f},{.018f,.19f,.37f},blue);
            } else if(room==7) {
                m.box({x,y+.142f,-1.86f},{.35f,.238f,.35f},accent);
                m.box({x,y+.173f,-1.68f},{.17f,.072f,.005f},paper);
                m.box({x,y+.087f,-1.675f},{.08f,.029f,.012f},iron);
            } else if(room==8) {
                m.rod({x,y+.03f,-1.88f},{x,y+.23f,-1.88f},.031f,.021f,brass);
                m.profile({x,y+.225f,-1.88f},{{.105f,0},{.053f,.115f},{0,.12f}},accent,0,13);
            } else {
                m.profile({x,y+.031f,-1.86f},{{.084f,0},{.10f,.22f},{.11f,.24f},{.095f,.243f},{.087f,.10f},{0,.07f}},accent,0,14);
            }
        }
    }
    for(float x:{-.64f,0.f,.64f}) {
        Vec at{x,.896f,.74f};
        if(room==4) {
            m.profile(at,{{.09f,0},{.125f,.018f},{.166f,.09f},{.157f,.10f},{.14f,.06f},{0,.018f}},ceramic);
        } else if(room==5) {
            m.surface(12,8,[&](float u,float v){
                return at+Vec{(u-.5f)*.38f,.022f+.024f*std::sin(u*18.f+v*5.f),v*.35f-.19f};
            },x<0 ? linen : x==0 ? blue : quilt);
        } else if(room==6 || room==7) {
            m.box(at+Vec{0,.078f,0},{.39f,.15f,.37f},room==6 ? blue : endGrain);
            m.box(at+Vec{0,.098f,.192f},{.16f,.05f,.009f},paper);
            m.box(at+Vec{0,.16f,0},{.34f,.015f,.32f},room==6 ? paper : wood);
        } else {
            m.profile(at,{{.117f,0},{.16f,.20f},{.17f,.22f},{.152f,.223f},{.135f,.18f},{.11f,.03f},{0,.03f}},x<0 ? blue : x==0 ? quilt : maroon);
        }
    }
}

void canteenScene(Mesh& m) {
    const Matl brick{{.31f,.148f,.095f},.72f,0,0,12};
    const Matl enamel{{.07f,.21f,.20f},.41f,.28f,0,13};
    const Matl stone{{.36f,.38f,.32f},.45f,.04f,0,12};
    m.box({0,-.11f,.15f},{8.8f,.22f,6.f},stone);
    for(int x=-7;x<=7;++x) for(int z=-4;z<=5;++z) {
        const float tint=.91f+.07f*std::cos(x*2.36f+z*4.10f);
        m.bevelBox({x*.62f,.004f,z*.58f},{.609f,.016f,.568f},.003f,Matl{stone.color*tint,.81f,0,0,1});
    }
    m.box({0,1.7f,-2.69f},{8.8f,3.4f,.18f},plaster);
    m.box({-4.42f,1.7f,.12f},{.17f,3.4f,5.75f},wallGreen);
    for(int j=0;j<7;++j) for(int i=-13;i<14;++i)
        m.bevelBox({i*.316f+(j%2*.158f),.574f+j*.21f,-2.578f},{.306f,.20f,.044f},.013f,
            Matl{brick.color*(.92f+.14f*std::sin(i*4.02f+j*5.1f)),.72f,0,0,12});
    for(float x:{-2.75f,-.90f,.95f,2.80f}) {
        m.bevelBox({x,2.67f,-2.56f},{1.65f,.61f,.065f},.021f,Matl{{.15f,.32f,.39f},.42f,.25f,0,15});
        frameBox(m,{x,2.67f,-2.49f},1.64f,.61f,steel);
    }
    m.bevelBox({.18f,.50f,.38f},{4.48f,.99f,.95f},.037f,enamel);
    m.bevelBox({.18f,1.027f,.38f},{4.64f,.114f,1.11f},.026f,stone);
    for(float x:{-1.42f,-.33f,.77f,1.87f}) {
        m.bevelBox({x,.514f,.871f},{.98f,.71f,.030f},.015f,steel);
        m.bevelBox({x,.514f,.893f},{.79f,.53f,.018f},.015f,Matl{{.10f,.20f,.19f},.64f,.20f});
    }
    for(float x:{-2.94f,.06f,3.02f}) for(int shelf=0;shelf<3;++shelf) {
        const float y=.60f+shelf*.54f;
        m.bevelBox({x,y,-1.91f},{2.30f,.072f,.55f},.012f,endGrain);
        for(int i=0;i<6;++i) {
            const Vec at{x-1.f+i*.39f,y+.10f,-1.86f};
            const auto material=std::array{linen,maroon,blue,quilt}[(i+shelf)%4];
            if((i+shelf)%3==0) m.profile(at-Vec{0,.055f,0},{{.065f,0},{.076f,.02f},{.076f,.19f},{.062f,.21f},{0,.21f}},material,0,21);
            else {
                m.bevelBox(at,{.25f,.17f,.29f},.017f,material);
                m.box(at+Vec{0,.018f,.151f},{.16f,.056f,.005f},paper);
            }
        }
    }
    for(float x:{-1.65f,-.77f,.08f,.91f}) {
        m.bevelBox({x,1.11f,.39f},{.62f,.068f,.55f},.015f,iron);
        for(int piece=0;piece<4;++piece) m.bevelBox({x-.20f+piece*.127f,1.174f,.40f},{.095f,.074f,.18f},.009f,
            std::array{blue,paper,quilt,maroon}[piece]);
    }
    m.bevelBox({1.83f,1.19f,.39f},{.49f,.21f,.38f},.028f,iron);
    m.bevelBox({1.83f,1.34f,.30f},{.36f,.13f,.13f},.020f,steel);
    m.box({1.83f,1.356f,.377f},{.26f,.062f,.010f},Matl{{.11f,.39f,.32f},.45f,0,.77f});
}
void holdingScene(Mesh& m) {
    const Matl paint{{.19f,.23f,.22f},.92f,0,0,12};
    m.box({-.14f,-.10f,-.02f},{6.27f,.20f,5.35f},Matl{{.216f,.23f,.22f},.95f,0,0,1});
    m.box({0,1.55f,-2.53f},{6.25f,3.10f,.16f},plaster);
    m.box({-3.23f,1.55f,-.06f},{.17f,3.1f,5.1f},plaster);
    m.box({0,.62f,-2.439f},{6.25f,1.24f,.025f},paint);
    m.box({-3.138f,.62f,-.06f},{.025f,1.24f,4.8f},paint);
    for(float x:{-2.9f,-1.6f,-.30f,1.f,2.30f}) m.rod({x,0,-2.41f},{x,3.03f,-2.41f},.012f,.012f,iron,6);
    frameBox(m,{1.51f,1.27f,-2.378f},1.25f,2.53f,steel);
    m.bevelBox({1.51f,1.27f,-2.407f},{1.18f,2.43f,.090f},.022f,steel);
    m.bevelBox({1.51f,1.73f,-2.348f},{.51f,.22f,.062f},.025f,iron);
    for(int i=-2;i<=2;++i) m.rod({1.51f+i*.08f,1.65f,-2.31f},{1.51f+i*.08f,1.82f,-2.31f},.010f,.010f,steel);
    m.bevelBox({-1.99f,.405f,-.66f},{1.18f,.40f,2.18f},.034f,steel);
    m.bevelBox({-1.99f,.557f,-.66f},{1.12f,.13f,2.11f},.042f,linen);
    m.ellipsoid({-1.99f,.642f,-1.43f},{.36f,.085f,.24f},linen,0,.10f,10,22);
    m.bevelBox({1.34f,.881f,.16f},{.79f,.074f,.64f},.023f,steel);
    for(float x:{.99f,1.68f}) for(float z:{-.109f,.429f}) m.rod({x,0,z},{x,.86f,z},.026f,.026f,iron);
    m.bevelBox({.65f,.735f,-2.41f},{.66f,.055f,.24f},.011f,steel);
    builtInFixtures(m);
}
void premiumStation(Mesh& m,int number) {
    const auto accent=std::array{wood,quilt,blue,steel,maroon,brass}[number];
    m.box({0,-.11f,0},{8.6f,.22f,5.6f},Matl{{.27f,.254f,.22f},.85f,0,0,1});
    m.box({0,1.69f,-2.45f},{8.6f,3.38f,.16f},plaster);
    m.box({0,.51f,-2.35f},{8.6f,1.02f,.042f},Matl{accent.color*.82f,.71f,0,0,13});
    for(float x:{-2.68f,-.88f,.92f,2.72f}) {
        m.bevelBox({x,2.64f,-2.34f},{1.49f,.65f,.06f},.014f,Matl{{.37f,.55f,.58f},.69f,0,0,15});
        frameBox(m,{x,2.64f,-2.291f},1.50f,.65f,steel);
        m.rod({x,2.31f,-2.265f},{x,2.97f,-2.265f},.015f,.015f,iron,8);
    }
    m.bevelBox({0,.863f,.64f},{2.42f,.116f,.76f},.026f,number==1 ? steel : wood);
    for(float x:{-1.08f,1.08f}) for(float z:{.35f,.92f})
        m.bevelBox({x,.418f,z},{.083f,.843f,.088f},.011f,iron);
    m.bevelBox({0,.775f,.89f},{2.21f,.132f,.057f},.011f,accent);
    for(int shelf=0;shelf<3;++shelf) {
        const float y=.42f+shelf*.51f;
        m.bevelBox({0,y,-1.79f},{5.8f,.075f,.46f},.016f,endGrain);
        for(float x:{-2.87f,0.f,2.87f}) m.rod({x,.09f,-1.82f},{x,1.67f,-1.82f},.022f,.022f,steel);
        for(int i=0;i<11;++i) {
            const Vec at{-2.58f+i*.516f,y+.04f,-1.78f};
            const auto color=std::array{accent,linen,blue,steel,maroon}[(i+shelf)%5];
            switch(number) {
                case 0: m.book(at+Vec{0,.056f,0},{.38f,.038f,.27f},color,.18f*(i%3));
                        m.book(at+Vec{0,.088f,0},{.38f,.026f,.27f},paper);break;
                case 1: m.profile(at,{{.042f,0},{.056f,.028f},{.061f,.18f},{.049f,.20f},{0,.20f}},color,0,16);break;
                case 2: m.bevelBox(at+Vec{0,.090f,0},{.39f,.18f,.28f},.017f,color);
                        m.box(at+Vec{0,.093f,.148f},{.24f,.034f,.008f},paper);break;
                case 3: m.bevelBox(at+Vec{0,.101f,0},{.36f,.19f,.26f},.020f,iron);
                        m.ellipsoid(at+Vec{0,.115f,.140f},{.092f,.066f,.021f},color,0,0,8,14);break;
                case 4: m.ellipsoid(at+Vec{0,.088f,0},{.19f,.083f,.15f},color,0,0,10,18);break;
                default: m.bevelBox(at+Vec{0,.12f,0},{.34f,.20f,.27f},.019f,wood);
                         m.bevelBox(at+Vec{0,.14f,.143f},{.19f,.045f,.014f},.007f,paper);break;
            }
        }
    }
    for(int i=0;i<4;++i) {
        const Vec at{-.98f+i*.65f,.945f,.883f};
        m.bevelBox(at,{.27f,.065f,.20f},.015f,accent);
        if(number==1) m.rod(at,at+Vec{0,.17f,0},.016f,.011f,ceramic,16);
        else m.box(at+Vec{0,.037f,0},{.16f,.006f,.09f},paper);
    }
}

constexpr Matl hallTile{{.36f,.414f,.393f},.69f,.02f,0,12};
constexpr Matl hallSteel{{.19f,.235f,.226f},.34f,.46f,0,13};
void floorRun(Mesh& m,int wide,int deep,float z0,Matl tile) {
    m.box({0,-.12f,z0+deep*.31f},{float(wide)*.62f,.24f,float(deep)*.62f},dark);
    for(int i=0;i<wide;++i) for(int j=0;j<deep;++j) {
        const float shade=.91f+.095f*std::sin(i*4.68f+j*2.0f);
        auto finish=tile;finish.color=tile.color*shade;
        m.bevelBox({(float(i)-(wide-1)*.5f)*.62f,.003f,z0+.32f+j*.62f},
            {.610f,.018f,.608f},.005f,finish);
    }
}
Vec diningTable(int index) {return {-3.6f+(index%3)*3.6f,0,index<3 ? -.40f : 2.23f};}
void lunchTable(Mesh& m,Vec center) {
    m.bevelBox(center+Vec{0,.747f,0},{1.73f,.067f,.72f},.025f,wood);
    for(float side:{-1.f,1.f}) {
        m.bevelBox(center+Vec{0,.412f,side*.59f},{1.58f,.045f,.255f},.013f,wood);
        for(float x:{-.685f,.685f}) {
            m.rod(center+Vec{x,.013f,side*.61f},center+Vec{x,.409f,side*.61f},.031f,.028f,hallSteel,8);
            m.rod(center+Vec{x,.017f,side*.29f},center+Vec{x,.720f,side*.29f},.032f,.030f,hallSteel,8);
        }
    }
}
void diningHall(Mesh& m) {
    floorRun(m,23,18,-5.42f,Matl{{.39f,.353f,.274f},.83f,0,0,1});
    m.box({0,2.18f,-5.26f},{14.3f,4.32f,.21f},plaster);
    m.box({-7.09f,2.18f,-.60f},{.19f,4.32f,9.3f},wallGreen);
    m.box({0,.51f,-5.139f},{14.20f,1.02f,.075f},hallTile);
    for(float x:{-5.25f,-2.75f,-.25f,2.25f,4.75f}) {
        m.bevelBox({x,2.91f,-5.123f},{2.17f,1.29f,.092f},.013f,Matl{{.31f,.46f,.55f},.61f,0,0,15});
        frameBox(m,{x,2.91f,-5.068f},2.17f,1.29f,hallSteel);
        for(float d:{-.37f,.37f}) m.rod({x+d,2.25f,-5.003f},{x+d,3.56f,-5.003f},.021f,.021f,hallSteel);
        m.rod({x-1.08f,2.91f,-5.01f},{x+1.08f,2.91f,-5.01f},.020f,.020f,hallSteel,7);
    }
    for(float x:{-3.6f,0.f,3.6f}) {
        for(float z:{-.40f,2.23f}) lunchTable(m,{x,0,z});
        m.rod({x,4.20f,-.71f},{x,3.34f,-.71f},.020f,.018f,iron);
        m.bevelBox({x,3.36f,-.71f},{1.48f,.124f,.24f},.027f,hallSteel);
        m.box({x,3.286f,-.71f},{1.30f,.031f,.176f},Matl{{.68f,.70f,.56f},.43f,0,1.65f});
    }
    m.bevelBox({0,.57f,-3.63f},{9.77f,1.14f,1.05f},.047f,hallSteel);
    m.bevelBox({0,1.172f,-3.63f},{9.95f,.12f,1.20f},.025f,ceramic);
    for(int i=0;i<11;++i) {
        const float x=-4.27f+.85f*i;
        m.bevelBox({x,1.245f,-3.51f},{.71f,.056f,.47f},.023f,steel);

        m.box({x,.970f,-3.075f},{.32f,.087f,.016f},paper);
        m.rod({x,.377f,-3.08f},{x,.892f,-3.08f},.014f,.014f,iron);
    }
    for(float x:{-4.78f,-1.72f,1.72f,4.78f}) {
        for(float z:{-2.85f,-1.59f}) m.rod({x,0,z},{x,.77f,z},.024f,.024f,hallSteel,10);
        m.rod({x,.75f,-2.85f},{x,.75f,-1.59f},.023f,.023f,hallSteel,10);
    }
}
void commonCourt(Mesh& m) {
    floorRun(m,25,18,-5.47f,Matl{{.27f,.322f,.307f},.80f,0,0,1});
    m.box({0,1.48f,-5.41f},{15.7f,2.97f,.14f},plaster);
    m.box({-7.82f,1.48f,-.80f},{.14f,2.97f,9.2f},plaster);
    m.box({0,3.61f,-6.05f},{17.f,3.0f,.025f},Matl{{.37f,.48f,.56f},1,0,1.0f,4});
    m.box({0,.012f,.25f},{10.9f,.012f,6.54f},Matl{{.202f,.322f,.276f},.84f,0,0,1});
    for(float x:{-5.35f,5.35f}) m.box({x,.022f,.25f},{.055f,.005f,6.40f},linen);
    for(float z:{-2.94f,3.44f}) m.box({0,.022f,z},{10.73f,.005f,.055f},linen);
    m.box({0,.022f,.25f},{.043f,.005f,6.36f},linen);
    for(int i=0;i<40;++i) {
        const float a=2*pi*i/40,b=2*pi*(i+1)/40;
        m.rod({std::sin(a)*1.02f,.027f,.25f+std::cos(a)*1.02f},
              {std::sin(b)*1.02f,.027f,.25f+std::cos(b)*1.02f},.017f,.017f,linen,4);
    }
    for(float x:{-4.43f,4.43f}) {
        m.rod({x,.01f,-2.80f},{x,2.62f,-2.80f},.041f,.035f,iron,12);
        m.bevelBox({x,2.40f,-2.66f},{.93f,.65f,.061f},.021f,plaster);
        m.rod({x,2.19f,-2.63f},{x,2.19f,-2.40f},.025f,.021f,maroon);
        for(int j=0;j<18;++j) {
            const float a=2*pi*j/18,b=2*pi*(j+1)/18;
            m.rod({x+.20f*std::sin(a),2.19f,-2.24f+.20f*std::cos(a)},
                  {x+.20f*std::sin(b),2.19f,-2.24f+.20f*std::cos(b)},.013f,.013f,maroon,6);
        }
    }
    for(float x:{-3.57f,0.f,3.57f}) {
        m.bevelBox({x,.496f,-4.56f},{2.02f,.074f,.44f},.021f,wood);
        for(float side:{-1.f,1.f}) m.rod({x+.79f*side,.012f,-4.56f},{x+.79f*side,.46f,-4.56f},.041f,.033f,hallSteel);
        m.bevelBox({x,.745f,-4.91f},{2.02f,.13f,.073f},.018f,wood);
    }
    for(int i=0;i<13;++i) {
        const float x=-7.2f+i*1.20f;
        m.rod({x,1.99f,-5.29f},{x,3.20f,-5.29f},.024f,.024f,iron,7);
    }
    for(int i=0;i<=48;++i) {
        const float x=-7.25f+i*.30f;
        m.rod({x,2.24f,-5.27f},{x+.15f,3.13f,-5.27f},.0028f,.0028f,hallSteel,4);
        m.rod({x+.15f,2.24f,-5.27f},{x,3.13f,-5.27f},.0028f,.0028f,hallSteel,4);
    }
}
void wingShowers(Mesh& m) {
    floorRun(m,13,10,-3.2f,ceramic);
    m.box({0,1.75f,-3.31f},{7.3f,3.48f,.19f},wallGreen);
    m.box({-3.54f,1.75f,-.59f},{.18f,3.48f,5.47f},hallTile);
    for(int bay=0;bay<4;++bay) {
        const float x=-2.77f+bay*1.64f;
        m.box({x,1.14f,-2.55f},{.11f,2.25f,1.45f},hallTile);
        m.rod({x+.77f,.43f,-3.13f},{x+.77f,2.52f,-3.13f},.022f,.021f,steel,12);
        m.rod({x+.77f,2.51f,-3.12f},{x+.77f,2.47f,-2.57f},.022f,.016f,steel,12);
        m.profile({x+.77f,2.42f,-2.55f},{{.10f,0},{.071f,.032f},{.026f,.052f}},steel,0,16);
        m.rod({x,.032f,-1.86f},{x+1.56f,.032f,-1.86f},.009f,.009f,iron,8);
        for(int j=0;j<8;++j) m.rod({x+.10f+j*.18f,.04f,-1.96f},{x+.10f+j*.18f,.04f,-1.78f},.006f,.006f,iron);
        m.rod({x+1.60f,0,-1.83f},{x+1.60f,2.52f,-1.83f},.019f,.019f,steel);
        m.rod({x,2.46f,-1.83f},{x+1.60f,2.46f,-1.83f},.014f,.014f,steel);
        m.surface(16,10,[&](float u,float v) {return Vec{x+.03f+u*.64f,2.44f-v*1.86f,-1.82f+.023f*std::sin(u*34.f)};},
            Matl{{.32f,.45f,.43f},.83f});
    }
    for(float x:{-1.8f,1.8f}) {
        m.box({x,2.88f,-3.17f},{1.95f,.69f,.048f},Matl{{.22f,.32f,.41f},.65f,0,0,15});
        frameBox(m,{x,2.88f,-3.11f},1.95f,.69f,steel);
        for(int j=0;j<4;++j) m.rod({x-.58f+j*.39f,2.55f,-3.07f},{x-.58f+j*.39f,3.20f,-3.07f},.012f,.012f,steel);
    }
    m.bevelBox({.91f,.448f,.17f},{2.37f,.063f,.47f},.022f,wood);
    m.box({.21f,.23f,.17f},{.074f,.46f,.42f},hallSteel);
    m.box({1.62f,.23f,.17f},{.074f,.46f,.42f},hallSteel);
}
void infirmaryScene(Mesh& m) {
    const Matl green{{.30f,.47f,.43f},.71f,0,0,2};
    const Matl tile{{.42f,.48f,.48f},.54f,0,0,11};
    floorRun(m,14,11,-3.28f,tile);
    m.box({0,1.78f,-3.28f},{7.97f,3.56f,.16f},plaster);
    m.box({0,.63f,-3.17f},{7.92f,1.24f,.06f},green);
    m.box({-3.94f,1.78f,-.21f},{.16f,3.56f,6.1f},plaster);
    m.box({-3.84f,.62f,-.21f},{.05f,1.24f,6.05f},green);
    m.box({0,1.28f,-3.11f},{7.93f,.046f,.054f},hallSteel);
    m.box({-2.09f,2.48f,-3.14f},{2.18f,1.02f,.047f},Matl{{.34f,.49f,.57f},.34f,0,.52f,15});
    frameBox(m,{-2.09f,2.48f,-3.08f},2.18f,1.02f,hallSteel);
    for(float x:{-2.65f,-2.13f,-1.61f})
        m.rod({x,1.98f,-3.03f},{x,2.99f,-3.03f},.013f,.013f,steel);
    m.bevelBox({-1.48f,.70f,-.96f},{2.45f,.12f,.92f},.036f,hallSteel);
    m.bevelBox({-1.48f,.81f,-.96f},{2.36f,.21f,.89f},.074f,green);
    m.bevelBox({-2.26f,.948f,-.97f},{.58f,.11f,.65f},.045f,linen);
    for(float x:{-2.49f,-.47f}) for(float z:{-1.29f,-.62f}) {
        m.rod({x,.11f,z},{x,.69f,z},.035f,.035f,hallSteel);
        m.ellipsoid({x,.098f,z},{.08f,.08f,.047f},iron);
    }
    m.rod({.35f,2.75f,-2.38f},{.35f,2.75f,.44f},.023f,.023f,steel);
    m.rod({.35f,2.74f,-2.38f},{.35f,3.44f,-2.38f},.019f,.019f,steel);
    for(float x:{.99f,2.08f}) {
        m.bevelBox({x,1.04f,-2.78f},{.97f,1.99f,.53f},.028f,hallSteel);
        for(float y:{.76f,1.08f,1.40f,1.72f}) {
            m.bevelBox({x,y,-2.493f},{.86f,.278f,.035f},.014f,green);
            m.rod({x-.095f,y,-2.447f},{x+.095f,y,-2.447f},.015f,.015f,steel);
        }
    }
    m.bevelBox({1.73f,.932f,.27f},{.89f,.055f,.58f},.021f,hallSteel);
    m.bevelBox({1.73f,.32f,.27f},{.83f,.044f,.52f},.019f,hallSteel);
    for(float x:{1.35f,2.11f}) for(float z:{.025f,.515f})
        m.rod({x,.091f,z},{x,.916f,z},.021f,.021f,steel);
    m.book({1.82f,.976f,.25f},{.29f,.025f,.21f},paper,.17f);
    m.bevelBox({-.84f,3.20f,-.94f},{1.65f,.11f,.46f},.034f,hallSteel);
    m.box({-.84f,3.122f,-.94f},{1.48f,.032f,.36f},Matl{{.85f,.89f,.83f},.46f,0,2.2f});
}
void transferBay(Mesh& m) {
    floorRun(m,18,15,-4.42f,Matl{{.30f,.33f,.32f},.92f,0,0,1});
    m.box({0,1.47f,-4.22f},{11.4f,2.94f,.18f},plaster);
    m.box({-5.49f,1.47f,-.83f},{.19f,2.94f,7.1f},hallTile);
    m.box({0,3.30f,-4.57f},{13.0f,2.02f,.02f},Matl{{.32f,.43f,.48f},1,0,0,15});
    for(int i=0;i<3;++i) {
        const float x=-3.25f+i*2.27f;
        const auto material=std::array{quilt,blue,iron}[i];
        m.bevelBox({x,.505f,-2.21f},{1.31f,.87f,.93f},.067f,material);
        m.bevelBox({x,.982f,-2.14f},{1.38f,.077f,1.04f},.022f,hallSteel);
        m.box({x,.697f,-1.729f},{.43f,.18f,.02f},paper);
        for(float side:{-1.f,1.f}) {
            m.ellipsoid({x+side*.50f,.14f,-1.93f},{.07f,.13f,.13f},iron,0,0,7,12);
            m.box({x+side*.80f,.018f,-1.03f},{.031f,.011f,1.15f},linen);
        }
    }
    for(int i=0;i<11;++i) m.rod({-5.2f+i*.96f,2.82f,-4.11f},{-5.2f+i*.96f,3.66f,-4.11f},.025f,.023f,hallSteel);
}
void quietCorner(Mesh& m) {
    floorRun(m,12,12,-3.34f,Matl{{.29f,.31f,.28f},.87f,0,0,1});
    const Matl masonry{{.33f,.36f,.35f},.90f,0,0,9};
    const Matl glaze{{.22f,.30f,.26f},.72f,.04f,0,11};
    m.box({0,1.68f,-3.17f},{6.26f,3.37f,.23f},plaster);
    m.box({-3.075f,1.68f,-.66f},{.22f,3.37f,4.96f},masonry);
    m.box({2.21f,.98f,-1.73f},{.24f,1.96f,2.98f},glaze);
    m.bevelBox({2.21f,1.99f,-1.72f},{.36f,.11f,3.14f},.02f,iron);
    m.box({-.77f,.43f,-3.02f},{4.50f,.87f,.078f},hallTile);
    m.box({-2.95f,.43f,-.66f},{.067f,.87f,4.86f},hallTile);
    m.bevelBox({1.17f,2.43f,-2.99f},{1.14f,.55f,.10f},.019f,blue);
    frameBox(m,{1.17f,2.43f,-2.92f},1.14f,.55f,hallSteel);
    for(int i=0;i<7;++i) {
        const float x=.73f+i*.147f;
        m.rod({x,2.16f,-2.92f},{x,2.70f,-2.92f},.014f,.014f,iron,8);
    }
    m.bevelBox({-.81f,.46f,-2.17f},{1.83f,.093f,.48f},.020f,wood);
    for(float x:{-1.49f,-.14f})
        m.rod({x,.015f,-2.15f},{x,.41f,-2.15f},.038f,.028f,hallSteel,10);
    for(int i=0;i<8;++i) {
        const float x=-2.62f+i*.117f;
        m.bevelBox({x,.369f,-2.98f},{.104f,.56f,.138f},.013f,steel);
    }
    m.rod({-2.63f,.125f,-2.90f},{-2.74f,.125f,-2.37f},.034f,.035f,iron,10);
    m.bevelBox({-.97f,2.88f,-.91f},{1.19f,.11f,.28f},.023f,iron);
    m.box({-.97f,2.799f,-.91f},{1.01f,.030f,.16f},Matl{{.88f,.736f,.50f},.57f,0,1.4f});
    m.rod({-.97f,2.94f,-.91f},{-.97f,3.27f,-.91f},.021f,.019f,iron);
    m.bevelBox({-2.77f,.107f,-.34f},{.21f,.038f,1.45f},.012f,iron);
    for(int i=0;i<12;++i) {
        const float z=-1.00f+.118f*i;
        m.rod({-2.845f,.132f,z},{-2.686f,.132f,z},.008f,.007f,steel,5);
    }
}
void foodModel(Mesh& m,int id,Vec p,float fraction) {
    const auto& f=foods[id];
    if(id>=20) {
        m.profile(p,{{.073f,0},{.097f,.012f},{.093f,.019f},{0,.014f}},ceramic,0,16);
        const float level=std::max(.16f,fraction);
        Vec at=p+Vec{0,.023f,0};
        if(id==23 || id==26 || id==30) {
            auto skin=id==30 ? quilt : maroon;
            m.ellipsoid(at+Vec{0,.039f,0},{.046f,.044f*level,.046f},skin);
            if(id==30) m.ellipsoid(at+Vec{0,.072f,0},{.027f,.03f*level,.028f},skin);
            m.rod(at+Vec{0,.07f,0},at+Vec{.008f,.10f,0},.004f,.003f,wood);
        } else if(id==22 || id==27) {
            m.ellipsoid(at+Vec{0,.018f,0},{.065f,.015f+(id==27 ? .03f : 0.f),.052f*level},wood);
            for(int n=0;n<4;++n) m.ellipsoid(at+Vec{-.031f+n*.018f,.034f,.014f*std::sin(float(n))}, {.006f,.004f,.006f},endGrain);
        } else if(id==28) {
            m.box(at,{.115f,.014f,.063f},wood);m.box(at+Vec{.01f,.016f,0},{.082f,.015f,.05f},brass);
        } else if(id==20 || id==24 || id==31) {
            m.profile(at,{{.036f,0},{.046f,.056f},{.041f,.059f},{0,.046f}},id==31 ? blue : ceramic);
            m.ellipsoid(at+Vec{0,.053f*level,0},{.038f,.007f,.039f},id==24 ? brass : linen);
        } else for(int n=0;n<3;++n) {
            float a=n*2.1f;
            m.ellipsoid(at+Vec{.035f*std::cos(a),.013f,.03f*std::sin(a)},{.035f,.021f*level,.023f},
                id==21 ? maroon : Matl{{.79f,.34f,.07f}},a,.14f,6,11);
        }
        return;
    }
    if(f.kind==FoodKind::Soup) {
        m.profile(p,{{.071f,0},{.08f,.013f},{.12f,.061f},{.112f,.076f},{.099f,.062f},{0,.026f}},ceramic,0,20);
        m.profile(p+Vec{0,.030f+.028f*fraction,0},{{0,0},{.102f,0}},
            std::array{maroon,wood,quilt,brass}[id%4],0,20);
        return;
    }
    if(f.kind==FoodKind::Meal) m.profile(p,{{.129f,0},{.142f,.011f},{.177f,.035f},{.164f,.039f},{.139f,.020f},{0,.013f}},ceramic,0,22);
    const std::array colors{linen,brass,paper,maroon,quilt,maroon,quilt,linen,maroon,ceramic,steel,endGrain,brass};
    for(int i=0;i<3;++i) {
        const int flavour=f.flavours[i];
        if(flavour<0) continue;
        const Vec center=p+Vec{.085f*std::sin(i*2.1f),.037f,.071f*std::cos(i*2.1f)};
        for(int j=0;j<3+int(fraction*4);++j) {
            const float a=j*2.395f;
            auto pt=center+Vec{.035f*std::cos(a),.003f*(j%3),.030f*std::sin(a)};
            if(flavour==1 || flavour==3 || flavour==10) m.box(pt,{.06f,.032f,.040f},colors[flavour],a);
            else m.ellipsoid(pt,{.035f,.024f,.029f},colors[flavour],a,.1f,5,8);
        }
    }
}
void workSample(Mesh& m,Action job,Vec p,int unit,int dish) {
    switch(job) {
        case Action::Bind: case Action::Print: case Action::Archive:
            m.book(p,{.22f,.025f,.158f},job==Action::Archive ? maroon : job==Action::Bind ? blue : paper,.04f*unit);break;
        case Action::Sort: case Action::Tailor: case Action::Upholstery:
            m.bevelBox(p+Vec{0,.022f,0},{.23f,.048f,.17f},.015f,job==Action::Sort ? linen : job==Action::Tailor ? blue : quilt);
            m.box(p+Vec{0,.047f,0},{.022f,.003f,.165f},linen);break;
        case Action::Kitchen: case Action::Canteen: foodModel(m,dish,p,.68f);break;
        case Action::Grow: case Action::Lab:
            m.profile(p,{{.036f,0},{.048f,.085f},{.044f,.09f},{0,.09f}},job==Action::Lab ? ceramic : maroon);
            for(int i=0;i<3;++i) m.ellipsoid(p+Vec{.014f*i,.10f+.02f*i,0},{.028f,.015f,.017f},quilt,i*.8f);
            break;
        case Action::Dispatch: case Action::Stockroom:
            m.bevelBox(p,{.19f,.076f,.13f},.008f,endGrain);
            m.box(p+Vec{0,.04f,0},{.049f,.004f,.113f},paper);break;
        case Action::Electronics: case Action::Quality: case Action::Repair:
            m.bevelBox(p,{.155f,.020f,.11f},.005f,job==Action::Repair ? steel : quilt);
            for(int n=0;n<3;++n) m.box(p+Vec{-.045f+.043f*n,.023f,0},{.023f,.025f,.04f},iron);
            break;
        case Action::YardWork: case Action::WasteCollection:
            m.ellipsoid(p+Vec{0,.053f,0},{.091f,.076f,.079f},job==Action::WasteCollection ? iron : quilt);
            m.rod(p+Vec{0,.11f,0},p+Vec{.014f,.15f,0},.012f,.009f,endGrain,7);break;
        default: break;
    }
}
void exposedModel(Mesh& m,Loot loot,Vec p) {
    if(!loot) return;
    if(loot.type==LootType::Food) {foodModel(m,loot.item,p,1);return;}
    if(loot.type==LootType::Property && loot.item==6) {
        m.box(p,{.159f,.013f,.035f},wood,.15f);
        for(int i=0;i<11;++i) m.box(p+Vec{-.071f+i*.013f,.003f,.031f},{.005f,.006f,.037f},iron);
        return;
    }
    if(loot.type==LootType::Trade && (loot.item==7 || loot.item==8 || loot.item==3)) {
        m.bevelBox(p,{.15f,.023f,.098f},.010f,loot.item==7 ? quilt : steel);
        for(int i=0;i<7;++i) m.box(p+Vec{-.063f+i*.021f,.014f,.039f},{.012f,.006f,.013f},brass);
        m.box(p+Vec{0,.019f,0},{.065f,.007f,.025f},paper);
        return;
    }
    auto material=std::array{maroon,blue,steel,quilt,wood,paper}[loot.item%6];
    m.book(p,{.204f,.036f,.138f},material,.13f);
    m.box(p+Vec{0,.023f,-.010f},{.087f,.006f,.031f},paper,.13f);
}
void residentModel(Mesh& m,const std::vector<PortraitVertex>& portrait,Vec foot,float angle,int id,float time,float sitting,float engaged,bool officer=false,float walkCycle=0.f,const GiftStock* gifts=nullptr) {
    Matl coat=officer ? Matl{{.095f,.14f,.21f},.82f} : std::array{blue,quilt,Matl{{.32f,.151f,.069f}},Matl{{.19f,.235f,.232f}}}[id%4];
    const Matl skin=std::array{Matl{{.45f,.25f,.16f}},Matl{{.26f,.152f,.099f}},Matl{{.57f,.342f,.22f}},
        Matl{{.39f,.20f,.129f}},Matl{{.49f,.30f,.20f}}}[id%5];
    Matl trousers{{.079f,.097f,.098f},.94f},shoes=iron;
    if(gifts && !officer) for(int i=0;i<garmentCount;++i) if(gifts->clothes[i].state==GarmentState::InLocker) {
        auto& cloth=garments[i];auto& c=cloth.colour;
        auto& material=cloth.kind==GarmentKind::Top ? coat : cloth.kind==GarmentKind::Trousers ? trousers : shoes;
        material=Matl{{c[0],c[1],c[2]},.9f};
    }
    const float motion=std::sin(time*1.7f+id*2.1f);
    const float stride=sitting<.5f ? walkCycle*.16f : 0.f;
    const float stature=.92f+.045f*(id%5);
    const auto p=[&](Vec at){at.y*=stature; return foot+yaw(at,angle);};
    const float hip=mix(.87f,.48f,sitting)+.013f*std::abs(walkCycle)+.004f*motion, waist=.034f*motion, bend=.079f*sitting;
    m.ellipsoid(p({0,hip+.36f,bend}),{.18f+.009f*(id%3),.118f,.106f},coat,angle,-.10f*sitting,8,16);
    m.ellipsoid(p({0,hip+.025f,bend*.35f}),{.141f,.057f,.109f},trousers,angle,0,7,16);
    m.ellipsoid(p({waist*.31f,hip+.518f,bend}),{.048f,.072f,.050f},skin,angle,0,6,12);
    m.ellipsoid(p({0,hip+.22f,bend}),{.183f,.287f,.113f},coat,angle,-.11f*sitting,9,18);
    m.rod(p({0,hip,.02f}),p({0,hip+.57f,bend}),.13f,.049f,coat,10);
    const Vec head=p({waist*.48f,hip+.619f,bend});
    const float look=angle+.061f*motion, nod=.038f*std::sin(time*1.08f+id);
    const auto orient=[&](Vec v){return yaw(pitch(v,nod),look);};
    for(const auto& vertex:portrait) {
        Vec local=vertex.position;
        local.x*=.83f+.031f*(id%5);local.y*=.85f+.023f*(id%3);local.z*=.82f;
        const float tone=.62f+.077f*(id%6);
        m.vertex(head+orient(local),orient(vertex.normal),Matl{vertex.color*tone,.74f});
    }
    const bool blink=std::fmod(time+id*.27f,4.9f)<.13f;
    for(float side:{-1.f,1.f}) {
        const Vec eye=head+orient({side*.029f,.017f,.091f});
        m.ellipsoid(eye,{.010f,blink ? .002f : .0085f,.008f},blink ? skin : linen,look,nod,5,9);
        if(!blink) m.ellipsoid(eye+orient({.001f*motion,0,.006f}),{.0048f,.005f,.0032f},iron,look,nod,5,9);
    }
    if(id%5==1 && !officer) {
        for(float side:{-1.f,1.f}) m.ellipsoid(p({side*.037f,hip+.635f,bend+.088f}),{.023f,.014f,.004f},Matl{{.16f,.20f,.20f},.39f},angle,0,5,12);
        m.rod(p({-.018f,hip+.639f,bend+.088f}),p({.018f,hip+.639f,bend+.088f}),.003f,.003f,steel,5);
    }
    if(id%4==2) m.ellipsoid(p({0,hip+.571f,bend+.041f}),{.061f,.032f,.051f},Matl{{.16f,.106f,.086f}},angle,-.17f,6,12);
    if(officer) {
        m.box(p({.118f,hip+.056f,bend+.044f}),{.055f,.089f,.037f},iron,angle);
        m.ellipsoid(p({0,hip+.73f,bend}),{.093f,.028f,.086f},iron,angle,0,6,13);
        m.box(p({0,hip+.708f,bend+.085f}),{.174f,.015f,.087f},iron,angle);
        m.box(p({-.096f,hip+.31f,bend+.112f}),{.041f,.050f,.009f},brass,angle);
    }
    for(float side:{-1.f,1.f}) {
        const Vec shoe=p({side*.10f,.056f+std::max(0.f,side*stride*.58f),.42f*sitting+side*stride});
        const Vec knee=p({side*.12f,mix(.48f,.47f,sitting),.31f*sitting+side*stride*.58f});
        m.rod(p({side*.082f,hip,.007f}),knee,.074f,.053f,trousers,8);
        m.rod(knee,shoe,.052f,.032f,trousers,8);
        m.ellipsoid(shoe+Vec{0,-.024f,0},{.063f,.031f,.105f},shoes,angle,0,5,9);
        const Vec shoulder=p({side*.167f,hip+.393f,bend});
        const Vec elbow=p({side*.204f,hip+.18f,.11f*sitting-side*stride*.51f});
        const Vec wrist=p({side*.172f,hip+.07f+.18f*sitting+.13f*std::abs(motion)*engaged,
            .088f+.222f*sitting+.10f*engaged-side*stride*.97f});
        m.rod(shoulder,elbow,.055f,.044f,coat,8);
        m.rod(elbow,wrist,.044f,.032f,coat,8);
        m.ellipsoid(wrist,{.036f,.035f,.042f},skin,angle,0,5,8);
        if(sitting>.5f && side>0) m.rod(wrist,wrist+yaw({0,.021f,.08f},angle),.0045f,.0036f,steel,5);
    }
    m.rod(p({-.106f,hip+.45f,bend+.05f}),p({0,hip+.38f,bend+.102f}),.012f,.010f,coat,6);
    m.rod(p({.106f,hip+.45f,bend+.05f}),p({0,hip+.38f,bend+.102f}),.012f,.010f,coat,6);
    if(id%3==0) {
        m.box(p({.089f,hip+.315f,bend+.107f}),{.067f,.025f,.004f},paper,angle);
    }
}

Vec alongPath(Vec origin,const std::vector<Vec>& points,float progress) {
    float total=0;
    Vec last=origin;
    for(auto p:points) {total+=length(p-last);last=p;}
    float distance=total*saturate(progress);
    last=origin;
    for(auto p:points) {
        const float part=length(p-last);
        if(distance<=part) return walkStep(last,p,distance);
        distance-=part; last=p;
    }
    return last;
}
}

Scene::Scene(const std::filesystem::path& assets) {
    static_assert(sizeof(PortraitVertex)==36);
    std::ifstream file(assets/"portrait.mesh",std::ios::binary|std::ios::ate);
    const auto bytes=file.tellg();
    if(bytes<=0 || bytes>10*1024*1024 || bytes%108!=0) throw std::runtime_error("Invalid portrait.mesh.");
    portrait_.resize(static_cast<std::size_t>(bytes)/sizeof(PortraitVertex));
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(portrait_.data()),bytes)) throw std::runtime_error("Incomplete portrait mesh.");
    // Cluster nearby head vertices once so a crowded hall can use the portrait's facial anatomy.
    struct Cluster {Vec point{},normal{},color{};int count{};};
    std::unordered_map<int,Cluster> clusters;
    const auto key=[](Vec point) {
        const auto lane=[](float v){return int(std::floor((v+.4f)/.013f));};
        return lane(point.x)+128*(lane(point.y)+128*lane(point.z));
    };
    for(const auto& v:portrait_) {
        auto& c=clusters[key(v.position)];c.point+=v.position;c.normal+=v.normal;c.color+=v.color;++c.count;
    }
    for(size_t i=0;i<portrait_.size();i+=3) {
        std::array<int,3> triangle{key(portrait_[i].position),key(portrait_[i+1].position),key(portrait_[i+2].position)};
        if(triangle[0]==triangle[1] || triangle[1]==triangle[2] || triangle[0]==triangle[2]) continue;
        for(int k:triangle) {
            const auto& c=clusters.at(k);
            crowdPortrait_.push_back({c.point/c.count,unit(c.normal),c.color/c.count});
        }
    }
    static_assert(sizeof(UniformVertex)==44);
    std::ifstream model(assets/"uniform.mesh",std::ios::binary);
    std::uint32_t vertices{},indices{};
    auto read=[&](void* dest,std::size_t bytes) {
        if(!model.read(static_cast<char*>(dest),bytes)) throw std::runtime_error("Incomplete uniform mesh.");
    };
    read(&vertices,4);read(&indices,4);
    if(!vertices || vertices>150000 || !indices || indices>600000 || indices%3) throw std::runtime_error("Invalid uniform geometry.");
    read(uniform_.bones.data(),sizeof(uniform_.bones));
    uniform_.vertices.resize(vertices); uniform_.indices.resize(indices);
    read(uniform_.vertices.data(),vertices*sizeof(UniformVertex));read(uniform_.indices.data(),indices*4);
    for(auto& v:uniform_.vertices) if(v.first>=9 || v.second>=9) throw std::runtime_error("Invalid uniform binding.");
    for(auto i:uniform_.indices) if(i>=vertices) throw std::runtime_error("Invalid uniform index.");
    for(int i=0;i<int(rooms_.size());++i) {
        Mesh room{rooms_[i]};
        if(i<4) workshop(room,i);
        else if(i<int(jobs.size())) newStation(room,i);
        else if(i==facilityJobs) transferBay(room);
        else premiumStation(room,i-int(jobs.size()));
    }
    Mesh outside{yard_}; workshop(outside,4);
    Mesh passage{corridor_}; hall(passage);
    Mesh shop{canteen_}; canteenScene(shop);
    Mesh dining{dining_}; diningHall(dining);
    Mesh common{common_}; commonCourt(common);
    Mesh gym{gym_};
    floorRun(gym,16,12,-3.9f,Matl{{.31f,.32f,.29f},.87f});
    gym.box({0,1.65f,-3.85f},{10.5f,3.3f,.16f},plaster);
    gym.box({-5.16f,1.65f,-.40f},{.15f,3.3f,7.1f},wallGreen);
    for(int row=0;row<3;++row) {
        float x=-3.65f+row*2.24f;
        gym.bevelBox({x,.023f,-.26f},{1.67f,.046f,2.58f},.018f,quilt);
        gym.bevelBox({x,1.75f,-3.73f},{1.86f,1.14f,.06f},.019f,hallSteel);
        gym.box({x,1.75f,-3.68f},{1.76f,1.03f,.02f},Matl{{.44f,.54f,.57f},.26f,.54f});
        gym.bevelBox({x,.65f,-2.32f},{1.61f,.09f,.41f},.024f,wood);
        for(float dx:{-.67f,.67f}) gym.rod({x+dx,.01f,-2.31f},{x+dx,.66f,-2.31f},.031f,.031f,steel);
        for(int j=0;j<3;++j) {
            float cx=x-.52f+j*.51f;
            gym.rod({cx-.17f,.79f,-2.31f},{cx+.17f,.79f,-2.31f},.025f,.025f,steel);
            for(float dx:{-.13f,.13f}) gym.rod({cx+dx-.04f,.79f,-2.31f},{cx+dx+.04f,.79f,-2.31f},.085f,.085f,iron,12);
        }
    }
    Mesh corner{corner_}; quietCorner(corner);
    Mesh showers{showers_}; wingShowers(showers);
    Mesh clinic{infirmary_}; infirmaryScene(clinic);
    Mesh booth{holding_}; holdingScene(booth);

    auto furnish=[&](std::vector<Vertex>& room,bool care) {
        Mesh m{room};
        const float mid=(windowL+windowR)*.5f;
        m.box({mid,2.185f,-2.725f},{2.124f,1.39f,.027f},Matl{{.45f,.56f,.63f},1,0,1.1f,3});
        skyVertices_=static_cast<std::uint32_t>(m.vertices.size());
        decorate(m,care);
        if(care) builtInFixtures(m);
        else {
            const Vec pan{-2.45f,.02f,1.78f};
            m.profile(pan,{{.16f,0},{.15f,.16f},{.23f,.29f},{.265f,.37f},{.265f,.40f},{.21f,.405f},{.185f,.34f},{.10f,.20f},{0,.19f}},ceramic);
            m.box(pan+Vec{-.16f,.52f,-.14f},{.20f,.38f,.34f},ceramic);
            m.box(pan+Vec{-.16f,.72f,-.14f},{.22f,.03f,.36f},linen);
        }
    };
    furnish(furnishings_,false);
    furnish(careFurnishings_,true);
    routineFurnishings_=careFurnishings_;
    Mesh extended{routineFurnishings_}; progressionFixtures(extended);
    renovatedFurnishings_=careFurnishings_;
    Mesh updated{renovatedFurnishings_}; renovatedCell(updated);
}
void Camera::reset() { azimuth=.25f; elevation=.16f; zoom=1; close=false; manual=false; }
void Camera::orbit(float x,float y) {
    azimuth=std::clamp(azimuth-x*.007f,-.21f,1.33f);
    elevation=std::clamp(elevation+y*.006f,.13f,1.02f);
    manual=true;
}

void Scene::updateFittings(const Game& game,float seconds,bool reduced) const {
    auto& room=roomMotion_;
    const bool reset=room.time<0 || seconds<room.time || game.seed()!=room.seed || game.phase()==Phase::Ready;
    const float dt=std::clamp(seconds-room.time,0.f,.10f);
    constexpr std::array response{6.f,9.f,9.f,4.1f,5.4f,2.9f,3.6f,8.f};
    for(int i=0;i<int(response.size());++i) {
        const float target=(i<3 || game.expanded()) && game.switchOn(i) ? 1.f : 0.f;
        auto& amount=room.level[i];
        amount=reset || reduced ? target : mix(amount,target,1-std::exp(-dt*response[i]));
    }
    if(reset || reduced) room.fanAngle=.51f;
    else room.fanAngle=std::fmod(room.fanAngle+dt*21.f*room.level[5],2*pi);
    room.time=seconds;room.seed=game.seed();
}

void Scene::compose(Frame& frame,const Game& game,const Camera& camera,float alpha,float story,float endingTime) const {
    const auto backgroundPrisoner=[&](Mesh& mesh,Vec at,float facing,int id,float time,float seat,float gesture,bool officer=false,float gait=0.f) {
        residentModel(mesh,crowdPortrait_,at,facing,id,time,seat,gesture,officer,gait,game.personalGifts(id));
    };
    updateFittings(game,story,camera.reducedMotion);
    const auto& setting=roomMotion_.level;
    const auto& shift=game.shift();
    const bool store=game.shopping();
    const bool stockFloor=game.operations() && shift.job==Action::Stockroom && game.atWork() && (game.facilityOpen(PublicPlace::Shop) || game.shopCleaning());
    const bool dining=game.publicPlace()==PublicPlace::Dining;
    const bool common=game.publicPlace()==PublicPlace::Common;
    const bool gym=game.publicPlace()==PublicPlace::Gym;
    const bool shared=dining || common || gym;
    const bool corner=game.inCorner();
    const bool showers=game.publicPlace()==PublicPlace::Showers;
    const bool clinic=game.publicPlace()==PublicPlace::Infirmary;
    const auto& atlas=game.prisonMap();
    const PrisonRoom* mapped=atlas.room>=0 ? &atlas.rooms[atlas.room] : nullptr;
    const bool annex=mapped && !store && !shared && !corner && !showers && !clinic;
    const bool maintenance=game.operations() && shift.showerMaintenance && game.atWork();
    const float footExit=game.exitSceneProgress(alpha);
    const auto& custody=game.caughtCue();
    const float caughtProgress=saturate((float(game.tick()-custody.since)+alpha)/126.f);
    const bool finalWalk=game.operations() && game.phase()==Phase::Executed && endingTime<4.9f && !camera.reducedMotion;
    const bool caughtPlayer=game.operations() && custody.actor<0 && custody.officer>=0 && caughtProgress<1.f && game.phase()==Phase::Playing;
    const bool leaving=footExit<1.f;
    frame.interactions.clear();
    const bool marketTransit=game.marketStage()==MarketStage::Entering || game.marketStage()==MarketStage::Leaving;
    const bool booth=game.confined() && !caughtPlayer && !leaving && !finalWalk;
    const bool yard=game.escapeRoute()>=0 && game.phase()!=Phase::Executed;
    const bool inShift=!game.confined() && shift.job!=Action::Count && game.phase()!=Phase::Executed;
    const bool outbound=marketTransit ? game.marketStage()==MarketStage::Entering : shift.stage==ShiftStage::Departing;
    const bool travel=inShift && (outbound || shift.stage==ShiftStage::Returning);
    const float journey=marketTransit ? game.marketTravel(alpha) : travel ? game.shiftTravel(alpha) : 0;
    const float progress=outbound ? journey : 1-journey;
    const bool passage=finalWalk || leaving || caughtPlayer || marketTransit || (travel && progress>=.34f && progress<.70f);
    const bool onShift=inShift && (!travel || progress>=.70f);
    const bool cell=!yard && !onShift && !passage && !store && !shared && !corner && !showers && !clinic && !annex;
    if(passage && (caughtPlayer || leaving || finalWalk)) frame.world=corridor_;
    else if(booth) frame.world=holding_;
    else if(cell) frame.world=game.renovations() ? renovatedFurnishings_ :
        game.progressive() ? routineFurnishings_ : game.choreography() ? careFurnishings_ : furnishings_;
    else if(annex && !passage) {
        constexpr std::array interior{0,4,8,2,7,8,1,1,0,6,15,13,9,4,3,10,7,9,8,12,8,9,9};
        frame.world=mapped->kind==MapRoom::Cell ? furnishings_ : mapped->kind==MapRoom::Yard ? yard_ : rooms_[interior[int(mapped->kind)]];
    }
    else frame.world=game.operations() && shift.job==Action::WasteCollection && onShift && shift.round==0 ? corridor_ : clinic ? infirmary_ : showers || maintenance ? showers_ : corner ? corner_ : dining ? dining_ : common ? common_ : gym ? gym_ : store || stockFloor ? canteen_ : yard ? yard_ : passage ? corridor_ : rooms_[jobIndex(shift.job)];
    frame.nonShadowVertices=cell && !booth ? skyVertices_ : 0;
    frame.transition=finalWalk ? smooth((endingTime-3.67f)/.90f) : leaving || caughtPlayer ? .67f*(1-smooth(std::min(leaving ? footExit : caughtProgress,1-(leaving ? footExit : caughtProgress))*8.f)) : marketTransit ? .80f*(1-smooth(std::min(journey,1-journey)/.16f)) :
        travel ? .92f*(1-smooth(std::min(std::abs(progress-.34f),std::abs(progress-.70f))/.082f)) :
        corner ? .79f*(1-smooth(game.cornerArrival(alpha)*4.f)) : 0.f;
    Mesh m{frame.world};
    auto v=game.interpolated(alpha);
    const auto phase=game.phase();
    if(game.enterprise() && !isTerminal(phase) && game.shaken()>5400 && v.pose!=Pose::Resting)
        v.bend+=.078f*smooth((game.shaken()-5400)/4600.f);
    const auto stage=game.visit().stage;
    if(phase==Phase::Executed) {
        v.cup=cupRest+Vec{0,.115f*(v.cupScale-1),0}; v.cupTip=0; v.soupVisible=false; v.door=0;
    }
    const bool ended=isTerminal(phase);
    const bool reduced=camera.reducedMotion;
    const float minute=480.f+(game.tick()+alpha)/game.minuteSteps();
    const float hour=std::fmod(minute,1440.f)/60.f;
    const float daylight=outsideDaylight(hour);
    const auto weather=game.weather();
    const float skyFactor=weather==Weather::Rain ? .10f : weather==Weather::Overcast ? .26f :
        weather==Weather::Snow ? .22f : weather==Weather::Fog ? .18f : weather==Weather::Storm ? .08f : 1.f;
    const float storm=weather==Weather::Storm && !reduced ? std::pow(std::max(0.f,std::sin(story*.63f)),78.f)*.75f : 0.f;
    frame.light.weather={game.operations() ? float(weather) : 0.f,reduced ? .27f : story,storm,game.operations() ? 1.f : 0.f};
    const float sunAngle=std::clamp((hour-11.5f)*.103f,-.68f,.80f);
    const Vec sun=unit({sunAngle,.19f+daylight*.64f,-.85f});
    const float dusk=1-smooth(daylight*1.1f);
    const Vec daylightColor=lerp({1,.875f,.68f},{1,.58f,.32f},dusk*.66f);
    const Vec fill=lerp({.086f,.125f,.165f},{.43f,.48f,.52f},daylight*.91f);
    const float skyBounce=daylight*(.57f+.43f*skyFactor);
    const Vec sunTarget{-1.1f,.65f,-.75f};
    frame.light.shadow=orthographic(11.f,10.f,.28f,23.f)*basis(sunTarget+sun*9.f,sunTarget);
    frame.light.sun={sun.x,sun.y,sun.z,.20f+6.4f*daylight*skyFactor};
    frame.light.day={daylightColor.x,daylightColor.y,daylightColor.z,skyFactor};
    frame.light.fill={fill.x,fill.y,fill.z,skyBounce};
    const Vec bulb{1.72f,1.24f,-1.81f};
    const Vec cellAim=unit({-.65f,-.83f,.21f});
    frame.light.lampAim={cellAim.x,cellAim.y,cellAim.z,0};
    frame.light.lampShadow=perspective(2.30f,1.f,.06f,8.f)*basis(bulb,bulb+cellAim);
    frame.light.lamp={bulb.x,bulb.y,bulb.z,4.8f*setting[2]};
    if(!cell) {
        v.resident={0,0,0}; v.facing=.12f;
        if(passage) {
            v.resident.x=mix(-2.28f,2.10f,marketTransit ? progress : saturate((progress-.34f)/.36f));
            v.facing=outbound ? 1.56f : -1.56f;
            if(marketTransit) {v.pose=Pose::Walking;v.gait=1;v.step=journey*49.f;}
        } else if(store) {v.resident={.75f,0,1.14f};v.facing=pi;v.gaze={.82f,1.53f,-.33f};}
        else if(travel && onShift) {
            v.resident.x=mix(1.45f,0.f,smooth((progress-.70f)/.30f));v.facing=outbound ? -1.40f : 1.40f;
        }
        if(v.routine.motion==Motion::Shift) v.gaze=v.routine.gaze;
        else if(game.visit().worksite==Action::Count) v.gaze=v.resident+Vec{.05f,1.05f,.64f};
        else v.gaze=v.staff+Vec{0,1.46f,0};
        const Vec ray=unit({-.55f-.16f*sunAngle,.56f+daylight*.28f,shared ? -.64f : .47f});
        const float windowDay=daylight*(corner ? .34f : passage ? .16f : 1.f);
        frame.light.sun={ray.x,ray.y,ray.z,.055f+2.25f*windowDay*skyFactor};
        frame.light.shadow=orthographic(shared ? 15.f : 9.f,shared ? 13.f : 8.f,.2f,20.f)*basis(sunTarget+ray*8,sunTarget);
        const auto ambient=lerp(Vec{.13f,.174f,.229f},Vec{.43f,.48f,.52f},windowDay*.90f);
        frame.light.fill={ambient.x,ambient.y,ambient.z,windowDay};
        const Vec practical=clinic ? Vec{-.84f,3.08f,-.94f} : showers || maintenance ? Vec{-.17f,2.78f,-.83f} : corner ? Vec{-.97f,2.76f,-.91f} : dining ? Vec{-.31f,3.41f,-.28f} : common ? Vec{-.42f,3.32f,-2.60f} : store ? Vec{-.55f,2.68f,1.68f} : yard ? Vec{.10f,2.83f,-1.86f} : passage ? Vec{-.12f,2.62f,-1.88f} : Vec{-.51f,2.40f,.22f};
        const Vec aim=unit(Vec{.06f,.71f,.65f}-practical);
        frame.light.lampShadow=perspective(2.34f,1.f,.06f,15.f)*basis(practical,practical+aim);
        frame.light.lampAim={aim.x,aim.y,aim.z,onShift && jobIndex(shift.job)%3!=0 ? .71f : .26f};
        frame.light.lamp={practical.x,practical.y,practical.z,mix(passage ? 7.f : 9.8f,4.25f,windowDay)};
        if(onShift) {
            const Matl housing{{.09f,.14f,.14f},.42f,.53f,0,13};
            m.rod(practical+Vec{0,.055f,0},practical+Vec{0,.73f,0},.020f,.014f,iron);
            m.bevelBox(practical+Vec{0,.096f,0},{.91f,.093f,.28f},.026f,housing);
            const Matl bulbGlass{{.72f,.73f,.64f},.32f,0,1.3f+.50f*(1-daylight)};
            for(float x:{-.207f,.207f})
                m.rod(practical+Vec{x-.166f,.036f,0},practical+Vec{x+.166f,.036f,0},.024f,.024f,bulbGlass,12);
        }
    }
    if((leaving || caughtPlayer) && game.operations()) {
        const float path=leaving ? footExit : caughtProgress;
        if(!reduced) {
            v.routine={};v.care={};
            v.resident=lerp(Vec{-2.55f,0,.8f},Vec{2.33f,0,.67f},smooth((path-.19f)/.81f));
            v.facing=1.37f;v.gaze=v.resident+Vec{1.25f,1.39f,-.03f};
            v.pose=path<.20f ? Pose::Standing : Pose::Walking;v.gait=path<.20f ? 0.f : .93f;v.step=path*62.f;
            if(caughtPlayer && path<.36f) {
                v.routine.motion=Motion::Shift;v.routine.blend=1.f;
                v.routine.left={v.resident.x+.19f,1.32f,v.resident.z-.17f};
                v.routine.right={v.resident.x+.22f,1.35f,v.resident.z+.18f};
                v.routine.rightContact=.88f;v.routine.leftContact=.88f;
            }
        }
        const float move=smooth(std::max(0.f,path-.15f));
        const Vec guard{-1.85f+3.7f*move,0,-.61f+path*.40f};
        backgroundPrisoner(m,guard,path<.20f ? .17f : 1.4f,29,reduced ? .3f : story,0,path<.35f ? .95f : .65f,true);
        if(!caughtPlayer && !game.escortedExit() && (game.calendarDay()+game.seed())%2==0)
            for(int i=0;i<2;++i) backgroundPrisoner(m,{-2.83f+3.94f*move+i*.66f,0,-.34f+i*.36f},1.4f,5+i,
                reduced ? 0.f : story,0,.63f);
    }
    if(finalWalk) {
        const float move=smooth((endingTime-.35f)/3.79f);
        v.routine={};v.care={};v.activity=Action::Count;v.restBlend=0.f;v.seatBlend=0.f;
        v.resident=lerp(Vec{-2.35f,0,.82f},Vec{2.64f,0,.68f},move);
        v.facing=1.46f;v.gaze=v.resident+Vec{1.20f,1.18f,-.17f};
        v.pose=Pose::Walking;v.gait=.77f;v.step=move*44.f;
        backgroundPrisoner(m,v.resident+Vec{.69f,0,-.53f},1.47f,30,endingTime*1.6f,0,.70f,true);
        backgroundPrisoner(m,v.resident+Vec{-.77f,0,-.29f},1.47f,32,endingTime*1.4f,0,.63f,true);
        m.bevelBox({2.94f,1.14f,.31f},{.15f,2.20f,1.11f},.024f,iron);
        m.rod({2.85f,1.05f,.49f},{2.85f,1.14f,.49f},.024f,.02f,brass,8);
    }
    if(maintenance && !passage) {
        const float gesture=reduced ? .5f : .5f+.5f*std::sin(story*4.12f);
        v.resident={.42f,0,-1.77f};v.facing=pi;v.gaze={.63f,.72f,-2.55f};
        v.routine.motion=Motion::Shift;v.routine.blend=1.f;v.routine.hipDrop=.229f;
        v.routine.left={.22f,.65f,-2.13f};v.routine.right={.51f,.62f+gesture*.13f,-2.15f};
        v.routine.leftContact=.83f;v.routine.rightContact=.92f;
        m.rod(v.routine.right,v.routine.right+Vec{.016f,.028f,-.174f},.011f,.009f,steel,9);
        m.bevelBox({.82f,.051f,-1.69f},{.41f,.104f,.24f},.018f,wood);
    }
    if(showers && !passage) {
        const bool underWater=game.current().request.action==Action::Shower;
        v.resident=underWater ? Vec{1.24f,0,-2.33f} : Vec{.8f,0,-.66f};
        v.facing=pi+.2f;v.gaze=v.resident+Vec{0,1.42f,-1.f};
        const float arrive=reduced ? 1.f : game.publicArrival(alpha);
        if(!underWater && arrive<.99f) {
            v.resident=lerp(Vec{-2.77f,0,-.53f},v.resident,smooth(arrive));
            v.facing=1.64f;v.pose=Pose::Walking;v.gait=.89f;v.step=arrive*31.f;
        }
        if(underWater) {
            const float t=reduced ? .17f : story;
            v.routine.motion=Motion::Shower;v.routine.blend=1.f;
            v.routine.left=v.resident+Vec{-.15f,1.51f+.10f*std::sin(t*3.2f),-.061f};
            v.routine.right=v.resident+Vec{.17f,1.39f+.14f*std::sin(t*4.1f),-.062f};
            v.routine.leftContact=.75f;v.routine.rightContact=.83f;
            const Matl water{{.47f,.66f,.69f},.21f,0,.24f};
            for(int i=0;i<27;++i) {
                const float y=2.39f-std::fmod(i*.143f+t*1.85f,1.96f);
                const float x=1.23f+.15f*std::sin(i*16.f),z=-2.48f+.14f*std::cos(i*15.f);
                m.rod({x,y,z},{x+.010f,y-.079f,z+.017f},.0026f,.0017f,water,5);
            }
        }
        int show=0;
        for(int i=0;i<inmateCount && show<3;++i) if(game.actorMovement(i,alpha).activity==ActorRoutine::Shower) {
            const Vec at{-2.13f+show*1.44f,0,-2.53f};
            if(length(at-v.resident)>.8f) backgroundPrisoner(m,at,pi,i,reduced ? 0.f : story,0,.92f);
            ++show;
        }
    }
    if(clinic && !passage) {
        const auto care=game.visit().clinic;
        const float elapsed=float(game.visit().elapsed)+alpha;
        const float approach=care==ClinicCare::None ? 0.f : stage==Stage::Approaching ? smooth(elapsed/68.f) :
            stage==Stage::Leaving ? 1-smooth(elapsed/64.f) : 1.f;
        const float arrived=reduced ? 1.f : game.publicArrival(alpha);
        const Vec waiting{1.24f,0,1.11f}, bedside{-.43f,0,-.02f};
        v.resident=lerp(lerp(Vec{3.05f,0,.78f},waiting,smooth(arrived)),bedside,approach);
        v.facing=arrived<.98f ? -1.41f : approach<.96f ? -1.14f : -.65f;
        v.gaze=v.resident+Vec{-.36f,1.2f,-.52f};
        if(arrived<.98f || (approach>.02f && approach<.97f)) {
            v.pose=Pose::Walking;v.gait=.82f;v.step=arrived*26+approach*31;
        } else if(approach>.96f) {
            v.routine.motion=Motion::Shift;v.routine.blend=1.f;
            v.routine.seat=.73f;v.routine.left=v.resident+Vec{-.37f,.93f,-.36f};
            v.routine.leftContact=.80f;
            m.bevelBox(v.resident+Vec{0,.42f,0},{.38f,.065f,.36f},.016f,wallGreen);
            m.rod(v.resident+Vec{0,.06f,0},v.resident+Vec{0,.42f,0},.036f,.036f,steel);
        }
        const float t=reduced ? .67f : story;
        Visual nurse;
        nurse.resident=lerp(Vec{1.35f,0,-1.27f},Vec{-1.29f,0,-.18f},approach);
        nurse.staff=nurse.resident;nurse.staffFacing=std::atan2(v.resident.x-nurse.staff.x,v.resident.z-nurse.staff.z);
        nurse.outfit=2;nurse.gaze=v.resident+Vec{0,1.15f,0};
        nurse.medicalContact=(stage==Stage::Assessment || stage==Stage::Treatment) ? .72f+.17f*std::sin(t*2.6f) : 0.f;
        nurse.support=v.routine.left;nurse.hand=nurse.support;
        if(stage==Stage::Assessment) {
            const Vec board=nurse.resident+Vec{.25f,1.14f,-.12f};
            m.book(board,{.22f,.027f,.30f},hallSteel,.36f);
            m.box(board+Vec{0,.017f,0},{.18f,.006f,.24f},paper,.36f);
            nurse.support=board;v.gaze=nurse.staff+Vec{0,1.42f,0};
        }
        if(stage==Stage::Treatment && care==ClinicCare::Support) {
            mug(m,v.routine.left+Vec{-.10f,.04f,.05f},0,.94f);
            v.gaze=v.routine.left+Vec{0,.10f,0};
        }
        if(stage==Stage::Treatment && care==ClinicCare::Injection) {
            const Vec tray{1.57f,.993f,.37f};
            m.bevelBox(tray,{.34f,.046f,.23f},.018f,hallSteel);
            m.bevelBox(tray+Vec{0,.031f,0},{.21f,.022f,.081f},.009f,linen);
            v.gaze=v.resident+Vec{.35f,1.31f,.21f};
        }
        character(m,portrait_,uniform_,nurse,t,0,true,stage,Aid::None,approach>.02f && approach<.98f);
        const float drawn=care==ClinicCare::Surgery ? (stage==Stage::Treatment ? smooth(elapsed/65.f) :
            stage==Stage::Leaving ? 1-smooth(elapsed/55.f) : 0.f) : 0.f;
        m.surface(20,15,[&](float u,float w) {return Vec{.35f+.048f*std::sin(u*40.f),2.69f-w*2.08f,-2.35f+u*mix(.45f,2.63f,drawn)};},wallGreen);
        const Vec clip{1.82f,.997f,.25f};
        for(int i=0;i<4;++i) m.box(clip+Vec{0,0,-.07f+.04f*i},{.17f,.004f,.004f},blue,.17f);
    }
    // Follow each visible resident across changes in queue order, table assignment and patrol.
    const auto drawResident=[&](int id,Vec target,float facing,float sit,float engage,bool officer=false) {
        const auto& bid=game.socialLife();
        const bool arriving=id==bid.caller && bid.place==game.publicPlace();
        const bool returning=id==bid.returnActor && bid.returnPlace==game.publicPlace() && game.tick()-bid.returnAt<130;
        if((arriving || returning) && !passage && (dining || common)) {
            const float progress=arriving ? smooth(saturate((float(game.tick()-bid.approached)+alpha)/130.f)) :
                1-smooth(saturate((float(game.tick()-bid.returnAt)+alpha)/130.f));
            const Vec beside=v.resident+Vec{-.83f,0,-.05f};
            if(dining) {
                const float aisle=target.x<-2.5f ? -2.13f : 1.33f;
                target=alongPath(target,{{aisle,0,target.z},{aisle,0,.9f},beside},progress);
            } else target=lerp(target,beside,progress);
            facing=std::atan2(v.resident.x-target.x,v.resident.z-target.z);sit*=1-progress;engage=.65f;
        }
        auto& p=residents_[id];
        const int scene=int(game.publicPlace())+32*(1+jobIndex(shift.job))+int(store)*1024;
        float elapsed=story-p.last;
        if(p.scene!=scene || elapsed<0 || p.last<0 || elapsed>2.f || reduced) {
            p={target,facing,sit,story,0.f,scene};elapsed=0;
        }
        const Vec diff=target-p.feet;const float dist=length(diff);
        const float travel=std::min(dist,elapsed*2.25f);
        if(dist>.001f) p.feet=p.feet+diff*(travel/dist);
        const float aim=dist>.19f ? std::atan2(diff.x,diff.z) : facing;
        p.angle+=std::remainder(aim-p.angle,2*pi)*(1-std::exp(-elapsed*9.f));
        p.seat=mix(p.seat,dist>.19f ? 0.f : sit,1-std::exp(-elapsed*8.f));
        p.phase+=travel*7.8f;p.last=story;
        backgroundPrisoner(m,p.feet,p.angle,id,reduced ? .6f : story,p.seat,engage,officer,dist>.09f ? std::sin(p.phase) : 0.f);
        return p.feet;
    };
    if(shared && !passage) {
        const float serviceTime=reduced ? .45f : story;
        const int nearby=game.crowdCount();
        const auto pick=game.socialPartner();
        const float interaction=game.socialProgress(alpha);
        const auto meal=game.diningProgress(alpha);
        const int plate=game.diningPlate();
        const float bob=.07f*std::sin(serviceTime*.9f);
        if(dining) {
            const auto& tray=game.diningTray();
            int servingSlot=0;
            for(int course=0;course<4;++course) for(int dish:game.canteenDishes(course,false,true)) {
                if(servingSlot<11) foodModel(m,dish,{-4.27f+.85f*servingSlot++,1.285f,-3.51f},.86f);
            }
            const Vec counter{1.27f,0,-1.53f+bob};
            const Vec table=tray.table>=0 ? diningTable(tray.table) : Vec{0,0,2.23f};
            const Vec seat=tray.table>=0 ? table+Vec{.56f,0,.58f} : Vec{.31f,0,1.64f};
            v.resident=game.mealQueued() ? Vec{1.27f,0,-1.04f+bob} : game.mealReady() ? counter : Vec{1.29f,0,.79f};
            v.facing=pi;v.gaze=v.resident+Vec{0,1.15f,-1.0f};
            if(game.refinedServices() && game.mealQueued()) {
                const float approach=reduced ? 1.f : game.mealLineProgress(alpha);
                const float drift=reduced || game.mealLinePosition()<1 ? 0.f :
                    1-smooth((game.tick()%(2*game.minuteSteps())+alpha)/18.f);
                const Vec line{1.64f,0,-1.18f+(std::clamp(game.mealLinePosition(),0,7)+drift)*.38f};
                v.resident=lerp(Vec{1.29f,0,.79f},line,smooth(approach));
                if(approach<.99f) {v.pose=Pose::Walking;v.gait=.86f;v.step=approach*45;}
                else v.resident.x+=.027f*std::sin(serviceTime*1.92f);
            }
            if(game.needsDiningTable()) {
                v.resident=counter+Vec{0,0,.24f};v.facing=.10f;
                v.routine.motion=Motion::Shift;v.routine.blend=1;
                const Vec edge=v.resident+Vec{0,.98f,.31f};
                v.routine.left=edge+Vec{-.24f,0,0};v.routine.right=edge+Vec{.24f,0,0};
                v.routine.leftContact=v.routine.rightContact=.95f;
                m.bevelBox(edge,{.53f,.036f,.33f},.025f,hallSteel);
                for(int i=0;i<3;++i) if(tray.dishes[i]>=0)
                    foodModel(m,tray.dishes[i],edge+Vec{.17f*(i-1),.041f,0},.65f);
            }
            if(plate>=0) {
                const bool selectedTable=tray.table>=0;
                const float seatProgress=selectedTable ? saturate(1.f-(tray.seatedAt-game.tick()-alpha)/95.f) : saturate(meal*8.f);
                const float atSeat=smooth(seatProgress);
                v.resident=lerp(counter,seat,atSeat);
                v.facing=selectedTable ? angleLerp(std::atan2(seat.x-counter.x,seat.z-counter.z),pi,atSeat) : 0.f;
                if(atSeat<.99f && !reduced) {v.pose=Pose::Walking;v.gait=.85f;v.step=meal*96.f;}
                const float eating=saturate((meal-.12f)/.88f);
                const float hand=smooth(std::sin(pi*std::fmod(eating*9.f,1.f)));
                const float seated=selectedTable ? smooth((seatProgress-.82f)/.18f) : smooth((meal-.10f)*16.f);
                v.routine.motion=Motion::Shift;v.routine.blend=seated;v.routine.site=Site::Desk;
                const Vec plateAt=selectedTable ? table+Vec{.43f,.79f,.12f} : Vec{.29f,.788f,2.00f};
                v.routine.right=plateAt+Vec{.16f,.016f+.535f*hand,selectedTable ? .19f*hand : -.236f*hand};
                v.routine.left=plateAt+Vec{-.17f,.019f,0};v.routine.leftContact=.72f*seated;v.routine.rightContact=.96f*seated;
                v.seatBlend=.98f*seated;v.bend=.13f*seated;v.gaze=plateAt+Vec{0,.08f,0};
                if(selectedTable) {
                    const Vec carry=v.resident+yaw({0,.97f,.29f},v.facing);
                    const Vec trayAt=lerp(carry,plateAt,atSeat);
                    m.bevelBox(trayAt,{.57f,.031f,.35f},.019f,hallSteel);
                    for(int i=0;i<3;++i) if(tray.dishes[i]>=0)
                        foodModel(m,tray.dishes[i],trayAt+Vec{.16f*(i-1),.045f,0},.68f*(1-eating*.84f));
                    if(atSeat<.99f) {
                        v.routine.left=carry+Vec{-.25f,.018f,0};v.routine.right=carry+Vec{.25f,.018f,0};
                        v.routine.leftContact=v.routine.rightContact=.87f;
                    }
                } else foodModel(m,plate,plateAt,1-eating);
                if(seated>.7f) m.rod(v.routine.right,v.routine.right+Vec{0,-.035f,.082f},.006f,.004f,steel,7);
            }
            constexpr int standing=10;
            if(game.operations()) {
                int queue=0,seats=0;
                const auto people=game.scenePeople();
                for(int actor=0;actor<inmateCount;++actor) {
                    const auto movement=game.actorMovement(actor,alpha);
                    Vec at;float angle=pi,sit=0,engage=.42f;
                    if(movement.activity==ActorRoutine::Waiting && queue<14) {
                        at={queue<7 ? -4.17f : -1.29f,0,-2.53f+(queue%7)*.42f};
                        ++queue;
                    } else if((movement.activity==ActorRoutine::AtTable || movement.activity==ActorRoutine::ToTable) && seats<20) {
                        const int slot=actor%24;
                        const float side=slot%2 ? 1.f : -1.f;
                        const float tx=-3.6f+3.6f*((slot/4)%3),tz=slot<12 ? -.40f : 2.23f;
                        const Vec seat{tx+(slot%4<2 ? -.39f : .37f),0,tz+side*.58f};
                        angle=side>0 ? pi : 0.f;
                        at=seat;
                        if(tray.table>=0 && length(at-v.resident)<.45f) {++seats;continue;}
                        if(movement.activity==ActorRoutine::ToTable) {
                            const Vec from{actor%2 ? -1.29f : -4.17f,0,-2.53f};
                            const float aisle=tx+1.36f;
                            at=alongPath(from,{{aisle,0,-2.53f},{aisle,0,seat.z},seat},smooth(movement.progress));
                            angle=std::atan2(seat.x-at.x,seat.z-at.z);
                            engage=.88f;
                        } else {
                            sit=1.f;engage=.83f;
                            const auto& courses=game.residentTray(actor);
                            for(int k=0;k<3;++k) if(courses[k]>=0)
                                foodModel(m,courses[k],{seat.x+(k-1)*.19f,.787f,tz+.22f*side},.46f*(1-.65f*movement.progress));
                        }
                        ++seats;
                    } else continue;
                    at=drawResident(actor,at,angle,sit,engage);
                    if(std::find(people.begin(),people.end(),actor)!=people.end())
                        frame.interactions.push_back({at+Vec{0,sit>.5f ? 1.12f : 1.52f,.04f},4,actor,game.personName(actor)});
                }
            } else {
            for(int i=0;i<std::min(nearby,standing);++i) {
                const bool lane=i>=5;
                const float nudge=.065f*std::sin(serviceTime*1.4f+i);
                const Vec at{(lane ? -.96f : -4.27f)+nudge,0,-2.72f+.58f*(i%5)};
                backgroundPrisoner(m,at,pi+.12f*std::sin(i),i,serviceTime,0,.22f);
            }
            for(int i=standing;i<nearby;++i) {
                const int slot=i-standing;
                const float side=slot%2 ? 1.f : -1.f;
                const float tx=-3.6f+3.6f*((slot/4)%3), tz=slot<12 ? -.40f : 2.23f;
                const float x=tx+(slot%4<2 ? -.36f : .32f), z=tz+.58f*side;
                if(std::abs(x-seat.x)<.25f && std::abs(z-seat.z)<.26f && plate>=0) continue;
                backgroundPrisoner(m,{x,0,z},side>0 ? pi : 0.f,i,serviceTime,1,.77f);
                foodModel(m,2+i%10,{x,.787f,tz+.22f*side},.53f);
            }
            }
            for(int i=0;i<4;++i)
                backgroundPrisoner(m,{-3.7f+i*2.6f,0,-4.41f},.0f,10+i,serviceTime,0,.48f);
        } else {
            const bool sport=game.playingSport();
            v.resident=sport ? Vec{.62f+.57f*std::sin(interaction*pi*2),0,.91f} : Vec{1.09f,0,.95f};
            v.facing=-.93f;v.gaze={-.05f,1.39f,.25f};
            if(sport) {v.pose=Pose::Walking;v.gait=.62f;v.step=interaction*55.f;}
            auto players=game.operations() ? game.scenePeople() : std::vector<int>{};
            const int visitors=game.operations() ? int(players.size()) : nearby;
            std::array<int,3> stationCrowd{};
            for(int i=0;i<visitors;++i) {
                const int actor=game.operations() ? players[i] : i+3;
                if(game.operations() && game.isWarden(actor)) continue;
                const float x=-5.74f+1.81f*(actor%7);
                const float z=-3.28f+1.38f*(actor/7)+.12f*std::sin(serviceTime*.65f+actor);
                const float stride=.28f*std::sin(serviceTime*.62f+actor*1.65f);
                const int station=gym ? game.gymStation(actor) : 0;
                const bool inUse=gym && game.encounters().trainingEnd && game.tick()>=game.encounters().trainingStart && game.encounters().trainingStation==station;
                const int position=gym ? stationCrowd[station]++ + int(inUse) : 0;
                const Vec spot=gym ? Vec{-3.65f+2.24f*station+.38f*position,.0f,-.41f+.58f*position} : Vec{x+stride,0,z};
                const Vec foot=drawResident(actor,spot,.44f*std::sin(actor*4.31f),0,.36f);
                if(game.operations()) frame.interactions.push_back({foot+Vec{0,1.51f,0},4,actor,game.personName(actor)});
            }
            if(sport) {
                const float pass=std::fmod(interaction*4.f,1.f);
                const Vec ball=lerp(Vec{-.51f,1.13f,-.12f},v.resident+Vec{0,1.02f,-.18f},pass)+
                    Vec{0,.55f*std::sin(pi*pass),0};
                m.ellipsoid(ball,{.102f,.102f,.102f},Matl{{.37f,.137f,.051f},.87f},pass*pi,0,8,16);
            }
        }
        const float arriving=game.publicArrival(alpha);
        if(!reduced && arriving<1.f && plate<0 && interaction==0.f) {
            const Vec entrance=dining ? Vec{5.44f,0,3.15f} : Vec{6.11f,0,2.72f};
            const auto direction=v.resident-entrance;
            v.resident=lerp(entrance,v.resident,smooth(arriving));
            v.pose=Pose::Walking;v.gait=.88f;v.facing=std::atan2(direction.x,direction.z);v.step=arriving*40.f;
        }
        if(pick>=0) {
            const Vec at=dining ? Vec{1.81f,0,.76f} : Vec{.06f,0,.03f};
            backgroundPrisoner(m,at,dining ? -1.63f : .97f,pick,serviceTime,0,1);
            if(!game.playingSport() && plate<0) {
                v.gaze=at+Vec{0,1.53f,0};
                v.routine.motion=Motion::Shift;v.routine.blend=1.f;v.routine.jaw=.22f*std::abs(std::sin(serviceTime*5));
                v.routine.rightContact=.53f;v.routine.right=v.resident+Vec{-.10f,1.15f+.09f*std::sin(serviceTime*4),-.24f};
            }
        }
    }
    const auto& training=game.encounters();
    if(!passage && (gym || (cell && training.trainingEnd))) {
        const bool active=training.trainingEnd && game.tick()>=training.trainingStart;
        const Vec mat=gym ? Vec{-3.65f+2.24f*std::max(0,training.trainingStation),0,-.38f} : location(Site::Exercise).feet;
        const Vec queue=gym ? Vec{1.62f,0,.61f} : mat+Vec{.25f,0,.12f};
        const float walk=active ? smooth((game.tick()-training.trainingStart+alpha)/40.f) : 0.f;
        v.resident=lerp(queue,mat,walk);v.facing=-.27f;
        if(walk>0 && walk<.99f) {v.pose=Pose::Walking;v.gait=.82f;v.step=walk*18.f;}
        if(active && walk>.85f) {
            const float cycle=reduced ? .5f : .5f+.5f*std::sin(story*(2.2f+training.trainingStation*.61f));
            v.routine.motion=Motion::Exercise;v.routine.blend=walk;
            v.routine.hipDrop=training.trainingStation==1 ? .23f*cycle : .055f*cycle;
            for(int side:{-1,1}) {
                float lift=training.trainingStation==2 && side<0 ? 1-cycle : cycle;
                Vec hand=mat+Vec{side*.23f,.90f+lift*.48f,.19f+.12f*lift};
                (side<0 ? v.routine.left : v.routine.right)=hand;
                if(training.trainingStation==1) {
                    m.rod(hand-Vec{.093f,0,0},hand+Vec{.093f,0,0},.018f,.018f,steel);
                    for(float end:{-.086f,.086f}) m.ellipsoid(hand+Vec{end,0,0},{.037f,.066f,.066f},iron);
                }
            }
            v.routine.leftContact=v.routine.rightContact=.92f;
        }
        if(gym && game.publicArrival(alpha)<1.f) {
            float enter=smooth(game.publicArrival(alpha));
            v.resident=lerp(Vec{3.23f,0,-3.12f},v.resident,enter);
            v.pose=Pose::Walking;v.gait=.79f;v.step=enter*32.f;
        }
    }
    if(corner) {
        const int guest=game.cornerGuest();
        const float talk=reduced ? 0.f : .36f+.18f*std::sin(story*2.3f);
        const Vec at{-.83f,0,-1.04f};
        const float arrival=reduced ? 1.f : game.cornerArrival(alpha);
        v.resident=lerp(Vec{2.24f,0,1.31f},Vec{.49f,0,-.22f},smooth(arrival));
        v.facing=std::atan2(at.x-v.resident.x,at.z-v.resident.z);
        v.gaze=at+Vec{0,1.49f,.04f};
        if(arrival<.995f) {v.pose=Pose::Walking;v.gait=.92f;v.step=arrival*34.f;}
        else {
            v.routine.motion=Motion::Shift;v.routine.blend=1.f;v.routine.jaw=talk*.45f;
            v.routine.right=v.resident+Vec{-.31f,.83f+talk*.35f,-.31f};
            v.routine.rightContact=reduced ? 0.f : .61f;
        }
        if(guest>=0) {
            backgroundPrisoner(m,at,1.00f,guest,reduced ? 0.f : story,0,.92f,game.isWarden(guest));
            frame.interactions.push_back({at+Vec{0,1.54f,0},4,guest,game.personName(guest)});
        }
    } else if(game.community() && game.hasCompany()) {
        int workers=0,officers=0;
        for(const int actor:game.scenePeople()) {
            const float time=reduced ? .7f : story;
            if(game.isWarden(actor)) {
                const float patrol=reduced ? 0.f : std::sin(time*.43f+actor)*.60f;
                const Vec at=shared ? Vec{4.77f-officers*1.69f+patrol,0,dining ? -2.5f : -3.19f} :
                    store ? Vec{1.91f,0,-1.02f} : Vec{2.38f-officers*.94f,0,-.92f+patrol};
                const Vec feet=drawResident(actor,at,shared ? -.61f : -.55f,0,.65f,true);
                frame.interactions.push_back({feet+Vec{0,1.53f,0},4,actor,game.personName(actor)});
                ++officers;
            } else if(!shared) {
                const Vec at=store ? Vec{-2.15f+workers*.46f,0,1.04f} :
                    Vec{1.91f*(workers%2 ? -1.f : 1.f),0,-.55f+(workers/2)*1.73f};
                const Vec feet=drawResident(actor,at,store ? pi : -.35f+workers*.52f,0,.66f);
                frame.interactions.push_back({feet+Vec{0,1.52f,0},4,actor,game.personName(actor)});
                if(!store && game.atWork()) {
                    const int main=game.visibleMenu()[0];
                    workSample(m,shift.job,feet+Vec{.20f,.95f+.025f*std::sin(time*1.7f+actor),.16f},actor,main>=0 ? main : int(game.calendarDay()%13));
                }
                ++workers;
            }
        }
        if(game.theft().item>=0) for(const auto rival:game.rivals()) if(rival.actor>=0) {
            const float advance=saturate(float(game.tick()-game.theft().started)/std::max<Tick>(1,rival.finish-game.theft().started));
            const Vec start=shared ? Vec{3.71f,0,-1.62f} : Vec{-2.03f,0,.41f};
            const Vec near=shared ? Vec{3.64f,0,-2.86f} : Vec{-1.38f,0,.95f};
            backgroundPrisoner(m,lerp(start,near,smooth(advance)),.48f,rival.actor,reduced ? 0.f : story,0,.99f);
        }
    }
    if(onShift && shift.canteenStock && !passage) {
        for(int i=0;i<3;++i) {
            const Vec crate{-1.92f+i*.75f,.18f,1.20f};
            m.bevelBox(crate,{.68f,.35f,.54f},.026f,endGrain);
            m.box(crate+Vec{0,.04f,.277f},{.34f,.11f,.012f},paper);
            foodModel(m,2+7*i,crate+Vec{0,.27f,0},.7f);
        }
    }
    const bool wasteStation=game.operations() && onShift && shift.job==Action::WasteCollection;
    const Vec workTray=maintenance ? Vec{-1.17f,.885f,-1.14f} : Vec{-1.49f,.885f,.19f};
    if((wasteStation || maintenance) && !passage) {
        m.bevelBox(workTray+Vec{.33f,-.04f,0},{1.26f,.070f,.57f},.023f,hallSteel);
        for(float x:{.33f-.49f,.33f+.49f}) for(float z:{-.20f,.20f})
            m.rod({workTray.x+x,.06f,workTray.z+z},{workTray.x+x,.80f,workTray.z+z},.026f,.021f,iron);
    }
    if(game.communal()) for(int i=0;i<3;++i) {
        const Vec at=wasteStation || maintenance ? workTray+Vec{.34f*i,0,0} : shared ? Vec{dining ? 3.55f+i*.43f : -3.75f+i*.50f,dining ? 1.28f : .55f,dining ? -3.38f : -4.56f} :
            store ? Vec{-1.44f+i*.44f,1.161f,.54f} : Vec{-1.04f+i*.34f,.91f,.92f};
        exposedModel(m,game.sceneLoot(i),at);
        if(game.operations() && game.sceneLoot(i))
            frame.interactions.push_back({at+Vec{0,.15f,.03f},3,i,std::string(lootName(game.sceneLoot(i)))});
    }
    if(game.operations() && cell && !booth) {
        const Vec bin{2.22f,0,-1.62f}, timetable{.84f,1.57f,-2.35f};
        if(game.binInCell()) m.profile(bin,{{0,.012f},{.14f,.012f},{.18f,.366f},{.176f,.391f},{.151f,.375f},{.113f,.040f}},hallSteel,0,22);
        if(game.binInCell() && game.wasteCount(1)>0) m.box(bin+Vec{0,.284f,.013f},{.174f,.096f,.153f},endGrain);
        m.bevelBox(timetable,{.44f,.55f,.019f},.013f,wood);
        m.box(timetable+Vec{0,0,.017f},{.40f,.50f,.004f},paper);
        for(int row=0;row<8;++row) {
            const float y=timetable.y+.17f-row*.046f;
            m.box({timetable.x-.13f,y,timetable.z+.021f},{.074f,.007f,.0025f},blue);
            m.box({timetable.x+.05f,y,timetable.z+.021f},{.207f,.007f,.0025f},iron);
        }
        if(game.wetFloor())
            m.ellipsoid({.88f,.016f,1.42f},{.41f,.007f,.36f},Matl{{.24f,.251f,.177f},.16f,.11f},.31f,0,7,22);
        for(int i=0;i<std::min(game.wasteCount(2),11);++i) {
            const float angle=i*2.39996f;
            m.box({1.05f+.79f*std::sin(angle),.018f,1.11f+.43f*std::cos(angle)},{.093f,.023f,.063f},i%2 ? paper : endGrain,angle);
        }
        for(int i=0;i<std::min(game.wasteCount(0),4);++i)
            m.box({1.82f+.038f*i,.94f,-1.23f+.06f*i},{.068f,.016f,.059f},i%2 ? paper : endGrain,i*.32f);
        frame.interactions.push_back({cabinetHinge+Vec{.40f,.24f,.47f},0,0,"Cell locker"});
        frame.interactions.push_back({laundryHamper+Vec{0,.12f,.04f},0,2,"Laundry bucket"});
        frame.interactions.push_back({timetable+Vec{0,.02f,.05f},1,0,"Wall timetable"});
        frame.interactions.push_back({bin+Vec{0,.48f,.04f},2,0,game.binInCell() ? "Waste bin" : "Waste bin / out for collection"});
        if(game.wetFloor()) frame.interactions.push_back({{.88f,.06f,1.42f},2,1,"Clean the spill"});
    }
    const auto& visitOfficer=game.registrationRound();
    const auto visitStage=visitOfficer.stage;
    const bool registering=cell && !booth && visitStage!=RegistrationStage::Idle && visitOfficer.officer>=0;
    if(registering) {
        const bool returning=visitStage==RegistrationStage::Leaving;
        const bool waiting=visitStage==RegistrationStage::Waiting;
        const float elapsed=(float(game.tick()-visitOfficer.stageSince)+alpha);
        const float stride=smooth(elapsed/std::max<Tick>(1,visitOfficer.stageEnd-visitOfficer.stageSince));
        const float walk=waiting ? 1.f : returning ? 1.f-stride : stride;
        const Vec threshold=exitDoor, desk{2.16f,0,-.64f};
        const Vec at=alongPath(threshold,walkingRoute(threshold,desk,game.choreography()),walk);
        const auto seat=location(Site::Desk);
        const auto seated=smooth((walk-.52f)/.48f);
        if(seated>0.f) {
            const auto from=v.resident;
            v.resident=alongPath(from,walkingRoute(from,seat.feet,game.choreography()),seated);
            v.facing=angleLerp(v.facing,seat.heading,seated);v.restBlend*=1-seated;v.care={};
            const float ink=reduced ? .38f : .38f+.12f*std::sin(story*.73f);
            v.routine=routinePose(Action::PracticeLetter,ink,reduced ? .4f : story,false);
            v.routine.blend*=seated;v.routine.rightContact*=seated;v.routine.leftContact*=seated;
            v.seatBlend=.86f*seated;v.gaze=seat.anchor;v.bend=.09f*seated;
            v.pose=Pose::Standing;v.gait=0.f;
        }
        const Vec look=waiting ? v.resident : returning ? threshold : desk;
        const float angle=std::atan2(look.x-at.x,look.z-at.z);
        const float time=reduced ? .6f : waiting ? story*.43f : story;
        backgroundPrisoner(m,at,angle,visitOfficer.officer,time,0,waiting ? .17f : .84f,true);
        const Vec sheet=at+yaw({.02f,1.05f,.22f},angle);
        m.bevelBox(sheet,{.21f,.027f,.29f},.011f,wood);
        m.box(sheet+Vec{0,.018f,0},{.17f,.008f,.24f},paper,angle);
        for(int i=0;i<4;++i)
            m.box(sheet+yaw({0,.025f,-.075f+.042f*i},angle),{.13f,.002f,.005f},hallSteel,angle);
        if(!returning) frame.interactions.push_back({at+Vec{.05f,1.48f,.085f},int(Hotspot::RegistrationOfficer),0,
            game.personName(visitOfficer.officer)});
        if(!waiting) v.door=1.17f*smooth((.51f-walk)*8.f)*smooth(walk*21.f);
    }
    const auto& call=game.workCall();
    if(game.refinedServices() && phase==Phase::Playing && (call.job>=0 || (travel && outbound && game.shiftEscort()>=0))) {
        const bool coming=call.job>=0;
        const float p=coming ? saturate((float(game.tick()-call.at)+alpha)/std::max<Tick>(1,call.due-call.at)) : progress;
        const Vec near=v.resident+Vec{cell ? -.61f : .61f,0,cell ? -.22f : -.56f};
        const Vec entrance=cell ? exitDoor : v.resident+Vec{-.85f,0,-2.f};
        const float approach=smooth(p*2.1f);
        const Vec officer=!coming ? near : cell ?
            alongPath(entrance,walkingRoute(entrance,near,game.choreography()),approach) : lerp(entrance,near,approach);
        const int actor=coming && call.officer>=0 ? call.officer : std::max(inmateCount,game.shiftEscort());
        const float facing=std::atan2(v.resident.x-officer.x,v.resident.z-officer.z);
        backgroundPrisoner(m,officer,coming ? facing : v.facing,actor,reduced ? 0.f : story,0,.86f,true);
        if(coming) frame.interactions.push_back({officer+Vec{0,1.47f,.062f},int(Hotspot::WorkOfficer),0,
            call.officer>=0 ? game.personName(call.officer) : "Duty officer"});
        if(coming && cell) v.door=1.22f*smooth(p*12.f)*smooth((.45f-p)*9.f);
    }
    if(game.operations() && phase==Phase::Playing && !passage && !yard && !travel) {
        const auto mark=[&](Vec at,Hotspot kind,const char* name,int item=0) {frame.interactions.push_back({at,int(kind),item,name});};
        if(cell) {
            if(booth) mark({.89f,1.43f,-1.68f},Hotspot::Door,"Booth door");
            if(!booth) {
                mark({2.60f,1.46f,-2.31f},Hotspot::Door,"Cell door");
                if(game.installed(CellUpgrade::Phone)) mark({2.43f,1.25f,-2.25f},Hotspot::Phone,"Wall handset");
                if(game.installed(CellUpgrade::Shower)) mark({-1.24f,1.22f,2.40f},Hotspot::Shower,"Cell shower");
                const auto fitting=[&](CellUpgrade upgrade,Vec p,Action a,const char* label) {
                    if(game.installed(upgrade)) mark(p,Hotspot::Fitting,label,int(a));
                };
                fitting(CellUpgrade::Records,{.30f,1.30f,-2.12f},Action::Records,"Record player");
                fitting(CellUpgrade::Tape,{-2.31f,1.09f,-1.60f},Action::Tape,"Cassette player");
                fitting(CellUpgrade::Television,{.19f,1.70f,-2.23f},Action::Television,"Television");
                fitting(CellUpgrade::Plant,{-2.31f,1.84f,-2.32f},Action::Plant,"Potted plant");
                fitting(CellUpgrade::Magazines,{2.06f,.60f,-2.03f},Action::Magazines,"Magazine rack");
                fitting(CellUpgrade::Chess,{1.17f,.36f,.27f},Action::Chess,"Chess set");
                fitting(CellUpgrade::Coffee,{1.61f,1.19f,-2.11f},Action::Coffee,"Coffee pot");
                fitting(CellUpgrade::Craft,{1.63f,1.01f,-1.59f},Action::Craft,"Model workbench");
                if(game.encounters().cellEquipment) mark({.11f,.29f,-2.12f},Hotspot::TrainingRack,"Cell training equipment");
                else fitting(CellUpgrade::Training,{.11f,.25f,-2.12f},Action::Exercise,"Exercise mat");
                mark({-1.88f,2.13f,-2.39f},Hotspot::Window,"Window");
                mark({-2.44f,1.92f,1.07f},Hotspot::Curtain,"Privacy curtain");
                mark({-.13f,1.52f,-2.25f},Hotspot::Radio,"Radio");
                mark({1.75f,1.48f,-1.79f},Hotspot::Lamp,"Reading lamp");
                mark({.98f,1.22f,-2.15f},Hotspot::Fan,"Desk fan");
                mark({-1.44f,.58f,-2.32f},Hotspot::Heater,"Heater");
                mark({.29f,2.95f,-.43f},Hotspot::Ceiling,"Ceiling light");
                mark({1.17f,1.03f,-1.74f},Hotspot::Desk,"Writing desk");
                mark({-.76f,1.48f,-2.30f},Hotspot::Shelf,"Books and leisure");
                mark({1.10f,.94f,.10f},Hotspot::Table,"Table and drinking cup");
            }
            mark(basinOutlet+Vec{.17f,.12f,-.05f},Hotspot::Sink,"Washbasin");
            mark(toiletBowl+Vec{.20f,.69f,-.03f},Hotspot::Toilet,"Toilet");
            mark({-2.03f,.82f,-.69f},Hotspot::Bed,"Bed and blanket");
            mark(lerp(v.resident+Vec{.17f,mix(1.34f,1.10f,v.seatBlend),.26f},
                Vec{-1.82f,.96f,-1.16f},v.restBlend),Hotspot::Eli,"Eli Mercer");
        } else {
            mark(v.resident+Vec{.20f,mix(1.34f,.96f,v.seatBlend),.23f},Hotspot::Eli,"Eli Mercer");
            if(clinic) mark({1.56f,1.20f,.32f},Hotspot::Clinic,"Infirmary desk");
            if(dining) {
                mark({1.25f,1.20f,-1.77f},Hotspot::Meals,"Serving counter");
                if(game.needsDiningTable()) for(int i=0;i<6;++i) if(game.diningTableFree(i)) {
                    const auto title="Table "+std::to_string(i+1);
                    mark(diningTable(i)+Vec{.44f,.90f,.20f},Hotspot::DiningTable,title.c_str(),i);
                }
            }
            if(common && game.plan().enabled) {
                Vec locker{-2.30f,.69f,-3.66f};
                m.bevelBox(locker,{.82f,1.36f,.47f},.025f,wallGreen);
                m.bevelBox(locker+Vec{0,0,.247f},{.72f,1.22f,.024f},.013f,hallSteel);
                for(int j=0;j<4;++j) m.box(locker+Vec{0,.45f-.038f*j,.265f},{.39f,.011f,.011f},iron);
                m.box(locker+Vec{.22f,-.06f,.283f},{.05f,.12f,.035f},brass);
                mark(locker+Vec{0,.09f,.32f},Hotspot::TeamStore,"Team locker");
            }
            if(gym) mark({-.90f,.91f,-2.31f},Hotspot::TrainingRack,"Gym equipment");
            if(store) mark({.75f,1.22f,.48f},Hotspot::Shop,"Shop counter");
            if(showers) mark({1.28f,1.64f,-2.10f},Hotspot::Shower,"Shower stall");
            if(onShift && game.atWork())
                mark(v.resident+Vec{.14f,1.15f,.32f},Hotspot::Workbench,"Work station");
            if(mapped && (mapped->stock>0 || mapped->kind==MapRoom::Utility) && (mapped->kind!=MapRoom::Cell || atlas.board.enabled)) {
                const Vec box{2.06f,.37f,.95f+mapped->fittings*.11f};
                m.bevelBox(box,{.72f,.71f,.53f},.025f,endGrain);
                for(int i=0;i<std::min(mapped->stock,3);++i)
                    m.bevelBox(box+Vec{-.21f+.22f*i,.45f,0},{.16f,.18f,.24f},.012f,i%2 ? maroon : linen);
                mark(box+Vec{0,.57f,.16f},Hotspot::MapStock,"Loose supplies");
            }
            if(annex) {
                const auto people=game.mapPeopleNearby();
                int i=0;
                for(int actor:people) {
                    const Vec at{-1.55f+(i%4)*.68f,0,-1.46f+(i/4)*.62f};
                    backgroundPrisoner(m,at,1.9f,actor,reduced ? 0.f : story,0,0,game.isWarden(actor));
                    mark(at+Vec{0,1.43f,.17f},Hotspot::Person,game.personName(actor).c_str(),actor);
                    if(++i>=8) break;
                }
            }
            if((!onShift && (shared || store || corner || showers || clinic || annex)) || (onShift && game.atWork())) {
                const Vec exit=clinic ? Vec{3.19f,0,-2.99f} : dining ? Vec{-6.92f,0,-3.13f} :
                    gym ? Vec{3.30f,0,-3.71f} : common ? Vec{4.48f,0,-5.22f} : store ? Vec{3.86f,0,.27f} :
                    showers ? Vec{-3.37f,0,-.61f} : annex ? Vec{2.76f,0,-1.04f} : onShift ? Vec{2.18f,0,-1.47f} : Vec{1.78f,0,-2.98f};
                const float yawAngle=store ? -pi*.5f : dining || showers ? pi*.5f : 0.f;
                const auto offset=[&](Vec p){return exit+yaw(p,yawAngle);};
                if(store) m.box(offset({0,1.43f,-.15f}),{1.54f,2.86f,.18f},plaster,yawAngle);
                m.box(offset({0,1.15f,0}),{.88f,2.29f,.10f},hallSteel,yawAngle);
                m.box(offset({0,1.13f,.064f}),{.68f,2.05f,.043f},wallGreen,yawAngle);
                m.box(offset({0,1.66f,.098f}),{.35f,.25f,.03f},Matl{{.31f,.45f,.48f},.45f,0,.17f},yawAngle);
                m.rod(offset({.19f,1.04f,.125f}),offset({.31f,1.04f,.125f}),.024f,.024f,steel,9);
                mark(offset({0,1.45f,.16f}),Hotspot::Door,corner ? "Back to the group" : "Corridor door");
            }
        }
    }
    if(game.operations() && custody.actor>=0 && custody.officer>=0 && caughtProgress<1.f &&
        (game.publicPlace()!=PublicPlace::Cell || onShift)) {
        const Vec floor{2.53f+1.79f*smooth(caughtProgress),0,-1.02f};
        backgroundPrisoner(m,floor,1.48f,custody.actor,reduced ? 0.f : story,0,.9f);
        backgroundPrisoner(m,floor+Vec{-.57f,0,-.53f},1.31f,custody.officer,reduced ? 0.f : story,0,.78f,true);
    }
    if(stockFloor && !passage) {
        const float movement=reduced ? .45f : .5f+.5f*std::sin(story*1.38f);
        v.resident={mix(-1.64f,1.62f,movement),0,-.47f}; v.facing=pi;
        v.gaze=v.resident+Vec{-.17f,1.20f,-.71f};v.pose=Pose::Walking;v.gait=.47f;v.step=movement*32.f;
        const Vec parcel=v.resident+Vec{0,1.06f,-.29f};
        v.routine.motion=Motion::Shift;v.routine.blend=1.f;
        v.routine.left=parcel+Vec{-.15f,0,0};v.routine.right=parcel+Vec{.15f,0,0};
        v.routine.leftContact=.94f;v.routine.rightContact=.94f;
        m.bevelBox(parcel,{.32f,.18f,.22f},.023f,endGrain);
    }
    if((onShift || passage) && shift.job==Action::WasteCollection) {
        const float push=smooth(std::sin(std::max(0.f,story)*1.15f)*.5f+.5f);
        const Vec cart{.37f+1.12f*push,0,shift.round==0 ? -.12f : .86f};
        m.bevelBox(cart+Vec{0,.46f,0},{.73f,.59f,.59f},.057f,hallSteel);
        m.bevelBox(cart+Vec{0,.79f,0},{.78f,.087f,.63f},.02f,iron);
        for(float side:{-1.f,1.f}) m.ellipsoid(cart+Vec{side*.25f,.10f,.22f},{.09f,.11f,.10f},iron,0,0,7,14);
        if(!travel && !passage) {
            v.resident=cart-Vec{.1f,0,.66f};v.pose=Pose::Walking;v.gait=.56f;v.step=push*24.f;
            v.routine.motion=Motion::Shift;v.routine.blend=1.f;
            v.routine.left=cart+Vec{-.23f,.80f,-.19f};v.routine.right=cart+Vec{.23f,.80f,-.19f};
            v.routine.leftContact=.84f;v.routine.rightContact=.84f;
        }
    }
    if(onShift && shift.job==Action::Sort) {
        const float turn=reduced ? .7f : story*4.7f;
        for(int i=0;i<3;++i) for(int j=0;j<4;++j) {
            const float phase=turn+j*pi*.5f+i*.79f;
            const Vec p{-1.68f+i*1.53f+std::cos(phase)*.142f,.63f+std::sin(phase)*.142f,-1.187f};
            m.ellipsoid(p,{.096f,.067f,.029f},std::array{quilt,blue,linen}[(i+j)%3],0,std::sin(phase)*.55f,7,13);
        }
    }
    if(onShift && game.atWork() && !passage) {
        const Vec top=wasteStation || maintenance ? workTray : Vec{-.76f,.906f,.61f};
        const int units=std::min(6,completedWorkUnits(shift));
        const int served=game.visibleMenu()[0];
        for(int i=0;i<units;++i) workSample(m,shift.job,top+Vec{.25f*(i%3),.045f*(i/3),.16f*(i/3)},i,
            served>=0 ? served : int((game.calendarDay()+1)%13));
    }
    if(onShift && game.theft().item>=0) {
        const auto progress=game.theft().entered/std::max(1.f,float(game.theft().length));
        const float lean=.035f+(reduced ? 0.f : .022f*std::sin(story*3.9f));
        v.gaze={.32f,1.045f,.58f};
        v.bend+=lean;
        if(v.routine.motion==Motion::Shift) {
            v.routine.lean+=.082f;
            v.routine.bodyOffset.z+=.042f;
            v.routine.right=lerp(v.routine.right,Vec{.30f,.95f,.65f},.65f);
            v.routine.left=lerp(v.routine.left,Vec{-.18f,.965f,.58f},.56f);
        }
        const Vec at{.38f,.938f+.026f*progress,.73f};
        if(!game.communal()) m.bevelBox(at,{.15f,.059f,.112f},.015f,maroon);
        if(!game.communal()) m.box(at+Vec{0,.034f,0},{.093f,.005f,.063f},paper);
    }
    if(onShift && game.progressive() && v.routine.motion==Motion::Shift) {
        routineObject(m,v.routine,.09f);
        const auto& gesture=v.routine;
        if(shift.job==Action::Bind)
            for(int i=0;i<completedWorkUnits(shift);++i)
                m.book({-.82f,.895f+i*.011f,.63f},{.27f,.010f,.21f},i%2 ? blue : paper,.045f*i);
        if(shift.job==Action::Tailor)
            m.rod(gesture.right,gesture.prop+Vec{.033f,.020f,.025f},.0029f,.0015f,brass,6);
        else if(shift.job==Action::Kitchen) {
            const Vec tip=gesture.right+Vec{-.063f,-.042f,.067f};
            m.rod(gesture.right,tip,.006f,.0043f,steel);
            m.ellipsoid(tip,{.011f,.008f,.026f},steel,.32f,0,6,10);
        } else if(shift.job==Action::Print) {
            m.rod({.355f,.994f,.72f},gesture.right,.019f,.013f,iron);
            m.ellipsoid(gesture.right,{.036f,.020f,.027f},wood);
        }
    }
    if(onShift && (!game.progressive() || v.routine.motion!=Motion::Shift)) {
        const auto& shift=game.shift();
        const float pulse=reduced ? 0.f : std::sin(story*1.7f);
        if(shift.job==Action::Bind) {
            for(int i=0;i<shift.step+shift.round;++i)
                m.box({-.06f,.907f+i*.005f,.59f},{.28f,.0035f,.22f},paper,.09f*i);
        } else if(shift.job==Action::Grow) {
            const float height=.916f+.019f*shift.value;
            m.profile({.74f,height,.70f},{{0,0},{.087f,0}},Matl{{.075f,.27f,.31f},.15f,.18f});
        } else if(shift.job==Action::Print) {
            m.box({-.06f+.065f*shift.value,1.011f,.83f},{.27f,.014f,.25f},brass);
            for(int i=0;i<shift.round;++i) m.book({-.75f,.915f+i*.019f,.46f},{.25f,.018f,.18f},maroon);
        } else if(shift.job==Action::Sort) {
            m.box({-.06f,.964f+.016f*pulse,.39f},{.28f,.041f,.19f},std::array{linen,quilt,blue}[shift.target%3],pulse*.05f);
        } else if(jobIndex(shift.job)>=4 && !travel) {
            const float move=std::sin(pi*v.gesture);
            const Vec at{.22f*move,.916f+.17f*move,.64f-.16f*move};
            if(shift.job==Action::Kitchen) m.profile(at,{{.085f,0},{.12f,.055f},{.103f,.056f}},linen);
            else if(shift.job==Action::Repair) m.ellipsoid(at,{.07f,.04f,.057f},brass);
            else m.box(at,{.19f,.021f,.15f},shift.job==Action::Tailor ? blue : paper);
        }
    }
    if(cell && !booth) {
    if(game.encounters().cellEquipment&1) for(float x:{.02f,.34f}) {
        m.rod({x-.09f,.075f,-2.14f},{x+.09f,.075f,-2.14f},.018f,.018f,steel);
        for(float dx:{-.087f,.087f}) m.ellipsoid({x+dx,.075f,-2.14f},{.034f,.065f,.065f},iron);
    }
    if(game.encounters().cellEquipment&2) m.bevelBox({.11f,.18f,-2.23f},{.48f,.34f,.10f},.046f,maroon);
    if(setting[2]>.004f) m.ellipsoid({1.76f,1.286f,-1.88f},{.074f,.020f,.075f},Matl{{.96f,.72f,.30f},.5f,0,4.f*setting[2]});
    m.ellipsoid({.085f,1.444f,-2.256f},{.014f,.010f,.009f},Matl{{.46f,.18f,.06f},.4f,0,2.f*setting[1]},0,0,5,8);
    const float needle=-.095f+setting[1]*.144f;
    m.box({needle,1.451f,-2.246f},{.006f,.039f,.003f},Matl{{.84f,.44f,.16f},.54f,0,1.7f*setting[1]});
    const auto clockHand=[&](float turn,float size,float radius) {
        constexpr Vec clock{.962f,2.496f,-2.428f};
        m.rod(clock,clock+Vec{std::sin(turn)*size,std::cos(turn)*size,0},radius,radius*.67f,iron,7);
    };
    clockHand(minute/60*2*pi,.139f,.009f);
    clockHand(minute/720*2*pi,.092f,.014f);
    if(game.stock(0)) {
        m.box({1.02f,1.065f,-2.21f},{.20f,.235f,.028f},endGrain);
        m.box({1.02f,1.065f,-2.188f},{.173f,.20f,.008f},paper);
        for(float x:{.979f,1.052f}) {
            m.ellipsoid({x,1.085f,-2.179f},{.026f,.033f,.005f},wood);
            m.ellipsoid({x,1.018f,-2.179f},{.039f,.045f,.005f},blue);
        }
    }
    for(int i=1;i<=3;++i) if(game.stock(i))
        m.book({.98f,.951f+.027f*i,-1.82f},{.22f,.025f,.16f},std::array{paper,maroon,blue,quilt}[i],.04f*i);
    if(game.stock(4)) {
        m.box({1.23f,.95f,-2.20f},{.11f,.023f,.034f},steel);
        for(int i=0;i<8;++i) m.box({1.185f+.012f*i,.951f,-2.18f},{.008f,.009f,.009f},dark);
    }
    if(game.stock(10)) for(int i=0;i<std::min(3,game.stock(10));++i) {
        Vec p{1.14f+i*.078f,.956f,-.04f};
        m.ellipsoid(p,{.043f,.041f,.040f},maroon);
        m.rod(p+Vec{0,.034f,0},p+Vec{.004f,.055f,0},.004f,.002f,endGrain,6);
    }
    m.rod({-3.16f,2.40f,1.10f},{-1.56f,2.40f,1.10f},.021f,.021f,steel);
    const float curtain=mix(.25f,1.58f,setting[4]);
    m.surface(30,18,[&](float u,float t) {
        return Vec{-3.16f+u*curtain,2.38f-1.28f*t-.032f*std::sin(u*23.f*t),1.10f+.072f*std::sin(u*34.f)+.025f*t};
    },Matl{{.265f,.208f,.133f},.94f});
    const Vec fan{.98f,1.194f,-2.19f};
    m.rod(fan-Vec{0,.25f,0},fan,.028f,.025f,steel);
    m.rod(fan-Vec{0,0,.02f},fan+Vec{0,0,.035f},.056f,.049f,iron);
    const float spin=roomMotion_.fanAngle;
    for(int blade=0;blade<4;++blade) {
        const float t=spin+blade*pi/2;
        Vec arm{std::cos(t)*.135f,std::sin(t)*.135f,.038f};
        Vec chord{-arm.y*.37f,arm.x*.37f,0};
        m.quad(fan+arm*.31f,fan+arm+chord,fan+arm*1.20f,fan+arm-chord,steel);
    }
    for(int i=0;i<24;++i) {
        const float a=i*pi/12,b=(i+1)*pi/12;
        auto ring=[&](float t,float radius){return fan+Vec{radius*std::cos(t),radius*std::sin(t),.054f};};
        m.rod(ring(a,.173f),ring(b,.173f),.0045f,.0045f,iron,5);
        if(i%2==0) m.rod(ring(a,.054f),ring(a,.171f),.0032f,.0032f,steel,5);
    }
    const float overhead=setting[7];
    m.box({.29f,3.08f,-.48f},{.83f,.093f,.28f},iron);
    m.box({.29f,3.026f,-.48f},{.72f,.025f,.235f},Matl{{.72f,.72f,.63f},.88f,0,overhead*2.3f});

    m.ellipsoid({-1.12f,.65f,-2.365f},{.023f,.012f,.006f},Matl{{.77f,.22f,.042f},.5f,0,1.4f*setting[6]});
    if(setting[6]>.04f) for(int i=0;i<6;++i)
        m.box({-1.90f+i*.14f,.51f,-2.375f},{.079f,.144f,.017f},Matl{{.45f,.25f,.15f},.81f,0,.32f*setting[6]});
    sash(m,game.operations() ? setting[0]*.95f : v.window);
    bedding(m,game.windowOpen(),std::max(setting[3],v.routine.cover),v.tuck);
    if(v.routine.bed>.36f && v.routine.cover>.22f) {
        const float raised=smooth(v.routine.cover)*.285f;
        m.surface(20,26,[&](float u,float t){
            const float x=(u-.5f)*1.06f, z=-.72f+1.03f*t;
            return Vec{-1.99f+x,.688f+(raised+.011f*std::sin((reduced ? 1.3f : story)*1.9f))*std::exp(-13.f*x*x)*std::sin(pi*t)+.013f*std::sin(u*36.f+t*6),z};
        },quilt);
    }
    if(game.progressive()) {
        if(game.renovations()) installedFittings(m,game,v);
        if(game.enterprise()) catalogueFittings(m,game,v,reduced ? .45f : story);
        routineFurnishings(m,v,game.installed(CellUpgrade::Training));
        if(!game.operations() && (weather==Weather::Rain || weather==Weather::Overcast)) {
            const float z=-2.692f;
            const auto rain=weather==Weather::Rain;
            const int marks=rain ? 74 : 13;
            for(int i=0;i<marks;++i) {
                const float x=-2.805f+std::fmod(i*1.317f,2.08f);
                const float elapsed=reduced ? .29f : story*(rain ? 2.2f : .04f);
                const float y=2.79f-std::fmod(i*.463f+elapsed,1.20f);
                m.rod({x,y,z},{x+.022f,y-.08f,z},rain ? .0018f : .019f,rain ? .0012f : .012f,
                     rain ? Matl{{.43f,.57f,.62f},.33f,0,.34f} : Matl{{.45f,.47f,.49f},.99f,0,.11f},5);
            }
        }
    }
    }
    if(onShift && game.visit().worksite!=Action::Count && stage!=Stage::Idle) {
        v.seatBlend=.64f*smooth((game.visit().elapsed+35.f)/65.f);
        m.bevelBox({0,.46f,-.041f},{.37f,.064f,.29f},.016f,wood);
        for(float x:{-.14f,.14f}) for(float z:{-.144f,.071f})
            m.rod({x,0,z},{x,.44f,z},.022f,.021f,steel);
    }
    float hush=0;
    if(phase==Phase::Released && !reduced && !cell) {
        const float p=smooth(endingTime/4.80f);
        v.resident.x+=3.9f*p; v.step=p*45; v.facing=1.5f; v.pose=Pose::Walking; v.gait=1; v.engaged=false;
        v.activity=Action::Count;
    }
    if(phase==Phase::Released && !reduced && cell) {
        const auto route=walkingRoute(v.resident,exitDoor,game.choreography());
        const float p=saturate((endingTime-.48f)/4.12f);
        const Vec from=v.resident;
        v.resident=alongPath(from,route,p);
        const Vec next=alongPath(from,route,p+.014f);
        if(length(next-v.resident)>.001f) v.facing=std::atan2(next.x-v.resident.x,next.z-v.resident.z);
        v.step+=p*52.f; v.pose=Pose::Walking; v.gait=1;
        v.held=Held::None; v.rightContact=false; v.rightGrip=0; v.care={};
        v.restBlend*=1-smooth(endingTime*2); v.seatBlend*=1-smooth(endingTime*2);
        v.door=1.28f*smooth((p-.68f)/.20f);
    }
    if(phase==Phase::Dead) {
        hush=reduced ? 1.f : smooth(endingTime/1.75f);
        if(v.held==Held::None && v.restBlend<.5f) v.seatBlend=std::max(v.seatBlend,hush*(onShift ? .69f : .44f));
        if(onShift) {v.bend+=hush*.24f; v.engaged=false; v.activity=Action::Count;}
    }
    if(booth) {
        frame.light.fill={.20f,.235f,.254f,0};
        frame.light.sun[3]=.21f;
        const Vec bulb{-1.10f,2.86f,1.24f}, aim=unit(Vec{-.05f,-1.f,-.29f});
        frame.light.lamp={bulb.x,bulb.y,bulb.z,9.4f};
        frame.light.lampAim={aim.x,aim.y,aim.z,.76f};
        frame.light.lampShadow=perspective(2.2f,1.f,.06f,12.f)*basis(bulb,bulb+aim);
        m.bevelBox(bulb+Vec{0,.07f,0},{.71f,.123f,.26f},.023f,iron);
        m.box(bulb,{.64f,.026f,.17f},Matl{{.49f,.70f,.78f},.41f,0,2.2f});
        bedding(m,false,false,v.tuck);
    }
    if(cell) {
    if(game.choreography()) activeFixtures(m,game,v,reduced ? 1.3f : story);
    if(!booth) door(m,v.door);
    if(v.routine.object!=Object::Cup) mug(m,v.cup,v.cupTip,v.cupScale);
    if(game.progressive() && v.activity==Action::Tea && v.activityPhase>.05f && v.activityPhase<.91f) {
        const Vec tag=v.cup+Vec{.054f,.036f,.026f};
        m.rod(v.cup+Vec{0,.042f,.017f},tag,.0015f,.0014f,linen,5);
        m.box(tag,{.025f,.021f,.003f},paper,.08f);
        for(int i=0;i<3;++i) {
            const float t=std::fmod((reduced ? .2f : story*.7f)+i*.29f,1.f);
            m.rod(v.cup+Vec{.021f*std::sin(t*5),.067f+t*.071f,-.008f*i},
                 v.cup+Vec{.018f*std::sin(t*3),.083f+t*.071f,-.008f*i},.0018f,.001f,linen,5);
        }
    }
    if(v.soupVisible) {
        m.profile(v.bowl,{{.028f,-.065f},{.063f,-.052f},{.111f,.052f},{.099f,.057f},{.046f,-.047f},{0,-.047f}},
            ceramic,v.soupTip,20);
        m.profile(v.bowl,{{0,.015f},{.079f,.015f}},Matl{{.39f,.174f,.069f},.67f},v.soupTip,20);
    }
    }
    const float time=reduced ? 1.3f : story;
    if(store) {
        Visual clerk;
        clerk.resident={.81f,0,-.275f};clerk.facing=.051f;clerk.gaze=v.resident;clerk.outfit=2;
        const float payment=game.marketGesture(alpha);
        if(payment<1.f) {
            const float pass=smooth(payment*1.45f);
            const float shared=smooth(payment*6.f)*smooth((1-payment)*5.f);
            const auto prop=lerp(Vec{.79f,1.109f,.14f},Vec{.78f,1.114f,.74f},pass);
            for(auto* actor:{&clerk,&v}) {
                auto& pose=actor->routine;
                pose.motion=Motion::Shift;pose.rightContact=shared;
                pose.bodyOffset={0,-.016f*shared,(actor==&clerk ? .12f : -.08f)*shared};
                pose.right=prop+Vec{actor==&clerk ? .047f : -.043f,.034f,0};
                actor->gaze=prop;
            }
            clerk.routine.rightContact*=1-smooth((payment-.45f)*3.f);
            v.routine.rightContact*=smooth((payment-.26f)*4.f);
            m.bevelBox(prop,{.18f,.045f,.129f},.009f,maroon);
            m.box(prop+Vec{0,.025f,0},{.133f,.006f,.089f},paper);
        }
        character(m,portrait_,uniform_,clerk,time+1.4f,0,false,Stage::Idle,Aid::None,false);
    }
    if(yard) {
        Visual duty; duty.resident={-.93f,0,-1.18f}; duty.facing=.38f; duty.gaze=v.resident; duty.outfit=1;
        const bool casualty=ended && std::any_of(game.events().rbegin(),game.events().rend(),[&](const Event& e){
            return e.kind==Kind::OfficerDied && e.tick==game.finalState().tick;
        });
        if(!casualty) character(m,portrait_,uniform_,duty,time,0,false,Stage::Idle,Aid::None,false,true);
        if(phase==Phase::Escaped && !reduced) {
            float p=smooth(endingTime/4.5f);v.resident.x+=p*3.65f;v.facing=1.25f;v.pose=Pose::Walking;v.gait=1;v.step+=p*42;
        }
    }
    if((phase!=Phase::Executed || finalWalk) && ((phase!=Phase::Released && phase!=Phase::Escaped) || reduced || endingTime<4.70f))
        character(m,portrait_,uniform_,v,time,hush,false,stage,v.showingAid,false);
    if(v.staffVisible && (cell || (onShift && game.visit().worksite!=Action::Count)) && phase!=Phase::Executed) character(m,portrait_,uniform_,v,time,0,true,stage,v.showingAid,
        !ended && (stage==Stage::Approaching || stage==Stage::Leaving));

    Vec target=cell ? lerp(Vec{-.30f,1.05f,-.72f},v.resident+Vec{0,1.08f,-.20f},.51f) : Vec{0,1.02f,-.03f};
    if(booth) target=lerp(Vec{-.79f,1.02f,-.54f},v.resident+Vec{0,.95f,-.15f},.51f);
    if(store) target={.25f,1.07f,.30f};
    if(clinic) target={-.26f,1.18f,-1.16f};
    if(camera.wideInterface && cell && !booth && !camera.manual) target={-.31f,1.16f,-.48f};
    if(showers || maintenance) target={-.25f,1.14f,-1.70f};
    if(wasteStation) target={.26f,.99f,.09f};
    if(dining) {
        target=game.diningPlate()>=0 ? Vec{-.15f,1.05f,-.55f} : Vec{-.37f,1.02f,-1.55f};
        if(game.needsDiningTable()) target={-.32f,1.08f,.31f};
        else if(game.diningPlate()>=0 && game.diningTray().table>=0)
            target=lerp(target,diningTable(game.diningTray().table)+Vec{0,1.06f,0},.66f);
    }
    if(gym) target={-.55f,1.0f,-1.25f};
    if(common) target={-.45f,.92f,-1.33f};
    if(corner) target={-.37f,1.02f,-.79f};
    const bool visitClose=stage==Stage::Assessment || stage==Stage::Treatment;
    const bool automatic=!camera.manual && !reduced;
    const float visitBlend=stage==Stage::Assessment ? smooth((game.visit().elapsed+8)/78.f) :
        (stage==Stage::Treatment ? 1.f : stage==Stage::Leaving ? 1-smooth(game.visit().elapsed/73.f) : 0.f);
    const float routineFocus=v.routine.motion==Motion::None || v.routine.motion==Motion::Walk ? 0.f : v.routine.blend;
    const float careFocus=cell && !ended && automatic && call.job<0 && !registering ? std::max(routineFocus*.86f,
        smooth(v.care.progress*14)*smooth((1-v.care.progress)*12)) : 0.f;
    const float close=camera.close ? 1.f : (automatic ? std::max((clinic ? .27f : .66f)*visitBlend,(camera.wideInterface ? .59f : .82f)*careFocus) : 0.f);
    const float endingClose=phase==Phase::Dead && automatic ? smooth(endingTime/3.f)*.63f : 0.f;
    Vec detail=v.resident+Vec{0,1.025f,0};
    if(careFocus>0) {
        const auto station=stationFor(v.activity);
        const auto look=v.routine.site!=Site::None ? location(v.routine.site).anchor : station.look;
        detail=lerp(detail,{look.x,1.03f,look.z},.45f);
        if(v.routine.bed>.22f) detail=lerp(detail,{-1.96f,.88f,-.53f},v.routine.bed);
        if(v.routine.motion==Motion::Exercise || v.routine.motion==Motion::Balance)
            detail.y-=.14f*v.routine.blend;
        detail.y-=v.care.sit*.19f;
    }
    if(passage) target.x=v.resident.x*.74f;
    target=lerp(target,visitClose ? lerp(detail,v.staff+Vec{0,1.025f,0},.34f) : detail,std::max(close,endingClose));
    const float releaseWide=phase==Phase::Released && automatic ? .13f*smooth(endingTime/3.f) : 0.f;
    const float radius=mix(game.needsDiningTable() ? 13.1f : clinic ? 7.68f : showers || maintenance ? 7.25f : shared ? (camera.wideInterface ? 9.1f : 8.12f) : booth ? 4.58f : cell ? (camera.wideInterface ? 6.83f : 5.15f) : store ? (camera.wideInterface ? 5.36f : 4.07f) : 3.65f,2.30f,std::max(close,endingClose))*(1+releaseWide)/camera.zoom;
    const float elevation=mix(camera.elevation+(shared && !camera.manual ? .25f : camera.wideInterface && !camera.manual ? .14f : 0.f),mix(.20f,.26f,careFocus),close*.82f);
    const float approach=v.routine.site==Site::Desk ? 1.14f : v.routine.site==Site::Bed ? .64f : v.routine.site==Site::Wall ? .77f :
        v.routine.site==Site::Shower ? 1.69f :
        v.care.fixture==Fixture::Dining ? -.15f : v.care.fixture==Fixture::Wardrobe ? 1.08f : .24f;
    const float angle=mix(camera.azimuth,approach,careFocus);
    const Vec eye=target+Vec{std::sin(angle)*std::cos(elevation),std::sin(elevation),
        std::cos(angle)*std::cos(elevation)}*radius;
    frame.light.eye={eye.x,eye.y,eye.z,!cell ? -1.f : setting[7]};
    const float aspect=std::max(.3f,frame.viewport.w/frame.viewport.h);
    const float fov=.65f+std::max(0.f,1.17f-aspect)*.24f;
    frame.fovScale=std::tan(fov*.5f);
    frame.light.camera=perspective(fov,aspect,.08f,46.f)*basis(eye,target);
}
}
