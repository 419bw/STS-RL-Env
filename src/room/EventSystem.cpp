#include "src/room/EventSystem.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/relic/Relics.h"
#include "src/room/Events.h"
#include "src/system/RewardSystem.h"
#include <algorithm>
#include <random>

EventOutcome AbstractEvent::onDeckSelectReturned(GameEngine& engine) {
    return EventSystem::finishEvent(*engine.runState);
}

namespace EventSystem {

void populateAct1Events(RunState& run) {
    run.eventList.clear();
    run.shrineList.clear();
    for (size_t i = 1; i <= kMaxEventNumId; ++i) {
        const EventDef& def = kEventDefs[i];
        if (!def.valid) continue;
        if (def.pool == EventPool::ACT1) {
            run.eventList.push_back(def.id);
        } else if (def.pool == EventPool::SHRINE) {
            run.shrineList.push_back(def.id);
        }
    }
    std::shuffle(run.eventList.begin(), run.eventList.end(), run.rng.eventRng);
    std::shuffle(run.shrineList.begin(), run.shrineList.end(), run.rng.eventRng);
}

NodeType rollUnknownRoom(RunState& run) {
    int roll = std::uniform_int_distribution<int>(0, 99)(run.rng.eventRng);
    if (roll < run.eventMonsterChance) {
        run.eventMonsterChance = kEconomyConfig.eventMonsterChanceInit;
        run.eventShopChance += kEconomyConfig.eventShopChanceStep;
        run.eventTreasureChance += kEconomyConfig.eventTreasureChanceStep;
        return NodeType::MONSTER;
    }
    // 对齐原版 EventHelper.roll：上一间已是商店时本轮临时禁刷商店，但 eventShopChance 仍照常递增
    int effectiveShopChance = (run.currentNodeType == NodeType::MERCHANT) ? 0 : run.eventShopChance;
    int shopCutoff = run.eventMonsterChance + effectiveShopChance;
    if (roll < shopCutoff) {
        run.eventMonsterChance += kEconomyConfig.eventMonsterChanceStep;
        run.eventShopChance = kEconomyConfig.eventShopChanceInit;
        run.eventTreasureChance += kEconomyConfig.eventTreasureChanceStep;
        return NodeType::MERCHANT;
    }
    int treasureCutoff = shopCutoff + run.eventTreasureChance;
    if (roll < treasureCutoff) {
        run.eventMonsterChance += kEconomyConfig.eventMonsterChanceStep;
        run.eventShopChance += kEconomyConfig.eventShopChanceStep;
        run.eventTreasureChance = kEconomyConfig.eventTreasureChanceInit;
        return NodeType::TREASURE;
    }
    run.eventMonsterChance += kEconomyConfig.eventMonsterChanceStep;
    run.eventShopChance += kEconomyConfig.eventShopChanceStep;
    run.eventTreasureChance += kEconomyConfig.eventTreasureChanceStep;
    return NodeType::UNKNOWN;
}

bool canSpawn(const EventDef& def, const RunState& run) {
    const auto& s = def.spawn;
    if (s.minFloor > 0 && run.currentFloor < s.minFloor) return false;
    if (s.minGold > 0 && run.gold < s.minGold) return false;
    return true;
}

EventId drawNextEvent(RunState& run) {
    auto popEligible = [&](std::vector<EventId>& pool) -> EventId {
        for (size_t i = pool.size(); i-- > 0;) {
            EventId id = pool[i];
            if (canSpawn(getEventDef(id), run)) {
                pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(i));
                return id;
            }
        }
        return EventId::NONE;
    };

    int roll = std::uniform_int_distribution<int>(0, 99)(run.rng.eventRng);
    bool pickShrine = (roll < kEconomyConfig.eventShrineChance);
    if (pickShrine) {
        EventId id = popEligible(run.shrineList);
        if (id != EventId::NONE) return id;
    }
    EventId id = popEligible(run.eventList);
    if (id != EventId::NONE) return id;
    return popEligible(run.shrineList);
}

void enterEvent(GameEngine& engine, EventId id) {
    auto ev = createEvent(id);
    if (!ev) return;
    auto& run = *engine.runState;
    EventContext ctx;
    ctx.eventId = id;
    ev->onEnter(run, ctx);
    run.eventCtx = std::move(ctx);
}

std::optional<EventOutcome> chooseOption(GameEngine& engine, int optionIndex) {
    auto& run = *engine.runState;
    if (!run.eventCtx) return std::nullopt;
    auto& ctx = *run.eventCtx;
    if (optionIndex < 0 || static_cast<size_t>(optionIndex) >= ctx.options.size() ||
        !ctx.options[static_cast<size_t>(optionIndex)].enabled) {
        return std::nullopt;
    }
    auto ev = createEvent(ctx.eventId);
    if (!ev) return finishEvent(run);
    return ev->chooseOption(engine, optionIndex);
}

EventOutcome onDeckSelectReturned(GameEngine& engine) {
    auto& run = *engine.runState;
    if (!run.eventCtx) return {RunPhase::MAP, std::nullopt, std::nullopt};
    auto ev = createEvent(run.eventCtx->eventId);
    if (!ev) return finishEvent(run);
    return ev->onDeckSelectReturned(engine);
}

bool isUnfavorableEvents(const RunState& run) {
    int asc = std::max(0, std::min(20, run.ascensionLevel));
    return kAscensionTable[asc].unfavorableEvents;
}

bool loseHpAndSurvived(GameEngine& engine, int amount) {
    RunActions::loseHpOutOfCombat(engine, amount);
    auto& run = *engine.runState;
    // 判 RUN_OVER 而非 current_hp <= 0，以便未来复活遗物/药水生效后无需改动事件代码
    if (run.phase == RunPhase::RUN_OVER) {
        run.eventCtx.reset();
        return false;
    }
    return true;
}

EventOutcome finishEvent(RunState& run) {
    run.eventCtx.reset();
    return {RunPhase::MAP, std::nullopt, std::nullopt};
}

EventOutcome startDeckSelect(GameEngine& engine, DeckSelectPurpose purpose) {
    if (RunActions::openDeckSelect(engine, purpose, RunPhase::EVENT, 1, 1)) {
        return {RunPhase::DECK_SELECT, std::nullopt, std::nullopt};
    }
    return finishEvent(*engine.runState);
}

bool grantRandomUnownedRelic(GameEngine& engine, RelicRarity preferred) {
    // TODO: 遗物池扩充后改为按原版 Common/Uncommon/Rare 权重掷稀有度（调用方目前暂传 COMMON，依赖池空回退）
    auto& run = *engine.runState;
    RelicId rid = RewardSystem::pickUnownedRelic(run, preferred, {}, run.rng.relicRng);
    if (rid == RelicId::NONE) return false;
    return RunActions::grantRelic(engine, createRelic(rid));
}

bool hasAttackWithMinDamage(const RunState& run, int minDmg) {
    for (const auto& c : run.masterDeck) {
        if (c && c->type == CardType::ATTACK && c->stats().damage >= minDmg) {
            return true;
        }
    }
    return false;
}

void upgradeRandomCards(GameEngine& engine, int count) {
    auto& run = *engine.runState;
    auto candidates = RunActions::getUpgradeableDeckIndices(run);
    std::shuffle(candidates.begin(), candidates.end(), run.rng.miscRng);
    int n = std::min(count, static_cast<int>(candidates.size()));
    for (int i = 0; i < n; ++i) {
        RunActions::upgradeCardInMasterDeck(engine, candidates[static_cast<size_t>(i)]);
    }
}

}  // namespace EventSystem
