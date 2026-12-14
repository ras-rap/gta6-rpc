#include "progress.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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

}  // namespace

StoryTracker::StoryTracker() {
    for (unsigned i = 0; i < kStoryNodeCount; i++) {
        const char* title = kStoryNodes[i].title;
        auto it = std::find_if(titles_.begin(), titles_.end(), [title](const char* t) { return strcmp(t, title) == 0; });
        if (it == titles_.end()) titles_.push_back(title);
    }
    done_.assign(titles_.size(), 0);
    state_.total = static_cast<int>(titles_.size());
}

bool StoryTracker::CanQuery() const {
    if (!vhapi::flowRun || !vhapi::getGameVersion) return false;
    return vhapi::getGameVersion() == kSeriesBuild;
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
    state_.done = static_cast<int>(std::count(done_.begin(), done_.end(), static_cast<char>(1)));
    state_.available = true;
}
