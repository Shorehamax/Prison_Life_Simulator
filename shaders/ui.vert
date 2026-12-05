#version 450
layout(location=0) in vec2 position;
layout(location=1) in vec2 glyph;
layout(location=2) in vec4 ink;
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
layout(push_constant) uniform Display { vec4 viewport; vec4 options; } display;
void main(){
    gl_Position=vec4(position/display.viewport.zw*2-1,0,1);
    uv=glyph;
    color=ink;
}
