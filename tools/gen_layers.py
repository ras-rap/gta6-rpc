#!/usr/bin/env python3
"""Generate src/layers.inc: which builds get a presence button, and where each one lives.

The names people know are the Lab's build names (vodka, vodka-rdna, minixs, larp-amd, ...), so this reads the builds
portwatch-vi.xyz keeps scores for, keeps the ones still being tested (not retired, not only nominated) that have a
GitHub repository answering today, and matches each by name against what the plugin can see at run time: the path of
the exe it runs in (the folder is usually named after the build) and ViceHook's layer line, which names the layer's
exe. A build with no repository, or whose name is too short to tell apart, gets no button.

    python tools/gen_layers.py                 # read the live build list, check every repository
    python tools/gen_layers.py --file b.json   # use a saved copy of /api/lab/builds
    python tools/gen_layers.py --no-check      # skip the HTTP check (offline)
"""

import argparse
import datetime
import json
import re
import sys
import urllib.error
import urllib.request

BUILDS = "https://portwatch-vi.xyz/api/lab/builds"
OUT = "src/layers.inc"

# Aliases shorter than this are too easy to hit by accident, except for these, which are unmistakable and cannot occur
# inside the hex of a module or image name.
MIN_ALIAS = 5
SHORT_ALIASES = {"cnf", "nocx", "vcrr"}

# The layer families, which claim their names first: a build called "larp" is then matched by its own repo name
# ("smoothlarp") and the plain word keeps meaning the upstream larp everyone starts from.
FAMILIES = [
    ("vodka", "VODKA", "https://github.com/skuza-oss/vodka"),
    ("darner", "Darner", "https://git.gtahub.st/TrustNo1/Darner"),
    ("foxhound", "foxhound", "https://github.com/readmet3xt-lab/foxhound"),
    ("victory", "VIctory", ""),  # Marvisak/VIctory is gone (HTTP 451), so there is nothing to link
    ("larp", "larp", "https://github.com/larpcity/larp"),
]

LIVE_STATUSES = {"testing", "held"}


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


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--file", help="read the build list from this file instead of the API")
    parser.add_argument("--no-check", action="store_true", help="do not check that each repository still answers")
    parser.add_argument("--out", default=OUT)
    args = parser.parse_args()

    if args.file:
        with open(args.file, encoding="utf-8") as handle:
            builds = json.load(handle)["builds"]
    else:
        with urllib.request.urlopen(BUILDS, timeout=30) as response:
            builds = json.load(response)["builds"]

    used = {alias for alias, _, _ in FAMILIES}
    entries = []
    for build in builds:
        if build.get("status") not in LIVE_STATUSES:
            continue
        repo = (build.get("repo") or "").strip()
        if not repo:
            print(f"  {build['id']}: no repository, no button", file=sys.stderr)
            continue
        url = repo_url(repo)
        if "github.com/" not in url:
            print(f"  {url}: not on GitHub, no button", file=sys.stderr)
            continue
        aliases = set()
        for candidate in (build.get("id", ""), build.get("name", ""), repo.split("/")[-1]):
            key = normalize(candidate)
            if len(key) >= MIN_ALIAS or key in SHORT_ALIASES:
                aliases.add(key)
        aliases -= used
        if not aliases:
            print(f"  {build['id']}: nothing left to tell it apart by, no button", file=sys.stderr)
            continue
        label = build.get("name") or build["id"]
        if len(label) > 32:
            label = build["id"]
        if not args.no_check and not reachable(url):
            continue
        used |= aliases
        entries.append({"aliases": sorted(aliases, key=len, reverse=True), "label": label, "url": url})

    # Longest alias first: the first alias found in what the plugin sees is the most specific one, so a build is named
    # before the layer family it is built on.
    entries.sort(key=lambda entry: (-len(entry["aliases"][0]), entry["label"]))
    families = [{"aliases": [alias], "label": label, "url": url} for alias, label, url in FAMILIES]

    rows = [(alias, entry["label"], entry["url"]) for entry in entries + families for alias in entry["aliases"]]
    rows.sort(key=lambda row: (-len(row[0]), row[1]))  # longest alias first: that is the order the plugin reads

    lines = [
        "// Generated by tools/gen_layers.py from portwatch-vi.xyz's Lab builds: do not edit.",
        "//",
        "// Each build still being tested that has a GitHub repository answering today gets a button, matched by name",
        "// against the layer's folder, its exe and ViceHook's layer line. Longer aliases win, so vodka-rdna is named",
        "// before vodka; the layer families come last.",
        f"// {len(entries)} builds and {len(families)} families, {datetime.date.today().isoformat()}.",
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
    for alias, label, url in rows:
        lines.append(f'    {{"{alias}", "{label}", "{url}"}},')
    lines += [
        "};",
        "inline constexpr unsigned kLayerLinkCount = sizeof(kLayerLinks) / sizeof(kLayerLinks[0]);",
        "",
    ]
    with open(args.out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))
    print(f"wrote {args.out}: {len(entries)} builds, {len(entries) + len(families)} buttons")


if __name__ == "__main__":
    main()
