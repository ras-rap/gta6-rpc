#pragma once

#include <string>

// The named place nearest to a position, such as "Washington Beach, Vice Beach", or just "Vice Beach" where the
// landmark only carries the wider area. Empty when nothing is close enough to claim.
std::string PlaceAt(float x, float y);
