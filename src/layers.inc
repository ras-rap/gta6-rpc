// Where each layer lives, for the presence's button. Keys are matched against ViceHook's layer line, longest
// ambiguity first: VODKA maps the game as larp-image-*.dll, so "vodka" has to win over "larp" in that line.
// Sources: the projects' own pages, checked 2026-12-13 (VODKA's README links larp, Darner and itself; portwatch-vi.xyz
// lists foxhound). VIctory has no page left to link: its repository was taken down (HTTP 451) in Take-Two's
// December notice, so it gets no button.
#pragma once

struct LayerLink {
    const char* key;    // lower case, searched in ViceHook's layer line
    const char* label;  // what the button says
    const char* url;    // empty: no button
};

inline const LayerLink kLayerLinks[] = {
    {"vodka", "VODKA", "https://github.com/skuza-oss/vodka"},
    {"darner", "Darner", "https://git.gtahub.st/TrustNo1/Darner"},
    {"foxhound", "foxhound", "https://github.com/readmet3xt-lab/foxhound"},
    {"larp", "larp", "https://github.com/larpcity/larp"},
    {"victory", "VIctory", ""},
};
