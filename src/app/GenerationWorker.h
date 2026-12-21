#pragma once

#include <atomic>
#include <thread>

#include <wx/event.h>

#include "sudoku/PuzzleGenerator.h"

namespace sudoku {

// Delivered to the target handler on the UI thread. GetInt() is the request id returned by start();
// GetPayload<std::optional<GeneratedPuzzle>>() is the result (empty if generation failed).
wxDECLARE_EVENT(EVT_PUZZLE_GENERATED, wxThreadEvent);

// The one background-work mechanism: at most one generation thread at a time.
//
// Lifetime protocol: the worker thread never touches a window. It reads only values copied into it, and hands
// its result to `target` with wxQueueEvent, which is thread-safe. The destructor (and cancel()) sets the
// cancel flag and joins the thread, so no thread can outlive the worker, and the worker must be destroyed
// before `target`. A cancelled request posts nothing. Results of older requests can still arrive after a newer
// start(); the receiver discards them by comparing the request id.
class GenerationWorker {
public:
    explicit GenerationWorker(wxEvtHandler* target) : target_(target) {}
    ~GenerationWorker() { cancel(); }

    GenerationWorker(const GenerationWorker&) = delete;
    GenerationWorker& operator=(const GenerationWorker&) = delete;

    // Cancels any running request (waiting for it to stop) and starts a new one. Returns the request id.
    int start(Difficulty difficulty);

    // Stops the running request, if any, and waits for the thread to finish.
    void cancel();

private:
    wxEvtHandler* target_;
    std::thread thread_;
    std::atomic<bool> cancelled_{ false };
    int lastRequestId_ = 0;
};

}  // namespace sudoku
