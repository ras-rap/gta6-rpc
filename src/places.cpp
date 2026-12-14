#include "places.h"

#include "places.inc"

namespace {

// Further than this from every landmark, the nearest name says nothing about where the player is (out at sea, up a
// mountain, in the middle of the Grassrivers): say nothing instead.
constexpr float kMaxDistanceSq = 1500.0f * 1500.0f;

}  // namespace

std::string PlaceAt(float x, float y) {
    float best = kMaxDistanceSq;
    unsigned bestName = 0;
    bool found = false;
    for (unsigned i = 0; i < kPlaceCount; i++) {
        const float dx = kPlaces[i].x - x;
        const float dy = kPlaces[i].y - y;
        const float distance = dx * dx + dy * dy;
        if (distance >= best) continue;
        best = distance;
        bestName = kPlaces[i].name;
        found = true;
    }
    if (!found) return {};
    const PlaceName& name = kPlaceNames[bestName];
    if (!name.district[0]) return name.area;
    return std::string(name.district) + ", " + name.area;
}
