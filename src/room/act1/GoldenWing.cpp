#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include <random>

class GoldenWingEvent final : public AbstractEvent {
public:
    GoldenWingEvent() : AbstractEvent(EventId::GOLDEN_WING) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        ctx.options = {
            {0, "Pray (Remove)", !run.masterDeck.empty()},
            {1, "Destroy (+Gold)", EventSystem::hasAttackWithMinDamage(run, kGoldenWingParams.minAttackDamage)},
            {2, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kGoldenWingParams;
        if (optionIndex == 0) {
            RunActions::loseHpOutOfCombat(engine, p.damage);
            if (run.player->current_hp <= 0) {
                run.eventCtx.reset();
                return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
            }
            return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
        }
        if (optionIndex == 1) {
            int amt = std::uniform_int_distribution<int>(p.goldMin, p.goldMax)(run.rng.miscRng);
            RunActions::gainGold(engine, amt);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_GOLDEN_WING() {
    return std::make_shared<GoldenWingEvent>();
}
