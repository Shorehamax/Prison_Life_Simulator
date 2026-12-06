#pragma once
#include "foley.hpp"
namespace wd {
struct TapePlayback {bool active{},paused{},scrubbing{};int rate=1;float seconds{};unsigned seek{};};
class Audio {
public:
    explicit Audio(const std::filesystem::path& assets);
    ~Audio();
    Audio(const Audio&)=delete;
    Audio& operator=(const Audio&)=delete;
    bool available() const;
    unsigned submittedBlocks() const;
    void cue(Sound effect);
    void update(const Game& game,bool muted,bool musicMuted=false,TapePlayback tape={});
private:
    struct Output;
    std::unique_ptr<Output> output_;
};
}
