#include "src/room/AbstractEvent.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class PurifierEvent final : public AbstractEvent {
public:
    PurifierEvent() : AbstractEvent(EventId::PURIFIER) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        ctx.options = {
            {0, "Purify (Remove)", !run.masterDeck.empty()},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        if (optionIndex == 0) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
        return EventSystem::finishEvent(*engine.runState);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_PURIFIER() {
    return std::make_shared<PurifierEvent>();
}
