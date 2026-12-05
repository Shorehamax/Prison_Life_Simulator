#version 450
layout(location=0) in vec2 uv;
layout(location=1) in vec4 color;
layout(location=0) out vec4 outColor;
layout(set=0,binding=0) uniform sampler2D atlas;
layout(push_constant) uniform Display { vec4 viewport; vec4 options; } display;
vec3 srgbToLinear(vec3 c){return mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),step(vec3(.04045),c));}
void main(){
    float opacity=uv.x<0 ? 1 : texture(atlas,uv).r;
    outColor=vec4(display.options.y>.5 ? color.rgb : srgbToLinear(color.rgb),color.a*opacity);
}
