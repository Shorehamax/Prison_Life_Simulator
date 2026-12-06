#pragma once
#include "math.hpp"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>
#include <string>

struct GLFWwindow;
namespace wd {
struct Vertex { Vec position, normal, color; float roughness, metallic, emission, texture; float u{},v{}; };
struct Ink { float r{},g{},b{},a=1; };
struct UiVertex { float x,y,u,v; Ink ink; };
struct Rect { float x{},y{},w{},h{}; bool contains(float xx,float yy) const { return xx>=x && xx<x+w && yy>=y && yy<y+h; } };
struct LightData {
    Mat camera, shadow, lampShadow;
    std::array<float,4> eye{}, sun{}, day{}, lamp{}, fill{}, lampAim{}, weather{};
};
enum class Hotspot {
    Locker, Timetable, Waste, Loot, Person, Door, Sink, Toilet, Bed, Table, Desk, Shelf,
    Window, Radio, Lamp, Fan, Heater, Eli, Shower, Shop, Meals, Workbench, Clinic,
    Curtain, Ceiling, Phone, Fitting, DiningTable, WorkOfficer, RegistrationOfficer, TrainingRack, TeamStore, MapStock
};
constexpr int hotspotKey(Hotspot kind,int item=0) {return int(kind)*128+item;}
struct Frame {
    std::vector<Vertex> world;
    std::vector<UiVertex> ui;
    std::uint32_t nonShadowVertices{};
    LightData light;
    Rect viewport;
    struct Interaction { Vec anchor; int kind, item; std::string label; };
    std::vector<Interaction> interactions;
    float transition{},fovScale=.35f;
};
struct ImageFile { int width{},height{}; std::vector<std::uint8_t> pixels; };
ImageFile loadAtlas(const std::filesystem::path& path);
class Renderer {
public:
    Renderer(GLFWwindow* window,const std::filesystem::path& assets,bool validation,int width,int height);
    ~Renderer();
    Renderer(const Renderer&)=delete;
    Renderer& operator=(const Renderer&)=delete;
    void resize(int width,int height);
    bool draw(const Frame& frame,const std::filesystem::path& screenshot={});
    int width() const;
    int height() const;
    unsigned recreations() const;
    unsigned validationMessages() const;
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
}
