#include "progress.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "main.h"
#include "missions.inc"
#include "vhapi.h"

namespace {

constexpr uint32_t kSeriesBuild = 1794606036u;

bool IsHexChar(char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'); }

// The flow listings are lines of 8-digit uppercase hex node ids. Anything else on them (the runner and program
// lines, "0x"-prefixed values) is ignored.
void CollectNodes(const char* text, std::vector<uint32_t>& out) {
    out.clear();
    for (const char* p = text; *p;) {
        const char* start = p;
        while (*p && *p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') p++;
        size_t len = static_cast<size_t>(p - start);
        bool id = len == 8 && std::all_of(start, p, IsHexChar);
        if (id) {
            char buf[9] = {};
            std::memcpy(buf, start, 8);
            out.push_back(static_cast<uint32_t>(strtoul(buf, nullptr, 16)));
        }
        while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    }
}

const StoryNode* FindNode(uint32_t node) {
    for (unsigned i = 0; i < kStoryNodeCount; i++)
        if (kStoryNodes[i].node == node) return &kStoryNodes[i];
    return nullptr;
}

bool Has(std::vector<uint32_t> const& list, uint32_t node) {
    return std::find(list.begin(), list.end(), node) != list.end();
}

}  // namespace

StoryTracker::StoryTracker() {
    for (unsigned i = 0; i < kStoryNodeCount; i++) {
        const char* title = kStoryNodes[i].title;
        auto it = std::find_if(titles_.begin(), titles_.end(), [title](const char* t) { return strcmp(t, title) == 0; });
        if (it != titles_.end()) continue;
        titles_.push_back(title);
        chapters_.push_back(kStoryNodes[i].chapter);
    }
    done_.assign(titles_.size(), 0);
    state_.total = static_cast<int>(titles_.size());
}

bool StoryTracker::CanQuery() const {
    if (!vhapi::flowRun || !vhapi::getGameVersion) return false;
    return vhapi::getGameVersion() == kSeriesBuild;
}

// The story's next mission: the earliest Story-kind node in story order whose title is not finished yet.
std::string StoryTracker::NextStoryMission() const {
    for (unsigned i = 0; i < kStoryNodeCount; i++) {
        const StoryNode& n = kStoryNodes[i];
        if (strcmp(n.kind, "Story") != 0 || !n.title[0]) continue;
        for (size_t t = 0; t < titles_.size(); t++)
            if (strcmp(titles_[t], n.title) == 0 && !done_[t]) return n.title;
    }
    return {};
}

// A mission runs while ViceHook's flow state says the game holds the runner (ticking is FALSE). Its name:
//  - the node that was active a moment before the run started and is gone from the active set now: the game takes
//    a mission's own node out of the flow while its content runs, and the offers stay in (a Character offer was
//    still listed through a whole Story mission);
//  - failing that (a mission that starts by itself within one poll), the story's next unfinished Story mission.
void StoryTracker::PollMission() {
    if (!CanQuery() || !vhapi::getFlowState || !vhapi::getFlowActiveNodes) {
        state_.mission.clear();
        return;
    }
    vhapi::FlowState flow = {};
    if (!vhapi::getFlowState(&flow) || !flow.running) {
        inMission_ = false;
        offered_.clear();
        state_.mission.clear();
        return;
    }

    uint32_t ids[256];
    const int count = vhapi::getFlowActiveNodes(ids, static_cast<int>(std::size(ids)));
    const std::vector<uint32_t> active(ids, ids + std::max(count, 0));

    if (flow.ticking) {  // free roaming: remember what is on offer, for the moment a mission starts
        inMission_ = false;
        offered_ = active;
        state_.mission.clear();
        logged_.clear();
        return;
    }
    if (inMission_) return;  // already named for this run
    inMission_ = true;

    const StoryNode* started = nullptr;
    for (uint32_t node : offered_) {
        if (Has(active, node)) continue;
        const StoryNode* hit = FindNode(node);
        if (!hit || !hit->title[0]) continue;
        if (!started || strcmp(hit->kind, "Story") == 0) started = hit;  // a Story node beats any other
    }

    std::string source = "left the offers";
    if (!started) {
        const std::string next = NextStoryMission();
        for (unsigned i = 0; i < kStoryNodeCount && !next.empty(); i++)
            if (strcmp(kStoryNodes[i].title, next.c_str()) == 0) {
                started = &kStoryNodes[i];
                break;
            }
        source = "next unfinished Story mission";
    }
    state_.mission = started ? started->title : "";
    if (!state_.mission.empty()) {
        char line[256];
        snprintf(line, sizeof line, "GTA6RPC: mission %s (node 0x%08X, %s, %s)", started->title, started->node, started->kind,
                 source.c_str());
        logLine(line);
        logged_ = state_.mission;
    }
}

void StoryTracker::PollFinished() {
    if (!CanQuery()) return;
    char out[8192] = {};
    int ok = vhapi::flowRun("finished 2048", out, sizeof out);
    std::vector<uint32_t> nodes;
    CollectNodes(out, nodes);
    if (!ok || nodes.empty()) {
        failures_++;
        return;
    }
    failures_ = 0;
    std::fill(done_.begin(), done_.end(), static_cast<char>(0));
    for (uint32_t node : nodes) {
        const StoryNode* hit = FindNode(node);
        if (!hit) continue;
        for (size_t i = 0; i < titles_.size(); i++)
            if (strcmp(titles_[i], hit->title) == 0) {
                done_[i] = 1;
                break;
            }
    }
    int done = 0, chapter = 0;
    for (size_t i = 0; i < done_.size(); i++) {
        if (!done_[i]) continue;
        done++;
        chapter = std::max(chapter, chapters_[i]);
    }
    state_.done = done;
    state_.chapter = chapter;
    state_.available = true;
}
