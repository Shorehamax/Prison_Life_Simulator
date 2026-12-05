#version 450
layout(location=0) in vec3 world;
layout(location=1) in vec3 n;
layout(location=2) in vec3 albedo;
layout(location=3) in vec4 surface;
layout(location=4) in vec4 shadowPosition;
layout(location=0) out vec4 hdr;
layout(location=5) in vec2 garmentUV;
layout(set=0,binding=0,std140) uniform Lights {
    mat4 camera; mat4 shadow; mat4 lampShadow; vec4 eye; vec4 sun; vec4 day; vec4 lamp; vec4 fill; vec4 lampAim; vec4 weather;
} light;
layout(set=0,binding=1) uniform sampler2D shadowMap;
layout(set=0,binding=2) uniform sampler2D materials;
const float PI=3.14159265;

const vec2 shadowDisk[12]=vec2[](
    vec2(-.326,-.406), vec2(-.840,-.074), vec2(-.696,.457), vec2(-.203,.621),
    vec2(.962,-.194), vec2(.473,-.480), vec2(.519,.767), vec2(.185,-.893),
    vec2(.507,.064), vec2(.896,.412), vec2(-.322,-.933), vec2(-.792,-.598));
float visibility(vec4 clip,vec3 normal,vec3 ray,int tile) {
    if(clip.w<=0.) return 1.;
    vec3 p=clip.xyz/clip.w;
    vec2 uv=p.xy*.5+.5;
    if(any(lessThan(uv,vec2(0)))||any(greaterThan(uv,vec2(1)))||p.z>1.||p.z<0.) return 1.;
    vec2 pixel=1./vec2(textureSize(shadowMap,0));
    uv.x=(uv.x+float(tile))*.5;
    float bias=mix(.00165,.00024,max(0,dot(normal,ray)));
    float lit=0.;
    const float radius=tile==0 ? 2.45 : 2.85;
    for(int i=0;i<12;++i) {
        vec2 q=uv+pixel*shadowDisk[i]*radius;
        q.x=clamp(q.x,float(tile)*.5+pixel.x,(float(tile)+1.)*.5-pixel.x);
        lit+=step(p.z-bias,texture(shadowMap,q).r);
    }
    return lit/12.;
}
float hash(vec3 p) {p=fract(p*.1031);p+=dot(p,p.yzx+33.33);return fract((p.x+p.y)*p.z);}
float grain(vec3 p) {
    vec3 cell=floor(p), f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(mix(hash(cell),hash(cell+vec3(1,0,0)),f.x),
                   mix(hash(cell+vec3(0,1,0)),hash(cell+vec3(1,1,0)),f.x),f.y),
               mix(mix(hash(cell+vec3(0,0,1)),hash(cell+vec3(1,0,1)),f.x),
                   mix(hash(cell+vec3(0,1,1)),hash(cell+1.),f.x),f.y),f.z);
}
vec3 skyWeather(vec3 colour,vec2 uv) {
    if(light.weather.w<.5) return colour;
    int type=int(round(light.weather.x));
    float time=light.weather.y;
    float daylight=smoothstep(.0,.55,light.fill.w);
    if(type==1) {
        float clouds=grain(vec3(uv*4.8+vec2(time*.012,0),.3));
        colour=mix(colour,mix(vec3(.024,.033,.043),vec3(.52,.59,.64),daylight),.48+clouds*.22);
    } else if(type==2 || type==5) {
        vec2 rain=vec2(uv.x+uv.y*.18,uv.y-time*(type==5 ? 1.72 : .95))*vec2(46.,12.);
        vec2 cell=floor(rain);
        float sparkle=hash(vec3(cell,1.17));
        vec2 q=fract(rain);
        float streak=(1.-smoothstep(.024,.112,abs(q.x-.24-sparkle*.51)))*smoothstep(.30,.51,q.y)*(1.-smoothstep(.69,.91,q.y));
        colour=mix(colour,vec3(.10,.143,.17)*(.2+daylight),type==5 ? .59 : .46);
        colour+=vec3(.39,.57,.66)*streak*(.20+daylight*.36+light.weather.z);
        colour+=vec3(.43,.57,.79)*light.weather.z;
    } else if(type==3) {
        vec2 snow=uv*vec2(24.,17.)+vec2(.29*sin(uv.y*8.+time*.37),-time*1.93);
        vec2 cell=floor(snow), f=fract(snow)-vec2(.28+.44*hash(vec3(cell,.5)),.48);
        float flake=(1.-smoothstep(.033,.116,length(f)))*smoothstep(.30,.68,hash(vec3(cell,1.1)));
        colour=mix(colour,mix(vec3(.039,.061,.095),vec3(.66,.74,.81),daylight),.50);
        colour+=vec3(.78,.86,.95)*flake*(.38+.31*daylight);
    } else if(type==4) {
        float mist=grain(vec3(uv*3.1+vec2(time*.019,0),1.53));
        vec3 fog=mix(vec3(.040,.061,.081),vec3(.58,.65,.69),daylight);
        colour=mix(colour,fog,.74+.19*mist);
    }
    return colour;
}
vec3 illuminate(vec3 normal,vec3 view,vec3 ray,vec3 energy,vec3 base,float rough,float metal) {
    float nl=max(0,dot(normal,ray)), nv=max(.001,dot(normal,view));
    vec3 halfWay=normalize(view+ray);
    float nh=max(0,dot(normal,halfWay)), vh=max(0,dot(view,halfWay));
    float a=rough*rough, a2=a*a;
    float d=a2/(PI*pow(nh*nh*(a2-1)+1,2)+.00001);
    float k=pow(rough+1,2)/8;
    float g=(nv/(nv*(1-k)+k))*(nl/(nl*(1-k)+k));
    vec3 f0=mix(vec3(.04),base,metal);
    vec3 f=f0+(1-f0)*pow(1-vh,5);
    return ((1-f)*(1-metal)*base/PI+d*g*f/max(.001,4*nl*nv))*energy*nl;
}
void main(){
    vec3 normal=normalize(n);
    vec3 view=normalize(light.eye.xyz-world);
    vec3 ray=normalize(light.sun.xyz);
    float noise=(grain(world*5.)-.5)*.095+(grain(world*62.)-.5)*.07;
    if(surface.x<.7 && surface.y<.1 && albedo.r>1.5*albedo.g)
        noise+=(grain(world*vec3(2,95,37))-.5)*.14;
    vec3 base=albedo*(1+noise);
    const float eyeDistance=1./gl_FragCoord.w;
    int tile=int(round(surface.w));
    if(tile==3 || tile==4){
        vec2 uv=tile==3 ? vec2((world.x+2.83)/2.13,(2.88-world.y)/1.39) : vec2((world.x+5.)/10.,(4.-world.y)/5.);
        vec3 sky=texture(materials,vec2(.5)+.5*clamp(uv,.001,.999)).rgb;
        float luminance=dot(sky,vec3(.299,.587,.114));
        sky=mix(vec3(luminance)*vec3(.82,.92,1.),sky,light.day.w);
        vec3 night=vec3(.020,.032,.063)*(.66+.34*luminance);
        vec3 exterior=mix(night,pow(sky,vec3(2.2))*vec3(1.08,1.23,1.42),smoothstep(.00,.49,light.fill.w));
        hdr=vec4(skyWeather(exterior,uv),48.);return;
    }
    if(tile==15) {
        vec2 uv=vec2((world.x+5.)/10.,(3.24-world.y)/3.1);
        vec3 sky=pow(texture(materials,vec2(.5)+.5*clamp(uv,.001,.999)).rgb,vec3(2.2));
        vec3 glass=mix(vec3(.012,.019,.048),sky*vec3(.80,1.12,1.30),smoothstep(0.,.52,light.fill.w));
        vec3 reflection=vec3(.061,.075,.080)*pow(1.-abs(dot(normal,view)),3.);
        hdr=vec4(skyWeather(glass,uv)+reflection,eyeDistance); return;
    }
    if(tile>=0 && tile<=2) {
        vec3 axis=abs(normal);
        vec2 st=axis.y>max(axis.x,axis.z) ? world.xz : axis.z>axis.x ? world.xy : world.zy;
        vec2 tileOrigin=vec2(tile%2,tile/2)*.5;
        vec2 uv=tileOrigin+.5*clamp(fract(st/(tile==2 ? 1.45 : 2.12)),.001,.999);
        vec3 scan=texture(materials,uv).rgb;
        float tone=dot(scan,vec3(.299,.587,.114));
        base*=mix(vec3(.59)+.78*scan,vec3(.61+.80*tone),.62);
        float dx=texture(materials,uv+vec2(1./2048.,0)).g-scan.g;
        float dy=texture(materials,uv+vec2(0,1./2048.)).g-scan.g;
        normal=normalize(normal+.14*(axis.y>max(axis.x,axis.z) ? vec3(-dx,0,-dy) : axis.z>axis.x ? vec3(-dx,-dy,0) : vec3(0,-dy,-dx)));
    }
    if(tile>=5 && tile<=10) {
        vec2 uv=garmentUV;
        float x=abs(uv.x), y=uv.y;
        float seam=0.;
        if(tile==10) {
            seam=1.-smoothstep(.0,.003,abs(y-.083));
        } else if(y<.60 && y>.10) {
            float placket=1.-smoothstep(.002,.005,abs(x-.012));
            float button=1.-smoothstep(.003,.006,length(vec2(uv.x,mod(y-.15+.036,.072)-.036)));
            float collarLine=abs(y-(.44+x*.64));
            float collar=(1.-smoothstep(.003,.007,collarLine))*step(x,.096);
            vec2 pocket=abs(vec2((tile==7 ? x : uv.x)+ (tile==7 ? -.094 : .094),y-.361)) - vec2(.044,.041);
            float edge=abs(max(pocket.x,pocket.y));
            seam=max(max(placket*.48,collar),1.-smoothstep(.001,.0035,edge));
            base=mix(base,vec3(.48,.38,.24),button*.85);
            if(tile==7) base*=.92+.08*step(.5,fract((uv.x+y)*85.));
        }
        base*=1.-.30*seam;
    }
    if(tile==11 || (tile>=5 && tile<=10)){
        vec2 weave=tile==11 ? world.xz*vec2(214,187) : garmentUV*vec2(225,248);
        float detail=1.-smoothstep(.25,1.15,max(length(dFdx(weave)),length(dFdy(weave))));
        base*=1.+sin(weave.x)*sin(weave.y)*.093*detail;
    }
    if(tile==12){
        float aggregate=grain(world*29.);
        base*=.88+.19*aggregate;
        vec3 bump=vec3(dFdx(aggregate),dFdy(aggregate),0.);
        vec3 tangent=normalize(dFdx(world)+vec3(.00001));
        vec3 bitangent=normalize(dFdy(world)+vec3(.00001));
        normal=normalize(normal-.14*(bump.x*tangent+bump.y*bitangent));
        float speck=smoothstep(.71,.9,grain(world*167.));
        base=mix(base,base*.57,speck*.43);
    }
    if(tile==13){
        const float wear=smoothstep(.51,.70,grain(world*87.))*smoothstep(.38,.72,grain(world*11.));
        base=mix(base,vec3(.195,.176,.135),wear*.82);
    }
    if(tile==14){
        vec2 pattern=world.xz*vec2(140.,211.);
        float detail=1.-smoothstep(.30,1.2,max(length(dFdx(pattern)),length(dFdy(pattern))));
        base*=.91+detail*.09*sin(pattern.x+.8*sin(pattern.y));
    }
    float rough=clamp(surface.x+noise*.8,.08,1);
    float metal=surface.y;
    float ambient=clamp(.66+normal.y*.15+normal.z*.1,.36,1);
    float contact=clamp(.74+world.y*.59, .65,1);
    vec3 result=base*light.fill.rgb*ambient*contact;
    // A finite window lights surfaces in sun-shadow with diffuse skylight.
    vec3 toWindow=vec3(-1.74,2.18,-2.48)-world;
    float skyWeight=light.fill.w*(light.eye.w<0. ? 1.12 : 2.5)/(1.+.34*dot(toWindow,toWindow));
    result+=illuminate(normal,view,normalize(toWindow),vec3(.71,.83,1.0)*skyWeight,base,rough,metal);
    // Broad bounce from the sunlit floor and the warm opposite wall.
    result+=base*vec3(.33,.241,.161)*light.fill.w*(.24+.76*max(0.,dot(normal,normalize(vec3(.45,.23,.85)))));

    result+=illuminate(normal,view,ray,light.day.rgb*light.sun.w*visibility(shadowPosition,normal,ray,0),base,rough,metal);
    vec3 lampRay=light.lamp.xyz-world;
    float dist2=dot(lampRay,lampRay);
    float cone=smoothstep(.37,.76,dot(normalize(-lampRay),light.lampAim.xyz));
    result+=illuminate(normal,view,normalize(lampRay),mix(vec3(1,.60,.31),vec3(.91,.95,1.),light.lampAim.w)*light.lamp.w*cone*visibility(light.lampShadow*vec4(world,1),normal,normalize(lampRay),1)/(dist2+.18),base,rough,metal);
    if(light.eye.w>.001){
        vec3 ceilingRay=vec3(.29,3.02,-.48)-world;
        result+=illuminate(normal,view,normalize(ceilingRay),vec3(.91,1.,1.08)*(5.4*light.eye.w)/(dot(ceilingRay,ceilingRay)+.33),base,rough,metal);
    }
    result+=base*surface.z;
    hdr=vec4(result,eyeDistance);
}
