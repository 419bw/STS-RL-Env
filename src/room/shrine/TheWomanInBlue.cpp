#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include "src/system/RewardSystem.h"
#include <cmath>

class TheWomanInBlueEvent final : public AbstractEvent {
public:
    TheWomanInBlueEvent() : AbstractEvent(EventId::THE_WOMAN_IN_BLUE) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        const auto& p = kTheWomanInBlueParams;
        ctx.options = {
            {0, "Buy 1 Potion", run.gold >= p.cost1},
            {1, "Buy 2 Potions", run.gold >= p.cost2},
            {2, "Buy 3 Potions", run.gold >= p.cost3},
            {3, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kTheWomanInBlueParams;

        int cost = 0;
        int count = 0;
        if (optionIndex == 0) {
            cost = p.cost1;
            count = 1;
        } else if (optionIndex == 1) {
            cost = p.cost2;
            count = 2;
        } else if (optionIndex == 2) {
            cost = p.cost3;
            count = 3;
        } else {
            if (EventSystem::isUnfavorableEvents(run)) {
                int dmg = static_cast<int>(std::ceil(run.player->max_hp * p.leaveDamagePctAsc15));
                if (!EventSystem::loseHpAndSurvived(engine, dmg)) {
                    return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
                }
            }
            return EventSystem::finishEvent(run);
        }

        RunActions::loseGold(engine, cost);
        RewardContext reward;
        reward.cardClaimed = true;
        for (int i = 0; i < count; ++i) {
            PotionId pid = RewardSystem::rollRandomPotion(run.rng.potionRng);
            if (pid != PotionId::NONE) {
                reward.potions.push_back({pid, false});
            }
        }
        run.eventCtx.reset();
        if (reward.potions.empty()) {
            return {RunPhase::MAP, std::nullopt, std::nullopt};
        }
        return {RunPhase::REWARD, std::nullopt, std::move(reward)};
    }
};

std::shared_ptr<AbstractEvent> makeEvent_THE_WOMAN_IN_BLUE() {
    return std::make_shared<TheWomanInBlueEvent>();
}
