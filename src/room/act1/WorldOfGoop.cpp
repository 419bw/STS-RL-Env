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
        bool unfav = EventSystem::isUnfavorableEvents(run);
        int lo = unfav ? p.goldLossMinAsc15 : p.goldLossMinAsc0;
        int hi = unfav ? p.goldLossMaxAsc15 : p.goldLossMaxAsc0;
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
            if (!EventSystem::loseHpAndSurvived(engine, p.damage)) {
                return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
            }
        } else {
            // 目前无扣金拦截需求；后续若需统一扣金钩子再收口至 RunActions::spendGold
            run.gold = std::max(0, run.gold - run.eventCtx->auxValue);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_WORLD_OF_GOOP() {
    return std::make_shared<WorldOfGoopEvent>();
}
