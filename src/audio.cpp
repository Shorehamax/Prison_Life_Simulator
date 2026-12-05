#include "audio.hpp"
#include <bit>
#include <fstream>
#include <iostream>
#include <map>
#include <deque>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace wd {
namespace {
constexpr int sampleRate=22050, sdlVersion=3004002;
constexpr std::uint32_t audioSubsystem=0x10, defaultPlayback=0xffffffffu;
struct AudioSpec { int format, channels, freq; };
struct AudioStream;
using Callback=void(*)(void*,AudioStream*,int,int);
struct Clip { std::size_t sample{},length{}; };
}
struct Audio::Output {
#ifdef _WIN32
    HMODULE library{};
#else
    void* library{};
#endif
    int (*version)(){};
    bool (*init)(std::uint32_t){};
    void (*quit)(std::uint32_t){};
    AudioStream* (*open)(std::uint32_t,const AudioSpec*,Callback,void*){};
    void (*destroy)(AudioStream*){};
    bool (*resume)(AudioStream*){};
    bool (*clear)(AudioStream*){};
    int (*queued)(AudioStream*){};
    bool (*put)(AudioStream*,const void*,int){};
    AudioStream* stream{};
    bool initialized{}, previousMute{};
    std::map<std::string,Clip,std::less<>> bank;
    std::ifstream voiceData;
    Clip speaking{};
    std::deque<Clip> phrases;
    std::string currentLine;
    Tick currentExpiry{}, previousTick{};
    unsigned rng=0x3cba7621u;
    std::uint64_t samples{};
    float noise{}, lowNoise{}, foley{}, ring{}, foleyPhase{}, footPhase{};
    std::size_t eventCursor{};
    unsigned submitted{};

    template<class T> bool function(T& pointer,const char* name) {
#ifdef _WIN32
        pointer=reinterpret_cast<T>(GetProcAddress(library,name));
#else
        pointer=reinterpret_cast<T>(dlsym(library,name));
#endif
        return pointer!=nullptr;
    }
    void start(const std::filesystem::path& assets);
    void update(const Game& g,bool muted);
    ~Output();
};
void Audio::Output::start(const std::filesystem::path& assets) {
    std::ifstream index(assets/"voice.txt");
    voiceData.open(assets/"voice.pcm",std::ios::binary|std::ios::ate);
    int rate{};
    if(!(index>>rate) || rate!=sampleRate || !voiceData) throw std::runtime_error("The voice bank is missing.");
    const auto length=voiceData.tellg();
    if(length<=0 || length%2) throw std::runtime_error("The voice bank has an invalid size.");
    const auto samples=static_cast<std::uintmax_t>(length)/sizeof(std::int16_t);
    std::string key;
    for(Clip c;index>>key>>c.sample>>c.length;) {
        if(!c.length || c.sample>samples || c.length>samples-c.sample || !bank.emplace(key,c).second)
            throw std::runtime_error("Invalid clip in the voice bank.");
    }
#ifdef _WIN32
    library=LoadLibraryW((assets.parent_path()/"SDL3.dll").c_str());
    if(!library) library=LoadLibraryW(L"SDL3.dll");
#else
    library=dlopen((assets.parent_path()/"lib/libSDL3.so.0").c_str(),RTLD_NOW|RTLD_LOCAL);
    if(!library) library=dlopen("libSDL3.so.0",RTLD_NOW|RTLD_LOCAL);
#endif
    if(!library || !function(version,"SDL_GetVersion") || version()!=sdlVersion ||
       !function(init,"SDL_InitSubSystem") || !function(quit,"SDL_QuitSubSystem") ||
       !function(open,"SDL_OpenAudioDeviceStream") || !function(destroy,"SDL_DestroyAudioStream") ||
       !function(resume,"SDL_ResumeAudioStreamDevice") || !function(clear,"SDL_ClearAudioStream") ||
       !function(queued,"SDL_GetAudioStreamQueued") || !function(put,"SDL_PutAudioStreamData"))
        throw std::runtime_error("SDL 3.4.2 audio is unavailable.");
    initialized=init(audioSubsystem);
    constexpr auto format=std::endian::native==std::endian::little ? 0x8010 : 0x9010;
    const AudioSpec spec{format,1,sampleRate};
    if(!initialized || !(stream=open(defaultPlayback,&spec,nullptr,nullptr)) || !resume(stream))
        throw std::runtime_error("No usable audio playback device.");
}
Audio::Output::~Output() {
    if(stream) destroy(stream);
    if(initialized) quit(audioSubsystem);
#ifdef _WIN32
    if(library) FreeLibrary(library);
#else
    if(library) dlclose(library);
#endif
}
void Audio::Output::update(const Game& g,bool muted) {
    const auto& subtitle=g.subtitle();
    if(muted!=previousMute || g.tick()<previousTick) {
        clear(stream); speaking={}; phrases.clear(); foley=0; currentLine.clear(); currentExpiry=0;
    }
    previousTick=g.tick(); previousMute=muted;
    if(g.events().size()<eventCursor) eventCursor=0;
    if(subtitle.id!=currentLine || subtitle.expires!=currentExpiry) {
        currentLine=subtitle.id; currentExpiry=subtitle.expires;
        phrases.clear(); speaking={};
        if(!muted && (g.tick()<currentExpiry || g.phase()==Phase::Released)) {
            std::istringstream parts(currentLine);
            for(std::string key;std::getline(parts,key,'+');) {
                auto found=bank.find(key);
                if(found!=bank.end()) phrases.push_back(found->second);
            }
        }
    }
    for(;eventCursor<g.events().size();++eventCursor) {
        const auto& e=g.events()[eventCursor];
        if(e.tick+3<g.tick()) continue;
        if(e.kind==Kind::CellImproved) {foley=.12f;ring=.39f;foleyPhase=0;}
        if(e.kind==Kind::TapOpened || e.kind==Kind::ToiletFlushed) {foley=.17f;ring=.08f;foleyPhase=0;}
        if(e.kind==Kind::MealServed || e.kind==Kind::MealBite) {foley=.12f;ring=.78f;foleyPhase=0;}
        if(e.kind==Kind::ShirtFetched || e.kind==Kind::ShirtStowed || e.kind==Kind::TowelUsed) {foley=.08f;ring=.05f;foleyPhase=0;}
        if(e.kind==Kind::Arrived || e.kind==Kind::Departed || e.kind==Kind::ShiftDeparture || e.kind==Kind::ShiftReturn) { foley=.31f; ring=.18f; foleyPhase=0; }
        if(e.kind==Kind::Completed && (drinkAction(e.action) || e.action==Action::Meal)) { foley=.18f; ring=.54f; foleyPhase=0; }
        if(e.kind==Kind::Completed && (e.action==Action::WindowOpen || e.action==Action::WindowClose)) {
            foley=.20f; ring=.31f; foleyPhase=0;
        }
    }
    if(muted || queued(stream)>6144) return;
    const float foot=g.visual().step;
    if(g.visual().pose==Pose::Walking && std::floor(foot/pi)>std::floor(footPhase/pi)) {
        foley=.15f; ring=.08f; foleyPhase=0;
    }
    footPhase=foot;
    std::array<std::int16_t,1536> block{}, dialogue{};
    for(std::size_t written=0;written<dialogue.size();) {
        if(!speaking.length) {
            if(phrases.empty()) break;
            speaking=phrases.front();
            phrases.pop_front();
        }
        const auto count=std::min(speaking.length,dialogue.size()-written);
        voiceData.clear();
        voiceData.seekg(static_cast<std::streamoff>(speaking.sample)*sizeof(std::int16_t));
        if(!voiceData.read(reinterpret_cast<char*>(dialogue.data()+written),count*sizeof(std::int16_t))) {
            std::fill(dialogue.begin()+written,dialogue.end(),0);
            speaking={};
            break;
        }
        if constexpr(std::endian::native==std::endian::big) for(std::size_t i=written;i<written+count;++i) {
            const auto sample=static_cast<std::uint16_t>(dialogue[i]);
            dialogue[i]=static_cast<std::int16_t>((sample>>8)|(sample<<8));
        }
        written+=count;
        speaking.sample+=count;
        speaking.length-=count;
    }
    for(std::size_t i=0;i<block.size();++i) {
        rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
        const float white=static_cast<float>(rng&0xffff)/32768.f-1;
        noise+=.043f*(white-noise);
        lowNoise+=.002f*(white-lowNoise);
        const float t=static_cast<float>(samples++%static_cast<std::uint64_t>(sampleRate*64))/sampleRate;
        float sound=(g.windowOpen() ? .11f : .036f)*noise+.14f*lowNoise+.009f*std::sin(2*pi*64*t);
        if(g.radioOn() && (!g.expanded() || g.shift().job==Action::Count)) {
            constexpr std::array<float,8> notes{196,246.94f,293.66f,220,261.63f,196,164.81f,220};
            const float beat=t*2.5f, age=beat-std::floor(beat);
            const float pitch=notes[static_cast<unsigned>(beat)%notes.size()];
            sound+=.035f*std::sin(2*pi*pitch*age*.4f)*smooth(age*11.f)*std::exp(-age*3.9f)+.025f*noise;
        }
        if(g.weather()==Weather::Rain || g.weather()==Weather::Storm) sound+=(g.windowOpen() ? .042f : .020f)*noise+.025f*lowNoise;
        const float water=std::max(g.visual().care.water,g.visual().routine.flow);
        if(water>0) sound+=.075f*water*(white-noise);
        if(foley>.0001f) {
            sound+=foley*(std::sin(foleyPhase)*ring+noise);
            foley*=.9989f; foleyPhase+=.034f+ring*.64f;
        }
        sound+=.64f*dialogue[i]/32768.f;
        block[i]=static_cast<std::int16_t>(std::clamp(sound,-1.f,1.f)*32760);
    }
    if(put(stream,block.data(),static_cast<int>(block.size()*sizeof(block[0])))) ++submitted;
}
Audio::Audio(const std::filesystem::path& assets) {
    try {
        auto output=std::make_unique<Output>();
        output->start(assets);
        output_=std::move(output);
        std::cout<<"Audio: SDL 3.4.2 playback device opened.\n";
    } catch(const std::exception& e) { std::cerr<<"Audio: "<<e.what()<<" Subtitles remain available.\n"; }
}
Audio::~Audio()=default;
bool Audio::available() const { return static_cast<bool>(output_); }
unsigned Audio::submittedBlocks() const { return output_ ? output_->submitted : 0; }
void Audio::update(const Game& game,bool muted) { if(output_) output_->update(game,muted); }
}
