#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The story flow, read through ViceHook's `flow` command: which named mission is active, and how many of the
// named missions in the flow the save has finished.
struct StoryProgress {
    std::string mission;  // an active mission's title; empty when none is named
    int done = 0;         // distinct mission titles in the finished dictionary
    int total = 0;        // distinct mission titles in the flow
    int chapter = 0;      // highest chapter with a finished mission; 0 when none
    bool available = false;
};

class StoryTracker {
public:
    StoryTracker();

    void PollActive();    // script fiber only; the active flow nodes
    void PollFinished();  // script fiber only; the finished flow nodes
    const StoryProgress& Get() const { return state_; }

    // Reads that came back empty one after another: the caller backs off instead of scanning the heaps again at
    // the same rate (the flow is not there yet at the main menu, for one).
    int Failures() const { return failures_; }

    // FALSE when the flow cannot be read on this build: `flow` only knows 1.0.2.1, and a build of ViceHook
    // older than 0.6.0 has no flowRun.
    bool CanQuery() const;

private:
    void MarkFinished(uint32_t node);

    std::vector<const char*> titles_;
    std::vector<int> chapters_;
    std::vector<char> done_;
    StoryProgress state_;
    int failures_ = 0;
};
