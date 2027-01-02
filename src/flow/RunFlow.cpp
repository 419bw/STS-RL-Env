#include "src/flow/RunFlow.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/core/RandomManager.h"
#include "src/engine/GameEngine.h"
#include "src/map/MapGenerator.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"
#include "src/rules/BasicRules.h"
#include "src/state/RunState.h"
#include "src/system/EncounterSystem.h"
#include "src/system/RewardSystem.h"
#include <algorithm>
#include <cmath>

namespace {

const MapNode* findNode(const MapData& map, int x, int y) {
    if (y < 0 || y >= static_cast<int>(map.size())) return nullptr;
    for (const auto& node : map[y]) {
        if (node.x == x) return &node;
    }
    return nullptr;
}

}  // namespace

void RunFlow::startNewRun(GameEngine& engine,
                          unsigned int seed,
                          int ascensionLevel,
                          CharacterId characterId) {
    engine.startNewRun(seed);
    combatFlow_.setPhase(BattlePhase::BATTLE_START);

    auto& run = *engine.runState;
    run.runSeed = seed;
    run.currentAct = 1;
    run.currentFloor = 0;
    run.ascensionLevel = std::max(0, std::min(20, ascensionLevel));
    run.characterId = characterId;
    run.phase = RunPhase::MAP;
    run.currentNodeType = NodeType::NONE;
    run.isVictory = false;
    run.lastCombatEarnedReward = false;
    run.rareCardOffset = kEconomyConfig.rareCardOffsetInit;
    run.potionChance = kEconomyConfig.potionChanceInit;
    run.seenRelics.reset();
    run.cardRemovalCost = kEconomyConfig.cardRemovalBaseCost;
    run.eventMonsterChance = kEconomyConfig.eventMonsterChanceInit;
    run.eventShopChance = kEconomyConfig.eventShopChanceInit;
    run.eventTreasureChance = kEconomyConfig.eventTreasureChanceInit;
    RunActions::clearTransientContexts(run);
    run.currentMapX = -1;
    run.currentMapY = -1;

    const CharacterDef& cdef = getCharacterDef(characterId);
    const AscensionConfig& ascCfg = kAscensionTable[run.ascensionLevel];
    run.player = std::make_shared<Player>(cdef.name, cdef.startingHp);
    // 对齐原版 dungeonTransitionSetup：先减最大生命（Asc14），再按剩余最大生命折算起始血量（Asc6）
    if (ascCfg.maxHpPenalty > 0) {
        run.player->decreaseMaxHp(ascCfg.maxHpPenalty);
    }
    if (ascCfg.startingDamagePct > 0.0f) {
        run.player->current_hp = static_cast<int>(
            std::round(run.player->max_hp * (1.0f - ascCfg.startingDamagePct)));
    }
    run.gold = cdef.startingGold;
    run.masterDeck.clear();
    run.masterDeck.reserve(cdef.startingDeckSize);
    for (size_t i = 0; i < cdef.startingDeckSize; ++i) {
        run.masterDeck.push_back(createCard(cdef.startingDeck[i]));
    }
    if (ascCfg.addAscendersBane) {
        RunActions::addCardToMasterDeck(engine, createCard(CardId::ASCENDERS_BANE));
    }

    BasicRules::registerRules(engine);
    if (cdef.startingRelic != RelicId::NONE) {
        RunActions::grantRelic(engine, createRelic(cdef.startingRelic));
    }

    int asc = std::max(0, std::min(20, run.ascensionLevel));
    MapGeneratorParams mapParams;
    mapParams.eliteChanceMult = kAscensionTable[asc].eliteRoomMult;
    run.map = MapGenerator(mapParams).generate(run.rng.mapRng);

    EncounterSystem::generateActEncounters(run, run.currentAct);
    EventSystem::populateAct1Events(run);
    EventSystem::populateSpecialEvents(run);
}

std::vector<MapCoord> RunFlow::getReachableNodes(const RunState& runState) const {
    std::vector<MapCoord> out;
    if (runState.phase != RunPhase::MAP || runState.map.empty()) {
        return out;
    }

    int lastRow = static_cast<int>(runState.map.size()) - 1;
    if (runState.currentMapY < 0) {
        for (const auto& node : runState.map[0]) {
            if (!node.next_x.empty()) {
                out.push_back({node.x, 0});
            }
        }
        return out;
    }

    if (runState.currentMapY == lastRow) {
        out.push_back({0, kBossLayer});
        return out;
    }

    const MapNode* cur = findNode(runState.map, runState.currentMapX, runState.currentMapY);
    if (!cur) return out;

    for (int nx : cur->next_x) {
        bool dup = false;
        for (const auto& c : out) {
            if (c.x == nx) {
                dup = true;
                break;
            }
        }
        if (!dup && findNode(runState.map, nx, runState.currentMapY + 1)) {
            out.push_back({nx, runState.currentMapY + 1});
        }
    }
    return out;
}

bool RunFlow::enterNode(GameEngine& engine, int x, int y) {
    if (!engine.runState) return false;
    auto& run = *engine.runState;
    if (run.phase != RunPhase::MAP) return false;

    auto reachable = getReachableNodes(run);
    bool valid = std::any_of(reachable.begin(), reachable.end(), [x, y](const MapCoord& c) {
        return c.x == x && c.y == y;
    });
    if (!valid) return false;

    run.currentFloor += 1;
    run.currentMapX = x;
    run.currentMapY = y;

    NodeType type = NodeType::BOSS;
    if (y != kBossLayer) {
        const MapNode* node = findNode(run.map, x, y);
        if (!node) return false;
        type = node->type;
    }
    if (type == NodeType::UNKNOWN) {
        type = EventSystem::rollUnknownRoom(run);
    }
    run.currentNodeType = type;

    EncounterId encId = EncounterId::UNKNOWN;
    switch (type) {
        case NodeType::MONSTER:
            encId = run.monsterList.at(run.monsterListIndex++);
            break;
        case NodeType::ELITE:
            encId = run.eliteList.at(run.eliteListIndex++);
            break;
        case NodeType::BOSS:
            encId = run.bossList.at(run.bossListIndex);
            break;
        case NodeType::REST:
            // 未来接入永恒羽毛等遗物时，在此发布 ON_REST_ENTER（回调只改数值不改 phase）
            run.phase = RunPhase::REST;
            return true;
        case NodeType::TREASURE:
            run.treasureCtx = RewardSystem::buildTreasure(run);
            run.phase = RunPhase::TREASURE;
            return true;
        case NodeType::MERCHANT:
            run.shopCtx = RewardSystem::buildShop(run);
            run.phase = RunPhase::SHOP;
            return true;
        case NodeType::UNKNOWN: {
            run.player->forEachRelic([&engine](const auto& relic) {
                relic->onEnterEventRoom(engine);
            });
            EventId eid = EventSystem::drawNextEvent(run);
            if (eid == EventId::NONE) {
                run.phase = RunPhase::MAP;
            } else {
                EventSystem::enterEvent(engine, eid);
                run.phase = RunPhase::EVENT;
            }
            return true;
        }
        case NodeType::NONE:
            run.phase = RunPhase::MAP;
            return true;
    }

    startEncounterCombat(engine, encId);
    return true;
}

void RunFlow::startEncounterCombat(GameEngine& engine, EncounterId encId) {
    auto& run = *engine.runState;
    // 对齐原版 nextRoomTransition：每层用 runSeed + currentFloor 重置 5 路易失 RNG
    RandomManager floorRng(run.runSeed + static_cast<unsigned int>(run.currentFloor));
    auto monsters = EncounterSystem::spawnEncounter(encId, run.ascensionLevel, floorRng);
    engine.startCombat(std::move(monsters), std::move(floorRng));
    combatFlow_.setPhase(BattlePhase::BATTLE_START);
    run.phase = RunPhase::COMBAT;
}

bool RunFlow::chooseEventOption(GameEngine& engine, int optionIndex) {
    if (!engine.runState || engine.runState->phase != RunPhase::EVENT || !engine.runState->eventCtx) {
        return false;
    }
    auto& run = *engine.runState;
    auto outcome = EventSystem::chooseOption(engine, optionIndex);
    if (!outcome.has_value()) {
        return false;
    }
    if (outcome->startCombatEncounter.has_value()) {
        run.pendingEventReward = outcome->eventReward;
        startEncounterCombat(engine, *outcome->startCombatEncounter);
        return true;
    }
    if (outcome->nextPhase == RunPhase::REWARD && outcome->eventReward.has_value()) {
        run.rewardCtx = std::move(*outcome->eventReward);
    }
    run.phase = outcome->nextPhase;
    return true;
}

void RunFlow::finalizeCombat(GameEngine& engine) {
    // 触发一次 BattlePhase::BATTLE_END 分支，确保 PHASE_BATTLE_END 钩子在清理前运行
    combatFlow_.tick(engine);

    auto& run = *engine.runState;
    bool playerDead = engine.combatState->isPlayerDead;
    bool playerEscaped = engine.combatState->isPlayerEscaped;
    bool earnedReward = engine.combatState->hasKilledMonster && !playerEscaped;
    bool wasBoss = (run.currentMapY == kBossLayer);
    bool wasElite = (run.currentNodeType == NodeType::ELITE);

    run.lastCombatEarnedReward = (!playerDead && earnedReward);
    engine.endCombat();
    combatFlow_.setPhase(BattlePhase::BATTLE_START);

    if (playerDead) {
        RunActions::clearTransientContexts(run);
        run.phase = RunPhase::RUN_OVER;
        run.isVictory = false;
    } else if (wasBoss && !playerEscaped) {
        RunActions::clearTransientContexts(run);
        run.phase = RunPhase::RUN_OVER;
        run.isVictory = true;
    } else if (earnedReward) {
        if (run.pendingEventReward.has_value()) {
            run.rewardCtx = std::move(*run.pendingEventReward);
            run.pendingEventReward.reset();
            run.rewardCtx->cardChoices = RewardSystem::generateRewardCards(run, run.rewardCtx->eliteCardReward);
        } else {
            run.rewardCtx = RewardSystem::buildCombatReward(run, wasElite);
        }
        run.phase = RunPhase::REWARD;
    } else {
        // 小偷全逃：不发金币与卡牌奖励，直接回地图
        run.pendingEventReward.reset();
        run.rewardCtx.reset();
        run.phase = RunPhase::MAP;
    }
}

void RunFlow::tick(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::COMBAT || !engine.combatState) {
        return;
    }

    if (combatFlow_.getCurrentPhase() == BattlePhase::BATTLE_END) {
        finalizeCombat(engine);
        return;
    }

    combatFlow_.tick(engine);

    if (combatFlow_.getCurrentPhase() == BattlePhase::BATTLE_END) {
        finalizeCombat(engine);
    }
}
