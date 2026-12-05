#pragma once
#include "sim.hpp"
namespace wd {
class Audio {
public:
    explicit Audio(const std::filesystem::path& assets);
    ~Audio();
    Audio(const Audio&)=delete;
    Audio& operator=(const Audio&)=delete;
    bool available() const;
    unsigned submittedBlocks() const;
    void update(const Game& game,bool muted);
private:
    struct Output;
    std::unique_ptr<Output> output_;
};
}
