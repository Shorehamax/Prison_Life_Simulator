#version 450
layout(location=0) in vec3 position;
layout(set=0,binding=0,std140) uniform Lights {
    mat4 camera; mat4 shadow; mat4 lampShadow; vec4 eye; vec4 sun; vec4 day; vec4 lamp; vec4 fill; vec4 lampAim;
} light;
layout(push_constant) uniform Index {int lightId;} index;
void main(){gl_Position=(index.lightId==0 ? light.shadow : light.lampShadow)*vec4(position,1);}
