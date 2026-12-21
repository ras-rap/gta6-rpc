#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The story: how many of the named missions the save has finished, and which mission is being played right now.
struct StoryProgress {
    std::string mission;  // the mission in progress, empty when free roaming or when it cannot be told
    int done = 0;         // distinct mission titles in the finished dictionary
    int total = 0;        // distinct mission titles in the flow
    int chapter = 0;      // highest chapter with a finished mission; 0 when none
    bool available = false;
};

class StoryTracker {
public:
    StoryTracker();

    void PollFinished();  // script fiber only; the finished flow nodes
    void PollMission();   // script fiber only; which mission, if any, is being played

    const StoryProgress& Get() const { return state_; }

    // Reads that came back empty one after another: the caller backs off instead of scanning the heaps again at
    // the same rate (the flow is not there yet at the main menu, for one).
    int Failures() const { return failures_; }

    // FALSE when the flow cannot be read on this build: `flow` only knows 1.0.2.1, and a build of ViceHook
    // older than 0.6.0 has no flowRun.
    bool CanQuery() const;

private:
    std::string NextStoryMission() const;

    std::vector<const char*> titles_;
    std::vector<int> chapters_;
    std::vector<char> done_;
    std::vector<uint32_t> offered_;  // the active nodes while free roaming: what was on offer a moment ago
    StoryProgress state_;
    bool inMission_ = false;
    std::string logged_;
    int failures_ = 0;
};
