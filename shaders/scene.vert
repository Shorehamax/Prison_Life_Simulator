#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 color;
layout(location=3) in vec4 material;
layout(location=4) in vec2 fabricUV;
layout(location=5) out vec2 garmentUV;
layout(set=0,binding=0,std140) uniform Lights {
    mat4 camera; mat4 shadow; mat4 lampShadow; vec4 eye; vec4 sun; vec4 day; vec4 lamp; vec4 fill; vec4 lampAim;
} light;
layout(location=0) out vec3 world;
layout(location=1) out vec3 n;
layout(location=2) out vec3 albedo;
layout(location=3) out vec4 surface;
layout(location=4) out vec4 shadowPosition;
void main(){
    world=position; garmentUV=fabricUV;
    n=normal;
    albedo=color;
    surface=material;
    shadowPosition=light.shadow*vec4(position,1);
    gl_Position=light.camera*vec4(position,1);
}
