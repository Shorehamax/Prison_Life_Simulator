#pragma once
#include "renderer.hpp"
#include "sim.hpp"
namespace wd {
struct Camera {
    float azimuth=.25f, elevation=.16f, zoom=1;
    bool close{}, reducedMotion{}, manual{}, wideInterface=true;
    void reset();
    void orbit(float x,float y);
};
struct PortraitVertex {Vec position, normal, color;};
struct UniformVertex {Vec position, normal; float blend, trousers, tone; std::uint32_t first, second;};
struct Uniform {
    std::array<std::array<Vec,2>,9> bones;
    std::vector<UniformVertex> vertices;
    std::vector<std::uint32_t> indices;
};
class Scene {
public:
    explicit Scene(const std::filesystem::path& assets);
    void compose(Frame& frame,const Game& game,const Camera& camera,float alpha,float storyTime,float endingTime) const;
private:
    std::vector<Vertex> furnishings_,careFurnishings_,routineFurnishings_,renovatedFurnishings_;
    std::vector<PortraitVertex> portrait_,crowdPortrait_;
    Uniform uniform_;
    std::array<std::vector<Vertex>,jobCount> rooms_;
    std::vector<Vertex> corridor_,yard_,canteen_,holding_,dining_,common_,gym_,corner_,showers_,infirmary_;
    struct ResidentPose {Vec feet{};float angle{},seat{},last=-1.f,phase{};int scene=-1;};
    mutable std::array<ResidentPose,actorCount> residents_;
    struct RoomMotion {std::array<float,8> level{}; float time=-1.f,fanAngle{}; unsigned seed{};};
    mutable RoomMotion roomMotion_;
    void updateFittings(const Game& game,float seconds,bool reduced) const;
    std::uint32_t skyVertices_{};
};
}
