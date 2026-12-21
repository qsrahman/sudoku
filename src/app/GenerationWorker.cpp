#include "app/GenerationWorker.h"

#include <optional>
#include <random>

namespace sudoku {

wxDEFINE_EVENT(EVT_PUZZLE_GENERATED, wxThreadEvent);

int GenerationWorker::start(Difficulty difficulty) {
    cancel();
    cancelled_ = false;
    const int requestId = ++lastRequestId_;

    GeneratorOptions options;
    options.seed = std::random_device{}();

    thread_ = std::thread([this, requestId, difficulty, options] {
        std::optional<GeneratedPuzzle> result = generatePuzzle(difficulty, options, &cancelled_);
        if (cancelled_) {
            return;  // nobody wants this result any more
        }
        auto* event = new wxThreadEvent(EVT_PUZZLE_GENERATED);
        event->SetInt(requestId);
        event->SetPayload(result);
        wxQueueEvent(target_, event);
    });
    return requestId;
}

void GenerationWorker::cancel() {
    cancelled_ = true;
    if (thread_.joinable()) {
        thread_.join();
    }
}

}  // namespace sudoku
