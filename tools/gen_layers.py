#!/usr/bin/env python3
"""Generate src/layers.inc: which runtimes get a presence button, and where each one lives.

The list comes from portwatch-vi.xyz's tracker (data/tracker.json in 4lwayz/portwatch-vi): every effort with a
repository that has not been nuked (taken down or retired). An effort is matched by name against what the plugin can
see at run time, so the aliases have to be distinctive: a fork whose folder or exe is named after it wins, and the
layer families (larp, VODKA, darner, VIctory, foxhound) only match when nothing more specific does.

    python tools/gen_layers.py                 # fetch the tracker, keep every effort that answers
    python tools/gen_layers.py --file t.json   # use a saved copy
    python tools/gen_layers.py --no-check       # skip the HTTP check (offline)
"""

import argparse
import datetime
import json
import re
import sys
import urllib.error
import urllib.request

TRACKER = "https://raw.githubusercontent.com/4lwayz/portwatch-vi/main/data/tracker.json"
OUT = "src/layers.inc"

# Aliases shorter than this are too easy to hit by accident, except for these, which are unmistakable and cannot occur
# inside the hex of a module or image name.
MIN_ALIAS = 5
SHORT_ALIASES = {"xcl"}

# The layer families, matched only when no fork did. VODKA first: it maps the game as larp-image-*.dll, so a "larp"
# alias would otherwise claim a VODKA run.
FAMILIES = [
    ("vodka", "VODKA", "https://github.com/skuza-oss/vodka"),
    ("darner", "Darner", "https://git.gtahub.st/TrustNo1/Darner"),
    ("foxhound", "foxhound", "https://github.com/readmet3xt-lab/foxhound"),
    ("victory", "VIctory", ""),  # Marvisak/VIctory is gone (HTTP 451), so there is nothing to link
    ("larp", "larp", "https://github.com/larpcity/larp"),
]


def normalize(text):
    return re.sub(r"[^a-z0-9]", "", text.lower())


def repo_url(repo):
    """owner/name is a GitHub repository; anything with a host in front is used as it is."""
    repo = repo.strip()
    if "." in repo.split("/")[0]:
        return "https://" + repo
    return "https://github.com/" + repo


def reachable(url):
    request = urllib.request.Request(url, method="GET", headers={"User-Agent": "GTA6RPC-gen-layers"})
    try:
        with urllib.request.urlopen(request, timeout=20) as response:
            return response.status == 200
    except urllib.error.HTTPError as error:
        print(f"  {url} -> HTTP {error.code}, dropped", file=sys.stderr)
        return False
    except urllib.error.URLError as error:
        print(f"  {url} -> {error.reason}, dropped", file=sys.stderr)
        return False


def label_for(name, repo_name):
    """The project's own name when it fits a Discord button, else its repository name."""
    name = (name or repo_name).strip()
    return name if len(name) <= 20 else repo_name


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--file", help="read the tracker from this file instead of the URL")
    parser.add_argument("--no-check", action="store_true", help="do not check that each repository still answers")
    parser.add_argument("--out", default=OUT)
    args = parser.parse_args()

    if args.file:
        with open(args.file, encoding="utf-8") as handle:
            tracker = json.load(handle)
    else:
        with urllib.request.urlopen(TRACKER, timeout=30) as response:
            tracker = json.load(response)

    efforts = [e for e in tracker.get("efforts", []) if e.get("repo") and not e.get("nuked")]
    entries = []
    for effort in efforts:
        repo = effort["repo"]
        repo_name = repo.split("/")[-1]
        aliases = set()
        for candidate in (effort.get("id", ""), effort.get("name", ""), repo_name):
            key = normalize(candidate)
            if len(key) >= MIN_ALIAS or key in SHORT_ALIASES:
                aliases.add(key)
        if not aliases:
            continue
        url = repo_url(repo)
        if not args.no_check and not reachable(url):
            continue
        entries.append({
            "aliases": sorted(aliases, key=len, reverse=True),
            "label": label_for(effort.get("name"), repo_name),
            "url": url,
        })

    # Longest alias first: the first alias found in what the plugin sees is the most specific one. The families come
    # last, so a fork always wins over the layer underneath it.
    entries.sort(key=lambda entry: (-len(entry["aliases"][0]), entry["label"]))

    # Two projects can share an alias (OpenScarlett and its Community Edition did); one alias names one project, so
    # the entry that comes first keeps it and the other is left with its remaining aliases.
    used, unique = set(), []
    for entry in entries:
        aliases = [alias for alias in entry["aliases"] if alias not in used]
        if not aliases:
            print(f"  {entry['label']}: no alias left of its own, dropped", file=sys.stderr)
            continue
        used.update(aliases)
        unique.append({**entry, "aliases": aliases})
    entries = unique
    families = [{"aliases": [key], "label": label, "url": url} for key, label, url in FAMILIES]

    lines = [
        "// Generated by tools/gen_layers.py from portwatch-vi.xyz's tracker: do not edit.",
        "//",
        "// Every runtime in the tracker that still answers gets a button, matched by name against the layer's folder,",
        "// its exe and ViceHook's layer line. Longer aliases win, so a fork is named before the layer under it; the",
        "// families come last.",
        f"// Tracker updated {tracker.get('updated', 'unknown')}; {len(entries)} forks and {len(families)} families.",
        "#pragma once",
        "",
        "struct LayerLink {",
        "    const char* alias;  // lower case, letters and digits only, searched in what the plugin can see",
        "    const char* label;  // what the button says, before the version",
        "    const char* url;    // empty: no button",
        "};",
        "",
        "inline const LayerLink kLayerLinks[] = {",
    ]
    for entry in entries + families:
        for alias in entry["aliases"]:
            lines.append(f'    {{"{alias}", "{entry["label"]}", "{entry["url"]}"}},')
    lines += [
        "};",
        f"inline constexpr unsigned kLayerLinkCount = sizeof(kLayerLinks) / sizeof(kLayerLinks[0]);",
        "",
    ]
    with open(args.out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))
    print(f"wrote {args.out}: {len(entries)} forks, {len(lines)} lines, "
          f"{datetime.date.today().isoformat()}")


if __name__ == "__main__":
    main()
