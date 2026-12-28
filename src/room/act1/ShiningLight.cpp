#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include <cmath>

class ShiningLightEvent final : public AbstractEvent {
public:
    ShiningLightEvent() : AbstractEvent(EventId::SHINING_LIGHT) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        const auto& p = kShiningLightParams;
        float pct = (run.ascensionLevel >= 15) ? p.hpLossPctAsc15 : p.hpLossPctAsc0;
        ctx.auxValue = static_cast<int>(std::round(run.player->max_hp * pct));
        ctx.options = {
            {0, "Enter", true},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        if (optionIndex == 0) {
            RunActions::loseHpOutOfCombat(engine, run.eventCtx->auxValue);
            if (run.player->current_hp <= 0) {
                run.eventCtx.reset();
                return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
            }
            EventSystem::upgradeRandomCards(run, kShiningLightParams.upgradeCount);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_SHINING_LIGHT() {
    return std::make_shared<ShiningLightEvent>();
}
