// The rail cars of Red Star 13 and Terraflux 6: the track the objects of the map make, the cars that circle on it and
// what they run over. Read from rr_soft.exe (taran.cpp of the original; docs/exploration.md, "Schienenwagen").
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <stdexcept>

#include "assets/text.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kRadius = 500;   // taran_radius
constexpr float kRunOver = 150;  // a robot this close to a moving car is destroyed
constexpr float kJoined = 100;   // two ends this close are one joint
constexpr int kCrush = 12345678;

// The point at t of a piece.
std::array<float, 2> at(const Track& piece, float t) {
    if (!piece.curved)
        return {piece.from[0] + (piece.to[0] - piece.from[0]) * t, piece.from[1] + (piece.to[1] - piece.from[1]) * t};
    // A quarter circle about `from`, from the angle of its turn on.
    const float angle = (128 + 64 * piece.turn + 64 * t) * kPi / 128;
    return {piece.from[0] + kRadius * std::cos(angle), piece.from[1] + kRadius * std::sin(angle)};
}

float apart(const std::array<float, 2>& a, const std::array<float, 2>& b) {
    return std::hypot(a[0] - b[0], a[1] - b[1]);
}

// Whether the cell lies in the rectangle between the ends of the piece or beside it (0x4ede50).
bool beside(const Track& piece, Tile cell) {
    const auto a = at(piece, 0), b = at(piece, 1);
    const auto along = [&](int axis, int c) {
        return std::min(a[axis], b[axis]) < static_cast<float>(c + 2) * kCell - 1 &&
               std::max(a[axis], b[axis]) > static_cast<float>(c - 1) * kCell + 1;
    };
    return along(0, cell.x) && along(1, cell.y);
}

}  // namespace

void World::load_track(const Map& map, const std::vector<uint8_t>& adjust_ini) {
    if (!red_star(13) && !terraflux(6)) return;
    const std::map<std::string, std::string> adjust = ini_values(adjust_ini);
    const auto value = [&](const char* key) {
        const auto found = adjust.find(key);
        if (found == adjust.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
        return real_number(found->second, std::string("adjust.ini: ") + key);
    };
    car_speed_ = value("taran_speed");
    car_min_ = value("a13_taran_min_speed");
    car_max_ = value("a13_taran_max_speed");
    for (const MapObject& object : map.objects) {
        const std::string kind = lower(object.kind);
        if (kind != "tr_tor" && kind != "tor2" && kind != "tr_rite") continue;
        Track piece;
        piece.turn = object.rotation & 3;
        piece.curved = kind == "tr_rite";
        // As every obstacle it is turned about its cell, so a half turn lies to the left of it and three quarters above
        // it (0x45e7e0); the track takes the first cell of what that covers.
        const int cells = kind == "tor2" ? 1 : 4;
        const float x = (object.x - (piece.turn == 2 ? cells - 1 : 0)) * kCell;
        const float y = (object.y - (piece.turn == 3 ? cells - 1 : 0)) * kCell;
        if (piece.curved) {
            // The centre of the quarter circle is a corner of the four by four cells of the curve.
            const float far = 4 * kCell;
            const bool right = piece.turn == 0 || piece.turn == 3, low = piece.turn < 2;
            piece.from = {x + (right ? far : 0), y + (low ? far : 0)};
        } else {
            // A straight piece runs along the row under or the column right of its cell, four cells long or one.
            const float length = cells * kCell, side = kCell + kCell / 2;
            piece.pace = kind == "tor2" ? 4.0f : 1.0f;
            const std::array<float, 2> start = piece.turn & 1 ? std::array{x + side, y} : std::array{x, y + side};
            const std::array<float, 2> end =
                piece.turn & 1 ? std::array{x + side, y + length} : std::array{x + length, y + side};
            piece.from = piece.turn < 2 ? start : end;
            piece.to = piece.turn < 2 ? end : start;
        }
        track_.push_back(piece);
    }
    // The pieces whose ends meet are joined.
    for (int i = 0; i < static_cast<int>(track_.size()); ++i)
        for (int k = 0; k < static_cast<int>(track_.size()); ++k) {
            if (i == k) continue;
            const auto meets = [&](float t) {
                const auto end = at(track_[i], t);
                return apart(end, at(track_[k], 0)) < kJoined || apart(end, at(track_[k], 1)) < kJoined;
            };
            if (meets(1)) track_[i].next = k;
            if (meets(0)) track_[i].previous = k;
        }
    // Where the setup puts the cars: one on each side of the only track (0x4fef10), one on each of three (0x507230).
    const std::vector<Tile> starts = red_star(13) ? std::vector<Tile>{{17, 19}, {35, 19}, {26, 10}, {26, 28}}
                                                  : std::vector<Tile>{{6, 10}, {28, 37}, {37, 2}};
    for (const Tile start : starts) {
        const auto piece = std::find_if(track_.begin(), track_.end(), [&](const Track& p) { return beside(p, start); });
        if (piece == track_.end()) continue;
        Car car;
        car.piece = static_cast<int>(piece - track_.begin());
        place_car(car);
        cars_.push_back(car);
    }
    if (terraflux(6)) return;
    // The floor switches that set the speed of the cars glow like those of the gates.
    for (const Tile plate : {Tile{26, 14}, Tile{26, 24}, Tile{21, 19}, Tile{31, 19}}) plates_.push_back({plate});
}

void World::place_car(Car& car) const {
    const Track& piece = track_[car.piece];
    const auto here = at(piece, car.t);
    car.x = here[0];
    car.y = here[1];
    car.heading = static_cast<int>(64 * piece.turn + 64 + (piece.curved ? 64 * car.t : 0)) & 255;
}

// rr_soft.exe 0x4ee0a0: each car goes on by its speed, on the short pieces four times as far, and runs over whoever is
// near the middle of it.
// ponytail: not the damage to a base within 50, no track passes one.
void World::drive_cars() {
    for (Car& car : cars_) {
        car.t += static_cast<float>(car.way) * car_speed_ * track_[car.piece].pace;
        if (car.t > 1 || car.t < 0) {
            const bool up = car.t > 1;
            const int to = up ? track_[car.piece].next : track_[car.piece].previous;
            if (to < 0) {
                car.t = up ? 1.0f : 0.0f;
                car.way = -car.way;
            } else {
                car.t += up ? -1.0f : 1.0f;
                // Joined the other way round it is run from its other end.
                if ((up ? track_[to].previous : track_[to].next) != car.piece) {
                    car.t = 1 - car.t;
                    car.way = -car.way;
                }
                car.piece = to;
            }
        }
        place_car(car);
        if (car_speed_ <= 1e-6f) continue;
        int hit = -1;
        float best = kRunOver;
        for (size_t i = 0; i < robots_.size(); ++i) {
            const Robot& r = robots_[i];
            const float far = std::hypot(r.x - car.x, r.y - car.y);
            if (!r.dead && far < best) best = far, hit = static_cast<int>(i);
        }
        if (hit >= 0) hurt(hit, kCrush, static_cast<size_t>(-1));
    }
}

}  // namespace rr
