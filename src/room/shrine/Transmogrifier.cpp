#include "src/room/AbstractEvent.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class TransmogrifierEvent final : public AbstractEvent {
public:
    TransmogrifierEvent() : AbstractEvent(EventId::TRANSMOGRIFIER) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        ctx.options = {
            {0, "Transform", !run.masterDeck.empty()},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        if (optionIndex == 0) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::TRANSFORM);
        return EventSystem::finishEvent(*engine.runState);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_TRANSMOGRIFIER() {
    return std::make_shared<TransmogrifierEvent>();
}
