#include "src/room/AbstractEvent.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include "src/system/RewardSystem.h"

class LabEvent final : public AbstractEvent {
public:
    LabEvent() : AbstractEvent(EventId::LAB) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Search (Obtain potions)", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int) override {
        auto& run = *engine.runState;
        const auto& p = kLabParams;
        int count = EventSystem::isUnfavorableEvents(run) ? p.potionsAsc15 : p.potionsAsc0;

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

std::shared_ptr<AbstractEvent> makeEvent_LAB() {
    return std::make_shared<LabEvent>();
}
