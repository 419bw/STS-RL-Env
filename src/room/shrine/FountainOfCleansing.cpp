#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class FountainOfCleansingEvent final : public AbstractEvent {
public:
    FountainOfCleansingEvent() : AbstractEvent(EventId::FOUNTAIN_OF_CLEANSING) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Drink (Remove all removable curses)", true},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        if (optionIndex == 0) {
            for (size_t i = run.masterDeck.size(); i-- > 0;) {
                const auto& c = run.masterDeck[i];
                if (c && c->type == CardType::CURSE &&
                    (c->def().base.flags & CARD_FLAG_SOULBOUND) == 0) {
                    RunActions::removeCardFromMasterDeck(engine, i);
                }
            }
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_FOUNTAIN_OF_CLEANSING() {
    return std::make_shared<FountainOfCleansingEvent>();
}
