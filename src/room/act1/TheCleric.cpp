#include "src/room/AbstractEvent.h"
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
        // 目前无扣金拦截需求；后续若需统一扣金钩子再收口至 RunActions::spendGold
        if (optionIndex == 0) {
            run.gold -= p.healCost;
            run.player->heal(run.player->max_hp / p.healDivisor);
            return EventSystem::finishEvent(run);
        }
        if (optionIndex == 1) {
            run.gold -= EventSystem::isUnfavorableEvents(run) ? p.purifyCostAsc15 : p.purifyCostAsc0;
            return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_THE_CLERIC() {
    return std::make_shared<TheClericEvent>();
}
