#include "audio.hpp"
#include "score.hpp"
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
    bool initialized{}, previousMute{}, previousMusicMute{};Score music;Foley effects;
    TapePlayback lastTape{};
    std::vector<std::int16_t> narrator;
    double tapeCursor{};
    int lastStep{},lastActionBeat=-1,mazeTurn=-1,shields=-1;
    unsigned lastRequest{};
    bool alarm{};
    std::map<std::string,Clip,std::less<>> bank;
    std::ifstream voiceData;
    Clip speaking{};
    std::deque<Clip> phrases;
    std::string currentLine;
    Tick currentExpiry{}, previousTick{};
    unsigned rng=0x3cba7621u;
    std::uint64_t samples{};
    float noise{},lowNoise{};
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
    void update(const Game& g,bool muted,bool musicMuted,TapePlayback tape);
    ~Output();
};
void Audio::Output::start(const std::filesystem::path& assets) {
    // The baked orientation track is 16-bit, mono, little-endian PCM in a canonical WAV.
    std::ifstream narration(assets/"tutorial.wav",std::ios::binary|std::ios::ate);
    const auto bytes=static_cast<std::streamoff>(narration.tellg());
    if(bytes>44 && (bytes-44)%2==0) {
        narrator.resize((bytes-44)/2);narration.seekg(44);
        if(!narration.read(reinterpret_cast<char*>(narrator.data()),bytes-44)) narrator.clear();
        if constexpr(std::endian::native==std::endian::big) for(auto& v:narrator) {auto u=static_cast<std::uint16_t>(v);v=static_cast<std::int16_t>((u>>8)|(u<<8));}
    }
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
void Audio::Output::update(const Game& g,bool muted,bool musicMuted,TapePlayback tape) {
    const auto& subtitle=g.subtitle();
    const bool discontinuity=g.tick()<previousTick || tape.active!=lastTape.active;
    const bool transport=tape.active && (lastTape.paused!=tape.paused || lastTape.scrubbing!=tape.scrubbing ||
        lastTape.rate!=tape.rate || lastTape.seek!=tape.seek || (tape.seconds<lastTape.seconds && tape.rate>0 && !tape.scrubbing));
    if(discontinuity || transport || muted!=previousMute || musicMuted!=previousMusicMute) {
        clear(stream);speaking={};phrases.clear();currentLine.clear();currentExpiry=0;tapeCursor=tape.seconds;
        if(discontinuity || muted) {effects.reset();lastActionBeat=-1;mazeTurn=-1;}
        if(tape.active && !lastTape.active && !muted) effects.trigger(Sound::Television);
    }
    if(tape.active && lastTape.active && !muted && !transport && !tape.scrubbing && !tape.paused && tape.rate==1) {
        static constexpr std::pair<float,Sound> accents[]={{1,Sound::Television},{16,Sound::Latch},{32,Sound::Switch},{46,Sound::Paper},
            {61,Sound::Dish},{74,Sound::Coins},{92,Sound::Pencil},{108,Sound::Tool},{125,Sound::Fabric},{136,Sound::Bell},
            {152,Sound::Keys},{168,Sound::Step},{182,Sound::Block},{198,Sound::Paper},{217,Sound::Chime}};
        for(auto [at,cue]:accents) if(lastTape.seconds<at && tape.seconds>=at) effects.trigger(cue);
    }
    lastTape=tape;previousTick=g.tick();previousMute=muted;previousMusicMute=musicMuted;
    if(g.events().size()<eventCursor || discontinuity) eventCursor=g.events().size();
    if(!tape.active && (subtitle.id!=currentLine || subtitle.expires!=currentExpiry)) {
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
    std::array<bool,int(Sound::Count)> recent{};
    for(;eventCursor<g.events().size();++eventCursor) {
        const auto& event=g.events()[eventCursor];if(tape.active || muted || event.tick+45<g.tick()) continue;
        auto effect=eventSound(event);
        if(!recent[int(effect)]) {effects.trigger(effect);recent[int(effect)]=true;}
    }
    if(!muted && !tape.active) {
        const int step=int(std::floor(g.visual().step/pi));
        if(step!=lastStep && g.visual().pose==Pose::Walking) effects.trigger(Sound::Step);
        lastStep=step;
        const auto& task=g.current();const int beat=int(task.elapsed/46);
        if(task.request.id && beat && (lastRequest!=task.request.id || beat!=lastActionBeat) && g.visual().pose!=Pose::Walking) {
            auto effect=activitySound(task.request.action);
            if(effect==Sound::Page || effect==Sound::Pencil || effect==Sound::Broom || effect==Sound::Brush || effect==Sound::Stretch || effect==Sound::Tool)
                effects.trigger(effect);
        }
        lastActionBeat=beat;lastRequest=task.request.id;
        const auto& encounter=g.encounters();
        if(encounter.maze && encounter.turn!=mazeTurn) {
            if(mazeTurn>=0 && encounter.shields<shields) effects.trigger(Sound::Block);
            if(g.field().noticed && !alarm) effects.trigger(Sound::Alarm);
            mazeTurn=encounter.turn;shields=encounter.shields;alarm=g.field().noticed;
        } else if(!encounter.maze) {mazeTurn=-1;alarm=false;}
    }
    if(muted && musicMuted) return;
    constexpr int blockSize=736; // 33 ms, with at most two blocks ahead of the device.
    int buffered=queued(stream);
    if(buffered>blockSize*2) return;
    if(!tape.active) music.arrange(g,false,musicMuted);
    const bool playing=tape.active && !tape.paused && !tape.scrubbing;
    const double aligned=tape.seconds+(playing ? double(buffered)/(2*sampleRate)*tape.rate : 0.);
    if(tape.active && std::abs(tapeCursor-aligned)>.095) tapeCursor=aligned;
    // Refill enough for slower render frames while keeping button feedback within a few frames.
    const int blocks=std::clamp(3-buffered/int(2*blockSize),1,3);
    for(int blockIndex=0;blockIndex<blocks;++blockIndex) {
        std::array<std::int16_t,blockSize> block{}, dialogue{};
        for(std::size_t written=0;!tape.active && written<dialogue.size();) {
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
            float effect=effects.sample();
            if(tape.active) {
                sound=muted ? 0 : effect;
                if(playing) {
                    const auto sample=std::int64_t(tapeCursor*sampleRate);
                    if(sample>=0 && sample<std::int64_t(narrator.size())) {
                        const bool normal=tape.rate==1;
                        const float speech=normal && !muted ? narrator[sample]/32768.f : 0;
                        if(!musicMuted) sound+=tutorialMusic(tapeCursor)*(normal ? .9f-.45f*std::min(1.f,std::abs(speech)*5.f) : .22f);
                        sound+=.79f*speech;
                        if(!normal && !muted) {
                            float phase=std::fmod(t*float(5*std::abs(tape.rate)),1.f);
                            float glide=tape.rate<0 ? 1-phase : phase;
                            sound+=.030f*(std::sin(2*pi*(12*phase+(tape.rate<0 ? -4.f : 4.f)*phase*phase))+.55f*noise)*glide;
                        }
                    }
                    tapeCursor+=double(tape.rate)/sampleRate;
                }
            } else {
                sound=muted ? 0.f : sound+effect+.64f*dialogue[i]/32768.f;
                sound+=music.sample()*(dialogue[i]!=0 ? .46f : .9f);
            }
            block[i]=static_cast<std::int16_t>(std::clamp(sound,-1.f,1.f)*32760);
        }
        if(put(stream,block.data(),static_cast<int>(block.size()*sizeof(block[0])))) ++submitted;
    }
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
void Audio::cue(Sound effect) {if(output_) output_->effects.trigger(effect);}
void Audio::update(const Game& game,bool muted,bool musicMuted,TapePlayback tape) {if(output_) output_->update(game,muted,musicMuted,tape);}
}
