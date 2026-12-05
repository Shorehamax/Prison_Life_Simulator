#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 outColor;
layout(set=0,binding=0) uniform sampler2D hdrImage;
layout(push_constant) uniform Display { vec4 viewport; vec4 options; } display;
vec3 aces(vec3 c){return clamp(c*(2.51*c+.03)/(c*(2.43*c+.59)+.14),0,1);}
vec3 linearToSrgb(vec3 c){return mix(12.92*c,1.055*pow(max(c,0.),vec3(1./2.4))-.055,step(vec3(.0031308),c));}
float luma(vec3 c) {return dot(c,vec3(.299,.587,.114));}

vec3 cameraPoint(vec2 local,float depth,vec2 frustum) {
    return vec3(local*frustum*depth,depth);
}
float depthAt(vec2 at) {
    ivec2 dims=textureSize(hdrImage,0);
    return texelFetch(hdrImage,clamp(ivec2(at*vec2(dims)),ivec2(0),dims-1),0).a;
}
const vec2 rays[6]=vec2[](
    vec2(1,0),vec2(.5,.866),vec2(-.5,.866),vec2(-1,0),vec2(-.5,-.866),vec2(.5,-.866));

float contactShade(vec2 q, vec2 pixel, float depth) {
    if(depth<.1 || depth>=46.) return 1.;
    vec2 localPixel=2.*pixel/display.viewport.zw;
    vec2 frustum=vec2(localPixel.y/localPixel.x,1.)*display.options.w;
    vec3 center=cameraPoint(q,depth,frustum);
    vec2 offset=vec2(pixel.x,0);
    float dx[2]=float[](depthAt(uv+offset),depthAt(uv-offset));
    offset=vec2(0,pixel.y);
    float dy[2]=float[](depthAt(uv+offset),depthAt(uv-offset));
    bool right=abs(dx[0]-depth)<=abs(dx[1]-depth);
    bool down=abs(dy[0]-depth)<=abs(dy[1]-depth);
    float x=right ? 1. : -1., y=down ? 1. : -1.;
    vec3 tangent=(cameraPoint(q+vec2(x*localPixel.x,0),dx[right?0:1],frustum)-center)*x;
    vec3 bitangent=(cameraPoint(q+vec2(0,y*localPixel.y),dy[down?0:1],frustum)-center)*y;
    vec3 normal=-normalize(cross(tangent,bitangent));
    float radius=clamp(.24/(depth*display.options.w*localPixel.y),3.,26.);
    float occlusion=0.;
    for(int i=0;i<6;++i) {
        for(int k=1;k<=2;++k) {
            vec2 d=rays[i]*radius*(float(k)*.43);
            float z=depthAt(uv+d*pixel);
            if(z<.1 || z>=46.) continue;
            vec3 delta=cameraPoint(q+d*localPixel,z,frustum)-center;
            float lengthToSample=length(delta);
            float hemisphere=max(0.,dot(normal,delta)/max(.01,lengthToSample)-.075);
            occlusion+=hemisphere*(1.-smoothstep(.025,.46,lengthToSample));
        }
    }
    return 1.-min(.32,occlusion*.103);
}

vec3 antiAlias(vec3 center,vec2 pixel) {
    float lc=luma(center);
    vec3 nw=texture(hdrImage,uv+pixel*vec2(-1,-1)).rgb, ne=texture(hdrImage,uv+pixel*vec2(1,-1)).rgb;
    vec3 sw=texture(hdrImage,uv+pixel*vec2(-1,1)).rgb, se=texture(hdrImage,uv+pixel).rgb;
    float a=luma(nw),b=luma(ne),c=luma(sw),d=luma(se);
    float lo=min(lc,min(min(a,b),min(c,d))), hi=max(lc,max(max(a,b),max(c,d)));
    if(hi-lo<max(.069*hi,.022)) return center;
    vec2 dir=vec2((c+d)-(a+b),(a+c)-(b+d));
    float reduce=max((a+b+c+d)*(.125/4.),.008);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),vec2(-6),vec2(6))*pixel;
    vec3 nearPair=.5*(texture(hdrImage,uv-dir/6.).rgb+texture(hdrImage,uv+dir/6.).rgb);
    vec3 farPair=mix(nearPair,.5*(texture(hdrImage,uv-dir*.5).rgb+texture(hdrImage,uv+dir*.5).rgb),.5);
    float lf=luma(farPair);
    return lf<lo || lf>hi ? nearPair : farPair;
}
vec3 lightSpill(vec2 pixel) {
    vec3 spread=vec3(0.);
    for(int i=0;i<6;++i) {
        vec3 sampleColor=texture(hdrImage,uv+rays[i]*pixel*5.5).rgb;
        spread+=sampleColor*smoothstep(.73,1.68,luma(sampleColor));
    }
    return spread*.011;
}
void main(){
    vec4 texel=texture(hdrImage,uv);
    vec3 p=texel.rgb;
    vec2 q=2.*(uv-display.viewport.xy)/max(display.viewport.zw,vec2(.001))-1.;
    if(max(abs(q.x),abs(q.y))<=1.){
        vec3 background=mix(vec3(.034,.046,.045),vec3(.010,.016,.020),clamp(length(q)*.7,0.,1.));
        if(texel.a>0.){
            vec2 pixel=1./vec2(textureSize(hdrImage,0));
            p=antiAlias(p,pixel)*contactShade(q,pixel,depthAt(uv))+lightSpill(pixel);
        } else p=background;
        p=mix(p,vec3(.012,.020,.026),display.options.z);
    }
    vec3 c=aces(p*display.options.x)*clamp(1.035-.10*dot(q,q),.69,1.);
    if(display.options.y>.5)c=linearToSrgb(c);
    outColor=vec4(c,1);
}
