// The recording of the autopilot run: the switches, the mixer without a device, and videos checked with ffprobe.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "options.h"
#include "pilot/pilot.h"
#include "platform/files.h"
#include "platform/mixer.h"
#include "re/test.h"
#include "showcase.h"
#include "support.h"

using re::test::check;

namespace {

// What a command prints, both streams.
std::string output_of(const std::string& command) {
#ifdef _WIN32
    FILE* pipe = _popen((command + " 2>&1").c_str(), "r");
#else
    FILE* pipe = popen((command + " 2>&1").c_str(), "r");
#endif
    std::string out;
    if (!pipe) return out;
    char buffer[512];
    while (std::fgets(buffer, sizeof(buffer), pipe)) out += buffer;
#ifdef _WIN32
    _pclose(pipe);
#else
    pclose(pipe);
#endif
    return out;
}

bool has_ffmpeg() {
    const bool there = output_of("ffmpeg -version").find("ffmpeg version") != std::string::npos;
    if (!there) std::printf("  skipped: no ffmpeg in PATH\n");
    return there;
}

// The loudest sample of the sound of a video in dB, -91 for silence.
double loudest(const std::wstring& video) {
    const std::string out =
        output_of("ffmpeg -hide_banner -nostats -i \"" + rr::narrow(video) + "\" -vn -af volumedetect -f null -");
    const size_t at = out.find("max_volume: ");
    check(at != std::string::npos, "the sound was measured: " + out);
    return at == std::string::npos ? -100 : std::atof(out.c_str() + at + 12);
}

struct Outcome {
    int ticks = 0, losses = 0, outcome = 0, level = 0;
    bool operator==(const Outcome& o) const {
        return ticks == o.ticks && losses == o.losses && outcome == o.outcome && level == o.level;
    }
    std::string text() const {
        return std::to_string(ticks) + " ticks, " + std::to_string(losses) + " lost, outcome " +
               std::to_string(outcome) + ", level " + std::to_string(level);
    }
};

// Mission 1 by the pilot, watched by `watch`.
Outcome first_mission(const rr::PakSet& paks, rr::Renderer& renderer, const rr::pilot::Watch& watch) {
    const std::wstring saves = rr::test::temp_folder(L"rr-showcase-saves");
    rr::Game game(paks, renderer, saves);
    rr::pilot::Player player{game, renderer, {}, watch};
    check(rr::pilot::win_first_mission(player), "mission 1 is won");
    const rr::World& world = *game.mission()->world();
    return {world.ticks(), world.losses(), static_cast<int>(world.outcome()), game.menu().level()};
}

}  // namespace

RE_TEST(showcase_switches) {
    rr::Options options;
    check(options.speed == 1 && !options.no_music && options.record.empty(), "off without switches");
    check(rr::parse_options({L"-showcase-record", L"a.mp4", L"-showcase-speed", L"2.5", L"-showcase-nomusic"}, options)
              .empty(),
          "parses");
    check(options.record == L"a.mp4" && options.speed == 2.5 && options.no_music && options.background,
          "the recording runs unseen");
    check(!rr::parse_options({L"-showcase-speed", L"0.5"}, options).empty(), "not slower than the game");
    check(!rr::parse_options({L"-showcase-speed", L"fast"}, options).empty(), "a number");
    check(!rr::parse_options({L"-showcase-record"}, options).empty(), "a file");
}

RE_TEST(showcase_mixer) {
    // 8 bit mono at half the rate of the mixer: four samples make eight pairs.
    const std::string header("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x64\0\0\0\x64\0\0\0\x01\0\x08\0data", 40);
    std::string bytes = header + std::string("\x04\0\0\0", 4) + "\xC0\xC0\xC0\xC0";  // 64 above the middle
    const std::vector<uint8_t> wav(bytes.begin(), bytes.end());
    rr::Mixer mixer(200);
    int16_t out[20] = {};
    check(mixer.play(wav), "a wave file");
    mixer.render(out, 10);
    check(out[0] == 8192 && out[1] == 8192 && out[15] == 8192 && out[16] == 0 && out[19] == 0,
          "half of 64 * 256 on both sides for the length of the sample, then silence");
    mixer.ambient(&wav);
    mixer.render(out, 10);
    check(out[0] == 8192 && out[19] == 8192, "the loop goes on");
    mixer.ambient(nullptr);
    mixer.film(wav);
    mixer.film({});
    mixer.render(out, 10);
    check(out[0] == 0, "an empty film sound stops the one before");
    for (int i = 0; i < 20; ++i) mixer.play(wav);
    mixer.render(out, 10);
    check(out[0] == 32767, "eight voices at most, clipped");
}

// The pictures and the sounds taken along change nothing: the same mission ends the same way.
RE_TEST_DATA(showcase_recording_ends_like_the_unrecorded_run) {
    if (!has_ffmpeg()) return;
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);

    rr::Showcase showcase;
    showcase.video = rr::test::temp_folder(L"rr-showcase") + L"/mission1.mp4";
    showcase.speed = 16;
    rr::pilot::Watch plain;
    plain.read = showcase.read_frames;
    const Outcome without = first_mission(paks, *renderer, plain);

    rr::Recording recording(paks, *renderer, showcase);
    const Outcome with = first_mission(paks, *renderer, recording.watch());
    recording.finish();
    check(with == without, "recorded: " + with.text() + "; without: " + without.text());
    check(!recording.failed(), "as planned");
    check(loudest(showcase.video) > -30, "the fight is heard");
}

// The films carry their music in their sound: without music they run silently.
RE_TEST_DATA(showcase_without_music_the_films_are_silent) {
    if (!has_ffmpeg()) return;
    const std::wstring data = rr::find_pak_folder(rr::test::widen(game_dir));
    const std::wstring films = data + L"/../PAK2";
    if (!rr::file_exists(films + L"/topware.avi")) return;
    const rr::PakSet paks(data);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    for (const bool music : {true, false}) {
        rr::Showcase showcase;
        showcase.video = rr::test::temp_folder(L"rr-showcase") + (music ? L"/films.mp4" : L"/films-nomusic.mp4");
        showcase.music = music;
        rr::Recording recording(paks, *renderer, showcase);
        const rr::pilot::Watch watch = recording.watch();
        rr::Game game(paks, *renderer, rr::test::temp_folder(L"rr-showcase-saves"), films);
        rr::pilot::Player player{game, *renderer, {}, watch};
        player.frames(8 * rr::kFramesPerSecond);
        recording.finish();
        const double volume = loudest(showcase.video);
        check(music ? volume > -30 : volume < -80,
              std::string(music ? "with" : "without") + " music: " + std::to_string(volume) + " dB");
    }
}

// The program itself: a short recording of the start of the campaign has the picture and the tags of the handbook.
RE_TEST_DATA(showcase_the_program_records) {
    if (!has_ffmpeg()) return;
    const std::wstring video = rr::test::temp_folder(L"rr-showcase-exe") + L"/start.mp4";
    rr::test::remove_file(video);
    const int code = rr::test::run_game(
        {L"-data", rr::test::widen(game_dir), L"-showcase-record", video, L"-showcase-nomusic", L"-quit", L"900"});
    check(code == 0, "ends with 0, got " + std::to_string(code));
    const std::string out = output_of(
        "ffprobe -v error -count_frames -show_entries stream=codec_type,width,height,r_frame_rate,color_space,"
        "color_primaries,color_transfer,nb_read_frames -of default=noprint_wrappers=1 \"" +
        rr::narrow(video) + "\"");
    for (const char* wanted :
         {"width=1920", "height=1080", "r_frame_rate=60/1", "color_space=bt709", "color_primaries=bt709",
          "color_transfer=bt709", "nb_read_frames=900", "codec_type=audio"})
        check(out.find(wanted) != std::string::npos, std::string(wanted) + " in: " + out);
    check(loudest(video) > -30, "the clicks of the menu are heard");
    check(!rr::file_exists(video + L".saves"), "its saved games are gone");
}
