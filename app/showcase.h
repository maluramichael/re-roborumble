// The campaign played by the autopilot of the tests (pilot/pilot.h) and recorded: 1920x1080 drawn by the engine,
// unseen and without a sound device, the current step at the top right. ffmpeg comes from PATH.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets/font.h"
#include "assets/pak.h"
#include "game/game.h"
#include "gfx/image.h"
#include "gfx/renderer.h"
#include "pilot/pilot.h"
#include "platform/mixer.h"
#include "re/video_recorder.h"

namespace rr {

struct Showcase {
    std::wstring video;    // the .mp4 to write
    double speed = 1;      // 1 or more: how much faster the video runs than the game
    bool music = true;     // false: no background music; the films, whose sound has music in it, then run silently
    bool d3d9 = true;      // draw with Direct3D 9 into a window nobody sees; else, or without a device, in software
    int stop_after = 0;    // pictures of the video, 0: the whole campaign
    int read_frames = 90;  // of the game, that a dialog stays after a click
};

// What the pilot plays, taken down as a video. paks and renderer outlive it; throws std::runtime_error.
class Recording {
public:
    struct Enough {};  // thrown out of the watch once stop_after pictures are taken

    Recording(const PakSet& paks, Renderer& renderer, const Showcase& showcase);
    // For the pilot: takes a picture and its sound after the frames of the game.
    pilot::Watch watch();
    // The last picture stays for `seconds`.
    void hold(int seconds);
    void finish();
    bool failed() const { return failed_; }  // the pilot found something else than it expected

private:
    void frame(Game& game);
    void step(const std::string& text);
    void picture();
    void note(const std::string& text) const;
    const std::vector<uint8_t>* sample(const std::string& name);

    const PakSet& paks_;
    Renderer& renderer_;
    Showcase showcase_;
    Font font_;
    Mixer mixer_;
    re::VideoRecorder recorder_;
    re::VideoPacer pacer_;
    Image image_, caption_;
    std::map<std::string, std::vector<uint8_t>> samples_;
    std::vector<std::string> sounds_;  // asked for since the last picture
    std::vector<int16_t> sound_;
    bool failed_ = false;
    bool unseen_ = false;  // the pilot rehearses
};

// The whole run with the data in `pak_folder`, on saved games of its own beside the video. 0 if the campaign was won
// or the pictures asked for were taken.
int record_showcase(const std::wstring& pak_folder, const Showcase& showcase);

}  // namespace rr
