#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include "src/system/RewardSystem.h"
#include <random>

namespace {

// 3 种搜索奖励（0: 金币, 1: 遗物, 2: 空）的 6 种排列，对齐原版构造函数用 miscRng 打乱
constexpr int kRewardPerms[6][3] = {
    {0, 1, 2}, {0, 2, 1}, {1, 0, 2},
    {1, 2, 0}, {2, 0, 1}, {2, 1, 0},
};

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
        // 对齐原版 DeadAdventurer.class：打乱奖励顺序与抽取精英槽位均使用 miscRng
        int perm = std::uniform_int_distribution<int>(0, 5)(run.rng.miscRng);
        ctx.auxValue = std::uniform_int_distribution<int>(0, 2)(run.rng.miscRng);
        ctx.auxValue2 = perm << 3;  // 高位存排列索引，低 3 位记录已领奖励位掩码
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
            // 对齐原版 DeadAdventurer.class：遇袭精英战标准金币（25–35）使用 miscRng，而非 treasureRng
            bonus.gold = std::uniform_int_distribution<int>(
                kEconomyConfig.eliteGoldRewardMin, kEconomyConfig.eliteGoldRewardMax)(run.rng.miscRng);
            if ((ctx.auxValue2 & 1) == 0) bonus.gold += p.goldReward;
            if ((ctx.auxValue2 & 2) == 0) {
                bonus.relic = RewardSystem::pickUnownedRelic(
                    run, RewardSystem::rollRelicTier(run.rng.relicRng), {}, run.rng.relicRng);
            }
            EncounterId elite = eliteForSlot(ctx.auxValue);
            run.eventCtx.reset();
            return {RunPhase::COMBAT, elite, bonus};
        }
        // 按随机排列顺序发放未领奖励，低 3 位记录已领（bit 0: 金币, bit 1: 遗物, bit 2: 空搜）
        int perm = ctx.auxValue2 >> 3;
        int rewardKind = kRewardPerms[perm][ctx.attempts];
        ctx.auxValue2 |= (1 << rewardKind);
        if (rewardKind == 0) {
            RunActions::gainGold(engine, p.goldReward);
        } else if (rewardKind == 1) {
            EventSystem::grantRandomUnownedRelic(engine);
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
