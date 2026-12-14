#pragma once
// Archery contest + the throwing mini-game: points by distance from the target's centre.
#include <cmath>
#include "rng.h"

namespace casino::archery {
// ArcheryTarget01 face: radius about 45 units, centre about 65 above the target's origin (check in game, set in the ini)
struct Target { float cx, cy, cz; float rotZ /*radians*/; float faceRadius = 45.0f; float centreHeight = 65.0f; };
// Points 10 (centre ring) .. 1 (edge), 0 = miss. hit = world position of the arrow's impact.
inline int Score(const Target& t, float hx, float hy, float hz) {
    // into the target's frame: only the sideways offset (local x) and the height count
    float dx = hx - t.cx, dy = hy - t.cy;
    float lx = dx * std::cos(t.rotZ) - dy * std::sin(t.rotZ);
    float lz = hz - (t.cz + t.centreHeight);
    float d = std::sqrt(lx * lx + lz * lz);
    if (d > t.faceRadius) return 0;
    int pts = 10 - static_cast<int>(d / (t.faceRadius / 10.0f));
    return pts < 1 ? 1 : pts;
}
// The throwing mini-game: a marker sweeps 0..1..0; the player stops it. 0.5 is perfect.
// Returns the offset from the centre as a fraction of the face radius (0 = bullseye, >1 = miss), with a little
// random spread that shrinks with skill (0..100: One-handed for knives/axes).
inline float ThrowOffset(float marker, int skill, Rng& rng) {
    float aim = std::fabs(marker - 0.5f) * 2.4f;                       // 0 .. 1.2
    float spread = 0.35f * (1.0f - static_cast<float>(skill) / 140.0f);
    return std::fabs(aim + static_cast<float>(rng.unit() * 2.0 - 1.0) * spread);
}
inline int ScoreFromOffset(float off) { return off > 1.0f ? 0 : (off <= 0.1f ? 10 : 10 - static_cast<int>(off * 10.0f)); }
// An NPC shooter: their score per arrow from their Archery skill (0..100)
inline int NpcArrow(int skill, Rng& rng) {
    float off = static_cast<float>(std::fabs(rng.unit() + rng.unit() - 1.0)) * (2.0f - static_cast<float>(skill) / 80.0f);
    return ScoreFromOffset(off);
}
}  // namespace casino::archery
