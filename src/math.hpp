#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace wd {
constexpr float pi = 3.14159265359f;
struct Vec {
    float x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator-() const { return {-x,-y,-z}; }
    Vec operator*(float s) const { return {s*x,s*y,s*z}; }
    Vec operator/(float s) const { return *this*(1.f/s); }
    Vec& operator+=(Vec b) { return *this = *this+b; }
    Vec& operator-=(Vec b) { return *this = *this-b; }
    float at(int axis) const { return axis==0 ? x : axis==1 ? y : z; }
};
inline float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec cross(Vec a, Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline float length(Vec a) { return std::sqrt(dot(a,a)); }
inline Vec unit(Vec a) { const float n=length(a); return n>1e-6f ? a/n : Vec{}; }
inline Vec lerp(Vec a, Vec b, float t) { return a+(b-a)*t; }
inline float mix(float a,float b,float t) { return a+(b-a)*t; }
inline float saturate(float t) { return std::clamp(t,0.f,1.f); }
inline float smooth(float t) { t=saturate(t); return t*t*(3-2*t); }
inline float angleLerp(float a,float b,float t) { return a+std::remainder(b-a,2*pi)*t; }
inline Vec yaw(Vec v,float a) {
    const float c=std::cos(a),s=std::sin(a);
    return {c*v.x+s*v.z,v.y,-s*v.x+c*v.z};
}
inline Vec pitch(Vec v,float a) {
    const float c=std::cos(a),s=std::sin(a);
    return {v.x,c*v.y-s*v.z,s*v.y+c*v.z};
}
struct Mat {
    std::array<float,16> v{};
    float& at(int row,int col) { return v[col*4+row]; }
    float at(int row,int col) const { return v[col*4+row]; }
};
inline Mat operator*(Mat a,Mat b) {
    Mat m;
    for(int r=0;r<4;++r) for(int c=0;c<4;++c) for(int k=0;k<4;++k) m.at(r,c)+=a.at(r,k)*b.at(k,c);
    return m;
}
inline Mat basis(Vec eye,Vec target) {
    Mat m;
    Vec z=unit(eye-target), x=unit(cross({0,1,0},z)), y=cross(z,x);
    for(int i=0;i<3;++i) { m.at(0,i)=x.at(i); m.at(1,i)=y.at(i); m.at(2,i)=z.at(i); }
    m.at(0,3)=-dot(x,eye); m.at(1,3)=-dot(y,eye); m.at(2,3)=-dot(z,eye); m.at(3,3)=1;
    return m;
}
inline Mat perspective(float fov,float aspect,float near,float far) {
    Mat m;
    const float f=1/std::tan(fov*.5f);
    m.at(0,0)=f/aspect; m.at(1,1)=-f; m.at(2,2)=far/(near-far);
    m.at(2,3)=far*near/(near-far); m.at(3,2)=-1;
    return m;
}
inline Mat orthographic(float width,float height,float near,float far) {
    Mat m;
    m.at(0,0)=2/width; m.at(1,1)=-2/height; m.at(2,2)=1/(near-far);
    m.at(2,3)=near/(near-far); m.at(3,3)=1;
    return m;
}
}
