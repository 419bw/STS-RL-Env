#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include <algorithm>
#include <random>

class WorldOfGoopEvent final : public AbstractEvent {
public:
    WorldOfGoopEvent() : AbstractEvent(EventId::WORLD_OF_GOOP) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        const auto& p = kWorldOfGoopParams;
        int lo = (run.ascensionLevel >= 15) ? p.goldLossMinAsc15 : p.goldLossMinAsc0;
        int hi = (run.ascensionLevel >= 15) ? p.goldLossMaxAsc15 : p.goldLossMaxAsc0;
        ctx.auxValue = std::min(run.gold, std::uniform_int_distribution<int>(lo, hi)(run.rng.miscRng));
        ctx.options = {
            {0, "Gather Gold", true},
            {1, "Leave It", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kWorldOfGoopParams;
        if (optionIndex == 0) {
            RunActions::gainGold(engine, p.goldGain);
            RunActions::loseHpOutOfCombat(engine, p.damage);
            if (run.player->current_hp <= 0) {
                run.eventCtx.reset();
                return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
            }
        } else {
            run.gold = std::max(0, run.gold - run.eventCtx->auxValue);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_WORLD_OF_GOOP() {
    return std::make_shared<WorldOfGoopEvent>();
}
