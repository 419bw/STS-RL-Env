#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class TheClericEvent final : public AbstractEvent {
public:
    TheClericEvent() : AbstractEvent(EventId::THE_CLERIC) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        const auto& p = kTheClericParams;
        int purifyCost = EventSystem::isUnfavorableEvents(run) ? p.purifyCostAsc15 : p.purifyCostAsc0;
        ctx.options = {
            {0, "Heal", run.gold >= p.healCost},
            {1, "Purify", run.gold >= purifyCost && !run.masterDeck.empty()},
            {2, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kTheClericParams;
        if (optionIndex == 0) {
            RunActions::loseGold(engine, p.healCost);
            RunActions::healOutOfCombat(engine, run.player->max_hp / p.healDivisor);
            return EventSystem::finishEvent(run);
        }
        if (optionIndex == 1) {
            RunActions::loseGold(engine, EventSystem::isUnfavorableEvents(run) ? p.purifyCostAsc15 : p.purifyCostAsc0);
            return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_THE_CLERIC() {
    return std::make_shared<TheClericEvent>();
}
