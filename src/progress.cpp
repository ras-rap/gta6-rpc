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
constexpr int kMaxCandidates = 8;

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

int KindRank(const char* kind) {
    if (strcmp(kind, "Story") == 0) return 0;
    if (strcmp(kind, "Contact") == 0) return 1;
    if (strcmp(kind, "Character") == 0) return 2;
    return 3;  // Task
}

// `flow guid NODE` prints "listening N" for a content node: 1 while the content is started and waiting for its
// result, which is what a mission being played looks like next to the missions merely on offer.
int ListeningOf(uint32_t node) {
    if (!vhapi::flowRun) return 0;
    char line[40];
    snprintf(line, sizeof line, "guid 0x%08X", node);
    char out[1024] = {};
    vhapi::flowRun(line, out, sizeof out);
    const char* at = strstr(out, "listening ");
    return at ? atoi(at + 10) : 0;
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

// A mission is being played while ViceHook's flow state says the game holds the runner (ticking is FALSE). The name
// comes from the active story nodes: the one whose content is listening for its result, else a Story-kind node,
// else the earliest chapter. flowRun is asked only when that set changes, because each call scans the script heaps.
void StoryTracker::PollMission() {
    state_.mission.clear();
    if (!CanQuery() || !vhapi::getFlowState || !vhapi::getFlowActiveNodes) return;
    vhapi::FlowState flow = {};
    if (!vhapi::getFlowState(&flow)) return;
    if (!flow.running || flow.ticking) return;  // free roaming, or the flow is stopped

    uint32_t ids[256];
    const int count = vhapi::getFlowActiveNodes(ids, static_cast<int>(std::size(ids)));
    if (count <= 0) return;

    uint32_t candidates[kMaxCandidates] = {};
    int n = 0;
    for (int i = 0; i < count && n < kMaxCandidates; i++) {
        const StoryNode* hit = FindNode(ids[i]);
        if (!hit || !hit->title[0]) continue;
        candidates[n++] = ids[i];
    }
    if (!n) return;

    bool changed = n != lastCandidateCount_;
    for (int i = 0; !changed && i < n; i++) changed = candidates[i] != lastCandidates_[i];
    if (changed || ++candidatePolls_ >= 5) {  // every 5th poll (about 15 s) the listening flags are read again
        candidatePolls_ = 0;
        lastCandidateCount_ = n;
        for (int i = 0; i < n; i++) {
            lastCandidates_[i] = candidates[i];
            lastCandidateListening_[i] = ListeningOf(candidates[i]);
        }
    }

    int best = -1, bestRank = 0, bestChapter = 0;
    for (int i = 0; i < n; i++) {
        const StoryNode* hit = FindNode(candidates[i]);
        const int listening = lastCandidateListening_[i];
        const int rank = listening ? KindRank(hit->kind) : 4 + KindRank(hit->kind);
        if (best < 0 || rank < bestRank || (rank == bestRank && hit->chapter < bestChapter)) {
            best = i;
            bestRank = rank;
            bestChapter = hit->chapter;
        }
    }
    if (best < 0) return;
    const StoryNode* hit = FindNode(candidates[best]);
    if (state_.mission != hit->title) {
        char line[160];
        snprintf(line, sizeof line, "GTA6RPC: mission %s (node 0x%08X, listening %d, %s)", hit->title, candidates[best],
                 lastCandidateListening_[best], hit->kind);
        logLine(line);
    }
    state_.mission = hit->title;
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
