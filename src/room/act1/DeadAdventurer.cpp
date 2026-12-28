#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include "src/system/RewardSystem.h"
#include <random>

namespace {

EncounterId eliteForSlot(int slot) {
    switch (slot % 3) {
        case 0: return EncounterId::THREE_SENTRIES;
        case 1: return EncounterId::GREMLIN_NOB;
        default: return EncounterId::LAGAVULIN;
    }
}

}  // namespace

class DeadAdventurerEvent final : public AbstractEvent {
public:
    DeadAdventurerEvent() : AbstractEvent(EventId::DEAD_ADVENTURER) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        ctx.auxValue = std::uniform_int_distribution<int>(0, 2)(run.rng.miscRng);
        ctx.options = {
            {0, "Search", true},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        if (optionIndex == 1) return EventSystem::finishEvent(run);
        auto& ctx = *run.eventCtx;
        const auto& p = kDeadAdventurerParams;
        int baseChance = EventSystem::isUnfavorableEvents(run) ? p.baseEncounterChanceAsc15 : p.baseEncounterChanceAsc0;
        int encChance = baseChance + ctx.attempts * p.chanceStep;
        if (std::uniform_int_distribution<int>(0, 99)(run.rng.miscRng) < encChance) {
            RewardContext bonus;
            bonus.eliteCardReward = true;
            if ((ctx.auxValue2 & 1) == 0) bonus.gold = p.goldReward;
            if ((ctx.auxValue2 & 2) == 0) {
                bonus.relic = RewardSystem::pickUnownedRelic(run, RelicRarity::COMMON, {}, run.rng.relicRng);
            }
            EncounterId elite = eliteForSlot(ctx.auxValue);
            run.eventCtx.reset();
            return {RunPhase::COMBAT, elite, bonus};
        }
        // 按位记录已搜奖励（bit 0: 金币, bit 1: 随机遗物, bit 2: 空搜）
        if ((ctx.auxValue2 & 1) == 0) {
            ctx.auxValue2 |= 1;
            RunActions::gainGold(engine, p.goldReward);
        } else if ((ctx.auxValue2 & 2) == 0) {
            ctx.auxValue2 |= 2;
            EventSystem::grantRandomUnownedRelic(engine, RelicRarity::COMMON);
        } else {
            ctx.auxValue2 |= 4;
        }
        ctx.attempts += 1;
        if (ctx.attempts >= p.maxSearches) {
            return EventSystem::finishEvent(run);
        }
        return {RunPhase::EVENT, std::nullopt, std::nullopt};
    }
};

std::shared_ptr<AbstractEvent> makeEvent_DEAD_ADVENTURER() {
    return std::make_shared<DeadAdventurerEvent>();
}
