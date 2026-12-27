#include "assets/map.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

#include "assets/text.h"

namespace rr {
namespace {

constexpr size_t kCellBytes = 9;
constexpr uint32_t kMinSide = 2, kMaxSide = 512;  // the largest map of the game has 100 cells
constexpr uint8_t kDeepest = 4;                   // height step
constexpr int kMaxOutside = 100;                  // cells an obstacle may lie off the map; those of the game lie one

void need(bool ok, const std::string& what) {
    if (!ok) throw std::runtime_error(what);
}

int number(const std::string& field, const std::string& where) {
    char* end = nullptr;
    const long value = std::strtol(field.c_str(), &end, 10);
    need(!field.empty() && *end == 0, where + ": not a number: " + field);
    if (value < -kLargestWhole || value > kLargestWhole) refuse_number(where);
    return static_cast<int>(value);
}

}  // namespace

std::vector<std::string> map_names(const PakSet& paks) {
    std::vector<std::string> names;
    // Only maps/<name>/<name>.bf: maps/a-10/a-09/ is a copy the game ships by mistake.
    for (const std::string& entry : paks.names()) {
        if (entry.rfind("maps/", 0) != 0) continue;
        const std::string name = entry.substr(5, entry.find('/', 5) - 5);
        if (entry == "maps/" + name + "/" + name + ".bf") names.push_back(name);
    }
    return names;
}

Battlefield load_battlefield(const PakSet& paks, const std::string& name) {
    const std::string base = "maps/" + name + "/" + name;
    const std::vector<uint8_t> bf = paks.read(base + ".bf");
    const auto u32 = [&](size_t at) {
        return static_cast<uint32_t>(bf[at] | bf[at + 1] << 8 | bf[at + 2] << 16) | static_cast<uint32_t>(bf[at + 3])
                                                                                        << 24;
    };
    need(bf.size() >= 8 && u32(0) >= kMinSide && u32(4) >= kMinSide && u32(0) <= kMaxSide && u32(4) <= kMaxSide &&
             bf.size() == 8 + static_cast<size_t>(u32(0)) * u32(4) * kCellBytes,
         base + ".bf: bad size");

    Battlefield field;
    field.width = static_cast<int>(u32(0));
    field.height = static_cast<int>(u32(4));
    field.textures = text_lines(paks.read(base + ".dct"));
    field.cells.resize(static_cast<size_t>(field.width) * field.height);
    for (size_t i = 0; i < field.cells.size(); ++i) {
        const uint8_t* bytes = bf.data() + 8 + i * kCellBytes;
        Cell& cell = field.cells[i];
        cell.texture = static_cast<uint16_t>(bytes[0] | bytes[1] << 8);
        cell.liquid = static_cast<uint16_t>(bytes[2] | bytes[3] << 8);
        cell.turn = bytes[4];
        cell.liquid_turn = bytes[5];
        cell.level = bytes[6];
        cell.jitter = {bytes[7], bytes[8]};
        need(cell.level <= kDeepest, base + ".bf: height step out of range");
        need(cell.texture < field.textures.size(), base + ".bf: texture index out of range");
        need(cell.liquid == kNoTexture || cell.liquid < field.textures.size(), base + ".bf: liquid index out of range");
    }
    return field;
}

Map load_map(const PakSet& paks, const std::string& name) {
    const std::string base = "maps/" + name + "/" + name;
    Map map;
    map.field = load_battlefield(paks, name);
    // One bit per cell of a grid of 128 x 128, row by row.
    map.diagonals = paks.read(base + ".flp");
    need(map.diagonals.size() == 128 * 128 / 8, base + ".flp: bad size");

    const auto near = [&map](int x, int y) {
        return x >= -kMaxOutside && y >= -kMaxOutside && x < map.field.width + kMaxOutside &&
               y < map.field.height + kMaxOutside;
    };
    for (const std::string& line : text_lines(paks.read(base + ".map"))) {
        const std::vector<std::string> f = split(line, ',');
        const std::string where = base + ".map";
        need(f.size() == 5, where + ": " + line);
        map.objects.push_back(
            {f[0], number(f[1], where), number(f[2], where), number(f[3], where), number(f[4], where)});
        const MapObject& object = map.objects.back();
        need(near(object.x, object.y), where + ": off the map: " + line);
        need(object.flags >= 0 && object.flags <= kDeepest, where + ": height step out of range: " + line);
    }

    int lights = -1;
    for (const std::string& line : text_lines(paks.read(base + ".lts"))) {
        if (std::sscanf(line.c_str(), "LightNo=%d", &lights) == 1) continue;
        Light l{};
        need(std::sscanf(line.c_str(), "x=%f y=%f z=%f r=%f g=%f b=%f intensity=%f range=%f shadow=%d", &l.x, &l.y,
                         &l.z, &l.r, &l.g, &l.b, &l.intensity, &l.range, &l.shadow) == 9,
             base + ".lts: " + line);
        for (const float value : {l.x, l.y, l.z, l.r, l.g, l.b, l.intensity, l.range})
            if (!(std::fabs(value) <= kLargestReal)) refuse_number(base + ".lts: " + line);
        map.lights.push_back(l);
    }
    need(lights == static_cast<int>(map.lights.size()), base + ".lts: LightNo does not match");

    MapSettings& s = map.settings;
    for (const std::string& line : text_lines(paks.read(base + ".ini"))) {
        const std::vector<std::string> f = split(line, '=');
        if (f.size() != 2) continue;  // the section
        const std::string where = base + ".ini: " + line;
        const float value = real_number(f[1], where);
        if (f[0] == "lightX")
            s.light_x = value;
        else if (f[0] == "lightY")
            s.light_y = value;
        else if (f[0] == "lightZ")
            s.light_z = value;
        else if (f[0] == "shadow_level")
            s.shadow_level = whole_part(value, where);
        else if (f[0] == "battlefieldAmbient")
            s.ground_ambient = value;
        else if (f[0] == "obstacleAmbient")
            s.object_ambient = value;
        else if (f[0] == "fogScale")
            s.fog_scale = value;
        else if (f[0] == "fogColor")
            s.fog_color = whole_part(value, where);
    }

    for (const std::string& line : text_lines(paks.read(base + ".trg"))) {
        Trigger t{};
        char kind[32] = {};
        need(std::sscanf(line.c_str(), "pos:(%d,%d) obst_pos:(%d,%d) type: %d name: %31s", &t.x, &t.y, &t.obstacle_x,
                         &t.obstacle_y, &t.type, kind) == 6,
             base + ".trg: " + line);
        need(near(t.x, t.y) && near(t.obstacle_x, t.obstacle_y), base + ".trg: off the map: " + line);
        t.name = kind;
        map.triggers.push_back(t);
    }

    const std::vector<std::string> robots = text_lines(paks.read(base + ".ir"));
    need(!robots.empty() && number(robots[0], base + ".ir") == static_cast<int>(robots.size()) - 1,
         base + ".ir: bad count");
    for (size_t i = 1; i < robots.size(); ++i) {
        StartRobot r{};
        need(std::sscanf(robots[i].c_str(), "%d %d %d %d %d %d", &r[0], &r[1], &r[2], &r[3], &r[4], &r[5]) == 6,
             base + ".ir: " + robots[i]);
        need(r[0] >= 0 && r[0] < map.field.width && r[1] >= 0 && r[1] < map.field.height,
             base + ".ir: off the map: " + robots[i]);
        map.robots.push_back(r);
    }
    return map;
}

std::vector<Base> parse_lgd(const std::vector<uint8_t>& data) {
    constexpr size_t kBaseRecord = 0x8c;
    if (data.size() < kBases * kBaseRecord) throw std::runtime_error(".lgd: too short");
    std::vector<Base> bases(kBases);
    for (int i = 0; i < kBases; ++i) {
        const uint8_t* record = data.data() + i * kBaseRecord;
        bases[i].state = record[0];
        std::memcpy(&bases[i].x, record + 0x0c, 3 * sizeof(float));
        std::memcpy(&bases[i].rings, record + 0x28, sizeof(int32_t));
        for (const float place : {bases[i].x, bases[i].y, bases[i].z})
            if (!(std::fabs(place) <= static_cast<float>(kLargestWhole))) refuse_number(".lgd: place of a base");
    }
    return bases;
}

std::map<std::string, ObstacleClass> load_obstacle_classes(const PakSet& paks) {
    std::map<std::string, ObstacleClass> classes;
    for (const std::string& line : text_lines(paks.read("obstcls.dat"))) {
        const std::vector<std::string> f = split(line, ',');
        need(f.size() == 4 || f.size() == 5, "obstcls.dat: " + line);
        classes[lower(f[0])] = {f[1], number(f[2], "obstcls.dat"), number(f[3], "obstcls.dat"),
                                f.size() == 5 ? f[4] : std::string()};
    }
    ObstacleClass* section = nullptr;
    ObstacleSound* sound = nullptr;
    for (const std::string& line : text_lines(paks.read("obstcls.ini"))) {
        if (line.size() > 2 && line.front() == '[' && line.back() == ']') {
            const std::string name = lower(line.substr(1, line.size() - 2));
            const auto found = classes.find(name);
            section = found == classes.end() ? nullptr : &found->second;
            sound = section ? &section->sound : nullptr;
            // The part of an animated class that rests has a section of its own, only for its sound.
            for (auto& [kind, c] : classes)
                if (!section && lower(c.still) == name) sound = &c.still_sound;
        } else if (sound) {
            const std::vector<std::string> f = split(line, '=');
            if (f.size() != 2) continue;
            const std::string where = "obstcls.ini: " + line;
            const float value = real_number(f[1], where);
            // Some lines end in blanks, so no whole line is compared.
            const std::string key = lower(f[0]);
            if (key == "sound") sound->number = whole_part(value, where);
            if (key == "soundstartframe") sound->start = whole_part(value, where);
            if (key == "soundframecnt") sound->every = whole_part(value, where);
            if (key == "soundattenuation") sound->volume = whole_part(value, where);
            if (!section) continue;
            if (key == "lightmult") section->light_mult = value;
            if (key == "angle") section->angle = whole_part(value, where);
            if (key == "level") section->level = value;
            if (key == "loadscale") section->scale = value;
            if (key == "centerx") section->center_x = value;
            if (key == "centery") section->center_y = value;
            if (key == "lightlevel") section->light_level = value;
            if (key == "ambient") section->ambient = value != 0;
            if (key == "active") section->switched = value != 0;
            if (key == "frame1") section->shut_frame = whole_part(value, where);
            if (key == "frame2") section->open_frame = whole_part(value, where);
            for (int turn = 0; turn < 4; ++turn) {
                if (key == "disp_x_" + std::to_string(turn)) section->place[turn][0] = value;
                if (key == "disp_y_" + std::to_string(turn)) section->place[turn][1] = value;
            }
        }
    }
    return classes;
}

}  // namespace rr
