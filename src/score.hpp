#pragma once
#include "sim.hpp"
namespace wd {
// Original four-voice scores, performed at the playback stream's native sample rate.
class Score {
public:
    void arrange(const Game& game,bool tutorial,bool quiet);
    float sample();
private:
    struct Player {
        int key=-1,bpm=82,bar{},step=-1;
        unsigned frame{};
        std::array<float,4> phase{},increment{},decay{},envelope{};
        void start(int cue);
        float play();
    };
    Player current_,previous_;
    unsigned long long played_{};
    float cross_=1,volume_{},target_{};
    int setting_=-1;unsigned passage_{};
};
}
