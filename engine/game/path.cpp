// The path finder of the original (npath.cpp), written anew: a best-first search from both ends over eight directions,
// the two half ways read back over the step counts, and zigzags straightened. The order of the directions and of
// equal entries in the queues decides between ways of the same length, so both are kept. The kangaroo and the
// teleporter have their own copies of it in the original, which add eight jumps of two and three cells.
#include <algorithm>
#include <cstdlib>

#include "game/grid.h"

namespace rr {
namespace {

// rr_soft.exe 0x530cb0 (kangaroo) and 0x530d30 (teleporter): the first eight are the steps, the rest the jumps.
constexpr Tile kDirections[16] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}, {-1, -1}, {-1, 1}, {1, -1}, {1, 1},
                                  {0, -2}, {0, 2}, {-2, 0}, {2, 0}, {0, -3},  {0, 3},  {-3, 0}, {3, 0}};
constexpr int kStartSide = 1, kGoalSide = 2;
constexpr int kQueueLimit = 2000;

struct Entry {
    Tile cell;
    int f;
};

// The binary heap of the original: the lowest f first.
class Queue {
public:
    bool empty() const { return count_ == 0; }

    void push(Tile cell, int f) {
        if (count_ + 1 >= kQueueLimit) return;
        int i = ++count_;
        for (; i > 1 && f < entries_[i / 2].f; i /= 2) entries_[i] = entries_[i / 2];
        entries_[i] = {cell, f};
    }

    Tile pop() {
        const Tile top = entries_[1].cell;
        const Entry last = entries_[count_--];
        int i = 1;
        while (i <= count_ / 2) {
            int child = 2 * i;
            if (child < count_ && entries_[child + 1].f <= entries_[child].f) ++child;
            if (last.f <= entries_[child].f) break;
            entries_[i] = entries_[child];
            i = child;
        }
        entries_[i] = last;
        return top;
    }

private:
    Entry entries_[kQueueLimit];
    int count_ = 0;
};

struct Search {
    const Grid& grid;
    const uint32_t mask;
    const Reach reach;
    const Tile start, goal;
    const int directions;
    std::vector<int> steps;
    std::vector<uint8_t> side, way;

    Search(const Grid& g, uint32_t m, Reach r, Tile from, Tile to)
        : grid(g),
          mask(m),
          reach(r),
          start(from),
          goal(to),
          directions(r == Reach::kWalk ? 8 : 16),
          steps(g.flags.size()),
          side(g.flags.size()),
          way(g.flags.size()) {}

    int at(Tile t) const { return t.y * grid.width + t.x; }

    // A diagonal step must not cut through the cells at its sides.
    bool corners(Tile a, Tile b) const {
        return a.x == b.x || a.y == b.y || (grid.passes({a.x, b.y}, mask) && grid.passes({b.x, a.y}, mask));
    }

    static bool near(Tile a, Tile b) { return std::abs(a.x - b.x) < 2 && std::abs(a.y - b.y) < 2; }

    // The line of a jump: the kangaroo is stopped by a tall wall between the cells, the teleporter by nothing.
    bool line(Tile a, Tile b) const { return reach == Reach::kTeleport || near(a, b) || !wall_between(grid, a, b); }

    // Whether the way from `a` to the free cell `b` is open: a step must not cut a corner. The kangaroo has to stand
    // on a cell it jumps from, but the teleporter does not.
    bool can(Tile a, Tile b) const {
        if (!grid.free(b, mask) || !corners(a, b) || !line(a, b)) return false;
        return reach != Reach::kHop || near(a, b) || grid.free(a, mask);
    }

    // Marks the cells from `from` back to the end of one side, always the neighbour with the fewest steps.
    bool back(Tile from, Tile end, int of) {
        for (Tile cur = from;;) {
            way[at(cur)] = 1;
            if (cur == end) return true;
            Tile next = cur;
            for (const bool strict : {true, false}) {
                int best = steps[at(cur)];
                for (int i = 0; i < directions; ++i) {
                    const Tile m{cur.x + kDirections[i].x, cur.y + kDirections[i].y};
                    if (!grid.inside(m) || side[at(m)] != of || steps[at(m)] >= best) continue;
                    if (strict && !(grid.free(cur, mask) && corners(cur, m) && line(cur, m) &&
                                    (near(cur, m) || grid.free(m, mask))))
                        continue;
                    next = m;
                    best = steps[at(m)];
                }
                if (next != cur) break;
            }
            if (next == cur) return false;
            cur = next;
        }
    }

    // Walks the marked cells from the goal to the start and tries each branch.
    bool follow(Tile cur, std::vector<Tile>& route) {
        const size_t length = route.size();
        for (;;) {
            route.push_back(cur);
            way[at(cur)] = 0;
            if (cur == start) return true;
            std::vector<Tile> next;
            for (int i = 0; i < directions; ++i) {
                const Tile n{cur.x + kDirections[i].x, cur.y + kDirections[i].y};
                if (grid.inside(n) && way[at(n)] && corners(cur, n) && line(cur, n) &&
                    (grid.free(n, mask) || grid.free(cur, mask)))
                    next.push_back(n);
            }
            if (next.size() == 1) {
                cur = next.front();
                continue;
            }
            for (const Tile chosen : next) {
                for (const Tile other : next) way[at(other)] = 0;
                way[at(chosen)] = 1;
                if (follow(chosen, route)) return true;
            }
            if (next.empty())
                for (size_t i = length; i < route.size(); ++i) way[at(route[i])] = 1;
            route.resize(length);
            return false;
        }
    }

    // The two searches met: `cur` of `of` has `n` of the other side as neighbour.
    std::vector<Tile> join(Tile cur, Tile n, int of) {
        const int other = of == kStartSide ? kGoalSide : kStartSide;
        const bool far = back(n, other == kGoalSide ? goal : start, other);
        steps[at(n)] = steps[at(cur)] + 1;
        side[at(n)] = static_cast<uint8_t>(of);
        const bool near = far && back(n, of == kStartSide ? start : goal, of);
        std::vector<Tile> route;
        // The original goes on from the goal's side even if the second way back fails.
        if ((of != kGoalSide && !near) || !follow(goal, route)) return straight_line(grid, start, goal);
        return route;
    }

    std::vector<Tile> run() {
        Queue queues[2];
        const int estimate = std::abs(goal.x - start.x) + std::abs(goal.y - start.y);
        side[at(start)] = kStartSide;
        side[at(goal)] = kGoalSide;
        queues[0].push(start, estimate);
        queues[1].push(goal, estimate);
        while (!queues[0].empty() && !queues[1].empty()) {
            for (const int of : {kStartSide, kGoalSide}) {
                Queue& queue = queues[of - 1];
                const Tile cur = queue.pop();
                // A cell on the border is dropped and the turn starts again at the start's side.
                if (cur.x < 1 || cur.y < 1 || cur.x >= grid.width - 1 || cur.y >= grid.height - 1) break;
                const Tile aim = of == kStartSide ? goal : start;
                for (int i = 0; i < directions; ++i) {
                    const Tile n{cur.x + kDirections[i].x, cur.y + kDirections[i].y};
                    if (!grid.inside(n) || !can(cur, n)) continue;
                    if (side[at(n)] != 0 && side[at(n)] != of) return join(cur, n, of);
                    if (side[at(n)] == of && steps[at(cur)] + 1 >= steps[at(n)]) continue;
                    side[at(n)] = static_cast<uint8_t>(of);
                    steps[at(n)] = steps[at(cur)] + 1;
                    queue.push(n, std::abs(aim.x - n.x) + std::abs(aim.y - n.y) + steps[at(n)]);
                }
            }
        }
        return {};
    }
};

// Where the outer two of three cells share a line and the middle one leaves it, the middle one moves onto it. The
// jumpers do so only if both of their new moves are open.
void straighten(const Search& search, std::vector<Tile>& route) {
    const Grid& grid = search.grid;
    const uint32_t mask = search.mask;
    for (size_t i = 0; i + 2 < route.size(); ++i) {
        const Tile a = route[i], b = route[i + 1], c = route[i + 2];
        Tile n{-1, -1};
        if (a.x == c.x && a.x != b.x) n = {a.x, b.y};
        if (a.y == c.y && a.y != b.y) n = {b.x, a.y};
        if (n.x < 0 || !grid.free(n, mask) || !grid.free(a, mask)) continue;
        if (search.reach == Reach::kWalk || (search.can(a, n) && search.can(n, c))) route[i + 1] = n;
    }
}

}  // namespace

// Bresenham as in the original. It asks for taken cells only: water or acid on the line stops the robot when it
// gets there.
std::vector<Tile> straight_line(const Grid& grid, Tile from, Tile to) {
    const int dx = std::abs(to.x - from.x), dy = std::abs(to.y - from.y);
    const int major = std::max(dx, dy), minor = std::min(dx, dy);
    const int sx = to.x < from.x ? -1 : 1, sy = to.y < from.y ? -1 : 1;
    std::vector<Tile> line;
    Tile at = from;
    for (int i = 0, error = 2 * minor - major; i <= major && (grid.at(at) & kTaken) == 0; ++i) {
        line.push_back(at);
        const bool both = error >= 0;
        error += 2 * (both ? minor - major : minor);
        if (both || dy <= dx) at.x += sx;
        if (both || dy > dx) at.y += sy;
    }
    std::reverse(line.begin(), line.end());
    return line;
}

bool wall_between(const Grid& grid, Tile from, Tile to) {
    // The jumps run along one axis; a line that does not has no cells between.
    if (from.x != to.x && from.y != to.y) return false;
    const int dx = (to.x > from.x) - (to.x < from.x), dy = (to.y > from.y) - (to.y < from.y);
    for (Tile t{from.x + dx, from.y + dy}; t != to; t = {t.x + dx, t.y + dy})
        if (grid.inside(t) && (grid.at(t) & kTall) != 0) return true;
    return false;
}

std::vector<Tile> find_path(const Grid& grid, uint32_t mask, Tile from, Tile to, Reach reach) {
    if (from == to) return {to};
    Search search(grid, mask, reach, from, to);
    std::vector<Tile> route = search.run();
    straighten(search, route);
    return route;
}

}  // namespace rr
