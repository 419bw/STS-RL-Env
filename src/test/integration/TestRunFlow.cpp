#include <catch_amalgamated.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>
#include "src/action/CombatActions.h"
#include "src/action/RunActions.h"
#include "src/action/TurnActions.h"
#include "src/card/Cards.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/flow/RunFlow.h"
#include "src/potion/Potions.h"
#include "src/power/Powers.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"
#include "src/room/Events.h"
#include "src/system/EncounterSystem.h"
#include "src/system/RewardSystem.h"
#include "src/test/TestHelpers.h"

using TestHelpers::driveNonCombatPhase;
using TestHelpers::resolveCombatToEnd;

namespace {

bool mapDataEqual(const MapData& a, const MapData& b) {
    if (a.size() != b.size()) return false;
    for (size_t y = 0; y < a.size(); ++y) {
        if (a[y].size() != b[y].size()) return false;
        for (size_t i = 0; i < a[y].size(); ++i) {
            if (a[y][i].x != b[y][i].x || a[y][i].y != b[y][i].y ||
                a[y][i].type != b[y][i].type || a[y][i].next_x != b[y][i].next_x) {
                return false;
            }
        }
    }
    return true;
}

bool isBannedPair(EncounterId prev, EncounterId next) {
    switch (prev) {
        case EncounterId::LOOTER:
            return next == EncounterId::EXORDIUM_THUGS;
        case EncounterId::BLUE_SLAVER:
            return next == EncounterId::RED_SLAVER || next == EncounterId::EXORDIUM_THUGS;
        case EncounterId::TWO_LOUSE:
            return next == EncounterId::THREE_LOUSE;
        case EncounterId::SMALL_SLIMES:
            return next == EncounterId::LARGE_SLIME || next == EncounterId::LOTS_OF_SLIMES;
        default:
            return false;
    }
}

}  // namespace

TEST_CASE("RunFlow is deterministic, cleans prior state, and completes Act 1 climb", "[runflow][integration]") {
    SECTION("Same seed produces identical run pools and startNewRun clears stale state") {
        GameEngine e1, e2;
        RunFlow f1, f2;
        f1.startNewRun(e1, 2026, 0, CharacterId::IRONCLAD);
        // 污染 e1 的局外与战斗状态后再重开
        e1.runState->gold = 999;
        e1.runState->rareCardOffset = 30;
        e1.runState->cardRemovalCost = 200;
        e1.runState->eventMonsterChance = 50;
        e1.runState->rewardCtx = RewardContext{};
        e1.runState->pendingEventReward = RewardContext{};
        e1.runState->treasureCtx = TreasureContext{};
        e1.runState->shopCtx = ShopContext{};
        e1.runState->eventCtx = EventContext{};
        e1.runState->deckSelectCtx = DeckSelectContext{};
        e1.runState->potions.push_back(nullptr);

        f1.startNewRun(e1, 2026, 0, CharacterId::IRONCLAD);
        f2.startNewRun(e2, 2026, 0, CharacterId::IRONCLAD);

        REQUIRE(e1.runState->gold == e2.runState->gold);
        REQUIRE(e1.runState->rareCardOffset == kEconomyConfig.rareCardOffsetInit);
        REQUIRE(e1.runState->cardRemovalCost == kEconomyConfig.cardRemovalBaseCost);
        REQUIRE(e1.runState->eventMonsterChance == kEconomyConfig.eventMonsterChanceInit);
        REQUIRE_FALSE(e1.runState->rewardCtx.has_value());
        REQUIRE_FALSE(e1.runState->pendingEventReward.has_value());
        REQUIRE_FALSE(e1.runState->treasureCtx.has_value());
        REQUIRE_FALSE(e1.runState->shopCtx.has_value());
        REQUIRE_FALSE(e1.runState->eventCtx.has_value());
        REQUIRE_FALSE(e1.runState->deckSelectCtx.has_value());
        REQUIRE(e1.runState->potions.empty());
        REQUIRE(e1.runState->monsterList == e2.runState->monsterList);
        REQUIRE(e1.runState->eliteList == e2.runState->eliteList);
        REQUIRE(e1.runState->bossList == e2.runState->bossList);
        REQUIRE(e1.runState->eventList == e2.runState->eventList);
        REQUIRE(e1.runState->shrineList == e2.runState->shrineList);
        REQUIRE(mapDataEqual(e1.runState->map, e2.runState->map));
        REQUIRE_FALSE(e1.runState->map.empty());

        GameEngine e3;
        RunFlow f3;
        f3.startNewRun(e3, 2027, 0, CharacterId::IRONCLAD);
        REQUIRE_FALSE(mapDataEqual(e1.runState->map, e3.runState->map));
    }

    SECTION("MapGenerator uses mapRng deterministically and applies Asc1+ elite multiplier") {
        auto countType = [](const MapData& map, NodeType t) {
            int n = 0;
            for (const auto& row : map) {
                for (const auto& node : row) {
                    if (node.type == t) ++n;
                }
            }
            return n;
        };

        int elitesAsc0 = 0;
        int elitesAsc1 = 0;
        for (unsigned int seed = 1; seed <= 10; ++seed) {
            GameEngine e0, e1;
            RunFlow f0, f1;
            f0.startNewRun(e0, seed, 0, CharacterId::IRONCLAD);
            f1.startNewRun(e1, seed, 1, CharacterId::IRONCLAD);

            const auto& m0 = e0.runState->map;
            const auto& m1 = e1.runState->map;
            REQUIRE(m0.size() == m1.size());
            for (size_t y = 0; y < m0.size(); ++y) {
                REQUIRE(m0[y].size() == m1[y].size());
                for (size_t i = 0; i < m0[y].size(); ++i) {
                    REQUIRE(m0[y][i].x == m1[y][i].x);
                    REQUIRE(m0[y][i].next_x == m1[y][i].next_x);
                    REQUIRE(m0[y][i].type != NodeType::NONE);
                    REQUIRE(m1[y][i].type != NodeType::NONE);
                }
            }
            for (const auto& n : m0[0]) REQUIRE(n.type == NodeType::MONSTER);
            for (const auto& n : m0[8]) REQUIRE(n.type == NodeType::TREASURE);
            for (const auto& n : m0[14]) REQUIRE(n.type == NodeType::REST);

            elitesAsc0 += countType(m0, NodeType::ELITE);
            elitesAsc1 += countType(m1, NodeType::ELITE);
        }
        REQUIRE(elitesAsc1 > elitesAsc0);
    }

    SECTION("Full climb across multiple seeds covers rooms through Boss with clean exits") {
        std::set<NodeType> seenRooms;
        for (unsigned int seed : {11u, 37u, 73u, 109u, 251u}) {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, seed, 0, CharacterId::IRONCLAD);
            engine.runState->enableLogging = false;

            int steps = 0;
            while (engine.runState->phase != RunPhase::RUN_OVER && steps++ < 400) {
                auto& run = *engine.runState;
                if (run.phase == RunPhase::MAP) {
                    REQUIRE_FALSE(run.rewardCtx.has_value());
                    REQUIRE_FALSE(run.pendingEventReward.has_value());
                    REQUIRE_FALSE(run.treasureCtx.has_value());
                    REQUIRE_FALSE(run.shopCtx.has_value());
                    REQUIRE_FALSE(run.eventCtx.has_value());
                    REQUIRE_FALSE(run.deckSelectCtx.has_value());
                    auto reachable = flow.getReachableNodes(run);
                    REQUIRE_FALSE(reachable.empty());
                    // 优先访问未见过的房间类型，但保证始终沿合法路径推进
                    REQUIRE(flow.enterNode(engine, reachable.front().x, reachable.front().y));
                    seenRooms.insert(run.currentNodeType);
                } else if (run.phase == RunPhase::COMBAT) {
                    resolveCombatToEnd(engine, flow);
                } else {
                    driveNonCombatPhase(engine, flow);
                }
            }

            REQUIRE(engine.runState->phase == RunPhase::RUN_OVER);
            REQUIRE(engine.runState->isVictory);
            REQUIRE(engine.runState->currentMapY == RunFlow::kBossLayer);
            REQUIRE(engine.combatState == nullptr);
            REQUIRE_FALSE(engine.runState->eventCtx.has_value());
            REQUIRE_FALSE(engine.runState->pendingEventReward.has_value());
        }
        REQUIRE(seenRooms.count(NodeType::MONSTER) == 1);
        REQUIRE(seenRooms.count(NodeType::BOSS) == 1);
    }

    SECTION("Ascension start HP penalties apply in vanilla order") {
        const struct { int asc; int expectedHp; int expectedMaxHp; } cases[] = {
            {0, 80, 80},
            {6, 72, 80},
            {14, 68, 75},
        };
        for (const auto& tc : cases) {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, 77, tc.asc, CharacterId::IRONCLAD);
            REQUIRE(engine.runState->player->max_hp == tc.expectedMaxHp);
            REQUIRE(engine.runState->player->current_hp == tc.expectedHp);
        }
    }

    SECTION("PHASE_BATTLE_END drains queued actions before combat cleanup") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 78, 0, CharacterId::IRONCLAD);
        engine.runState->player->clearRelics(engine);
        engine.runState->player->current_hp = 50;
        auto node = flow.getReachableNodes(*engine.runState).front();
        REQUIRE(flow.enterNode(engine, node.x, node.y));
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_END, [](GameEngine& eng, void*) -> bool {
            eng.actionManager.addAction(std::make_unique<HealAction>(eng.combatState->player, 6));
            return true;
        });
        resolveCombatToEnd(engine, flow);
        REQUIRE(engine.runState->player->current_hp == 56);
    }

    SECTION("All monsters escaping skips combat reward and clears pendingEventReward") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 55, 0, CharacterId::IRONCLAD);
        auto reachable = flow.getReachableNodes(*engine.runState);
        REQUIRE(flow.enterNode(engine, reachable.front().x, reachable.front().y));
        REQUIRE(engine.runState->phase == RunPhase::COMBAT);
        engine.combatState->enableLogging = false;
        engine.runState->pendingEventReward = RewardContext{42, false, RelicId::TORII, false, {}, false, true};

        auto targets = engine.combatState->monsters;
        for (auto& m : targets) {
            engine.actionManager.addAction(std::make_unique<EscapeAction>(m));
        }
        // 触发战斗检查
        TestHelpers::tickCombatToEnd(engine, flow);

        REQUIRE(engine.runState->phase == RunPhase::MAP);
        REQUIRE_FALSE(engine.runState->lastCombatEarnedReward);
        REQUIRE_FALSE(engine.runState->rewardCtx.has_value());
        REQUIRE_FALSE(engine.runState->pendingEventReward.has_value());
    }
}

TEST_CASE("EncounterSystem respects pool exclusions, HP ranges, and event isolation", "[runflow][encounter]") {
    const ActEncounterPoolsDef& pools = getActEncounterPoolsDef(1);
    for (unsigned int seed : {1u, 17u, 99u, 1234u}) {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, seed, 10, CharacterId::IRONCLAD);
        const auto& run = *engine.runState;

        REQUIRE(static_cast<int>(run.monsterList.size()) == pools.weakCount + 1 + pools.strongCount);
        REQUIRE(static_cast<int>(run.eliteList.size()) == pools.eliteCount);
        REQUIRE(run.bossList.size() == 3);
        REQUIRE(std::set<EncounterId>(run.bossList.begin(), run.bossList.end()).size() == 3);

        for (size_t i = 0; i < run.monsterList.size(); ++i) {
            REQUIRE(run.monsterList[i] != EncounterId::THE_MUSHROOM_LAIR);
            if (i >= 1) REQUIRE(run.monsterList[i] != run.monsterList[i - 1]);
            if (i >= 2) REQUIRE(run.monsterList[i] != run.monsterList[i - 2]);
        }
        REQUIRE_FALSE(isBannedPair(run.monsterList[static_cast<size_t>(pools.weakCount - 1)],
                                   run.monsterList[static_cast<size_t>(pools.weakCount)]));

        for (size_t i = 0; i < run.eliteList.size(); ++i) {
            REQUIRE(run.eliteList[i] != EncounterId::THE_MUSHROOM_LAIR);
            if (i >= 1) REQUIRE(run.eliteList[i] != run.eliteList[i - 1]);
        }
        for (EncounterId b : run.bossList) {
            REQUIRE(b != EncounterId::THE_MUSHROOM_LAIR);
        }

        RandomManager rng(seed + 7);
        auto spawned = EncounterSystem::spawnEncounter(run.monsterList.front(), run.ascensionLevel, rng);
        REQUIRE_FALSE(spawned.empty());
        for (const auto& m : spawned) {
            const MonsterDef& def = getMonsterDef(m->monsterId);
            REQUIRE(m->max_hp >= def.hpMin[run.ascensionLevel]);
            REQUIRE(m->max_hp <= def.hpMax[run.ascensionLevel]);
            REQUIRE(m->current_hp == m->max_hp);
        }
    }
}

TEST_CASE("Reward, Rest, Treasure, and Shop enforce economy and returnPhase contracts", "[runflow][economy]") {
    SECTION("Reward card dedup, rarity pity clamp, claim guards, and leave cleanup") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 88, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        run.rareCardOffset = kEconomyConfig.rareCardOffsetMax;
        for (int i = 0; i < 40; ++i) {
            CardRarity r = RewardSystem::rollCardRarity(run, false);
            if (r == CardRarity::RARE) {
                REQUIRE(run.rareCardOffset == kEconomyConfig.rareCardOffsetInit);
            } else {
                REQUIRE(run.rareCardOffset <= kEconomyConfig.rareCardOffsetMax);
            }
        }

        run.rewardCtx = RewardSystem::buildCombatReward(run, false);
        run.phase = RunPhase::REWARD;
        REQUIRE(static_cast<int>(run.rewardCtx->cardChoices.size()) == kEconomyConfig.rewardCardCount);
        std::set<CardId> ids;
        for (const auto& c : run.rewardCtx->cardChoices) ids.insert(c->cardId);
        REQUIRE(ids.size() == run.rewardCtx->cardChoices.size());

        int goldBefore = run.gold;
        int expectedGold = run.rewardCtx->gold;
        REQUIRE(RunActions::claimGold(engine));
        REQUIRE_FALSE(RunActions::claimGold(engine));
        REQUIRE(run.gold == goldBefore + expectedGold);

        size_t deckBefore = run.masterDeck.size();
        REQUIRE(RunActions::pickRewardCard(engine, 0));
        REQUIRE_FALSE(RunActions::pickRewardCard(engine, 0));
        REQUIRE(run.masterDeck.size() == deckBefore + 1);

        REQUIRE(RunActions::leaveReward(engine));
        REQUIRE(run.phase == RunPhase::MAP);
        REQUIRE_FALSE(run.rewardCtx.has_value());
    }

    SECTION("Combat rewards drop potions with blizzard pity, elites drop unseen relics, and claimPotion respects full slots") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 77, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        // 强制未命中：不掉药且 +step
        run.potionChance = 0;
        auto missCtx = RewardSystem::buildCombatReward(run, false);
        REQUIRE(missCtx.potions.empty());
        REQUIRE(run.potionChance == kEconomyConfig.potionChanceStep);

        // 强制命中：掉药且 -step；精英必掉未见过遗物
        run.potionChance = 100;
        run.rewardCtx = RewardSystem::buildCombatReward(run, true);
        run.phase = RunPhase::REWARD;
        REQUIRE(run.rewardCtx->potions.size() == 1);
        REQUIRE(run.rewardCtx->potions[0].potion != PotionId::NONE);
        REQUIRE(run.potionChance == 100 - kEconomyConfig.potionChanceStep);
        REQUIRE(run.rewardCtx->relic != RelicId::NONE);
        REQUIRE(run.seenRelics.test(static_cast<size_t>(run.rewardCtx->relic)));
        REQUIRE(RunActions::claimRelic(engine));

        // 填满药水栏后 claimPotion 返回 false 且保留奖励，丢弃 1 瓶后可成功领取
        int maxSlots = RunActions::getMaxPotionSlots(run);
        while (static_cast<int>(run.potions.size()) < maxSlots) {
            REQUIRE(RunActions::obtainPotion(engine, createPotion(PotionId::FIRE_POTION)));
        }
        REQUIRE_FALSE(RunActions::claimPotion(engine));
        REQUIRE_FALSE(run.rewardCtx->potions[0].claimed);
        REQUIRE(RunActions::discardPotion(engine, 0));
        REQUIRE(RunActions::claimPotion(engine));
        REQUIRE_FALSE(RunActions::claimPotion(engine));
        REQUIRE(run.rewardCtx->potions[0].claimed);
        REQUIRE(static_cast<int>(run.potions.size()) == maxSlots);

        // 不做 clamp：模拟白兽雕像等场景下可降至负值
        run.potionChance = -10;
        auto negCtx = RewardSystem::buildCombatReward(run, false);
        REQUIRE(negCtx.potions.empty());
        REQUIRE(run.potionChance == -10 + kEconomyConfig.potionChanceStep);

        // 商店 3 件遗物同样写入 seenRelics，不重复出现
        auto shop = RewardSystem::buildShop(run);
        std::set<RelicId> shopRelics;
        for (const auto& s : shop.relics) {
            REQUIRE(shopRelics.insert(s.relic).second);
            REQUIRE(run.seenRelics.test(static_cast<size_t>(s.relic)));
        }
    }

    SECTION("Rest heals capped at max_hp and rejects unupgradeable cards") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 91, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        run.player->current_hp = 50;
        run.phase = RunPhase::REST;
        REQUIRE(RunActions::restHeal(engine));
        int expectedHeal = static_cast<int>(std::floor(run.player->max_hp * kEconomyConfig.restHealFraction));
        REQUIRE(run.player->current_hp == 50 + expectedHeal);
        REQUIRE(run.phase == RunPhase::MAP);

        size_t curseIdx = run.masterDeck.size();
        RunActions::addCardToMasterDeck(engine, createCard(CardId::INJURY));
        run.phase = RunPhase::REST;
        REQUIRE_FALSE(RunActions::restUpgradeCard(engine, curseIdx));
        REQUIRE(RunActions::restUpgradeCard(engine, 0));
        REQUIRE(run.masterDeck[0]->upgraded);
        REQUIRE_FALSE(RunActions::restUpgradeCard(engine, 0));
        REQUIRE(run.phase == RunPhase::MAP);
    }

    SECTION("Treasure opens into REWARD and excludes EVENT-rarity relics") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 123, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        run.treasureCtx = RewardSystem::buildTreasure(run);
        run.phase = RunPhase::TREASURE;
        REQUIRE(RunActions::openChest(engine));
        REQUIRE_FALSE(run.treasureCtx.has_value());
        REQUIRE(run.phase == RunPhase::REWARD);
        REQUIRE(run.rewardCtx.has_value());
        REQUIRE(run.rewardCtx->cardClaimed);
        REQUIRE(RunActions::claimRelic(engine));
        REQUIRE_FALSE(RunActions::claimRelic(engine));
        REQUIRE(RunActions::leaveReward(engine));
        REQUIRE(run.phase == RunPhase::MAP);

        // 抽干常规池后返回 RelicId::NONE，不重复且始终排除 EVENT 遗物
        std::set<RelicId> drawn;
        bool exhausted = false;
        for (int i = 0; i < 60; ++i) {
            RelicId r = RewardSystem::pickUnownedRelic(run, RelicRarity::COMMON, {}, run.rng.relicRng);
            if (r == RelicId::NONE) {
                exhausted = true;
                break;
            }
            REQUIRE(r != RelicId::GOLDEN_IDOL);
            REQUIRE(r != RelicId::ODD_MUSHROOM);
            REQUIRE(drawn.insert(r).second);
        }
        REQUIRE(exhausted);
    }

    SECTION("Shop enforces Asc16 pricing, card removal returns to SHOP, and guards reject invalid buys") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 144, 16, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        run.gold = 0;
        run.shopCtx = RewardSystem::buildShop(run);
        run.phase = RunPhase::SHOP;
        REQUIRE(run.shopCtx->cards.size() == 5);
        int onSaleCount = 0;
        for (const auto& s : run.shopCtx->cards) {
            if (s.onSale) onSaleCount++;
        }
        REQUIRE(onSaleCount == 1);
        REQUIRE(run.shopCtx->potions.size() == static_cast<size_t>(kEconomyConfig.shopPotionCount));
        REQUIRE(run.shopCtx->relics.size() == static_cast<size_t>(kEconomyConfig.shopRelicCount));
        REQUIRE(getRelicDef(run.shopCtx->relics.back().relic).rarity == RelicRarity::SHOP);
        REQUIRE(run.shopCtx->cardRemovalPrice ==
                static_cast<int>(std::round(kEconomyConfig.cardRemovalBaseCost * kAscensionTable[16].shopPriceMult)));
        REQUIRE_FALSE(RunActions::buyShopCard(engine, 0));

        run.gold = 1000;
        int prevRemovalCost = run.cardRemovalCost;
        REQUIRE(RunActions::buyShopCardRemoval(engine));
        REQUIRE(run.phase == RunPhase::DECK_SELECT);
        REQUIRE(run.cardRemovalCost == prevRemovalCost + kEconomyConfig.cardRemovalStep);
        REQUIRE_FALSE(RunActions::buyShopCardRemoval(engine));
        REQUIRE_FALSE(RunActions::completeDeckSelect(engine, {0, 0}));
        REQUIRE(RunActions::completeDeckSelect(engine, {0}));
        REQUIRE(run.phase == RunPhase::SHOP);
        REQUIRE_FALSE(run.shopCtx->cardRemovalAvailable);

        // 购买药水不超过上限
        int ascMaxSlots = kAscensionTable[16].maxPotionSlots;
        while (static_cast<int>(run.potions.size()) < ascMaxSlots) {
            run.potions.push_back(nullptr);
        }
        REQUIRE_FALSE(RunActions::buyShopPotion(engine, 0));
        REQUIRE(RunActions::leaveShop(engine));
        REQUIRE(run.phase == RunPhase::MAP);
        REQUIRE_FALSE(run.shopCtx.has_value());
    }
}

TEST_CASE("Out-of-combat HP loss, max HP loss, Parasite, GoldenIdol, and OddMushroom contracts",
          "[runflow][relic][curse]") {
    GameEngine engine;
    RunFlow flow;
    flow.startNewRun(engine, 314, 0, CharacterId::IRONCLAD);
    auto& run = *engine.runState;

    // TungstenRod 挡局外掉血，Torii 只挡 ATTACK 不挡局外掉血
    RunActions::grantRelic(engine, createRelic(RelicId::TUNGSTEN_ROD));
    RunActions::grantRelic(engine, createRelic(RelicId::TORII));
    run.player->current_hp = 80;
    REQUIRE(RunActions::loseHpOutOfCombat(engine, 5) == 4);
    REQUIRE(run.player->current_hp == 76);

    // decreaseMaxHp 不吃 TungstenRod，钳制 max_hp >= 1 且压低 current_hp
    run.player->max_hp = 80;
    run.player->current_hp = 80;
    size_t p1 = run.masterDeck.size();
    RunActions::addCardToMasterDeck(engine, createCard(CardId::PARASITE));
    REQUIRE(RunActions::openDeckSelect(engine, DeckSelectPurpose::REMOVE, RunPhase::MAP, 1, 1));
    REQUIRE(RunActions::completeDeckSelect(engine, {static_cast<int>(p1)}));
    REQUIRE(run.player->max_hp == 77);
    REQUIRE(run.player->current_hp == 77);

    size_t p2 = run.masterDeck.size();
    RunActions::addCardToMasterDeck(engine, createCard(CardId::PARASITE));
    REQUIRE(RunActions::openDeckSelect(engine, DeckSelectPurpose::TRANSFORM, RunPhase::MAP, 1, 1));
    REQUIRE(RunActions::completeDeckSelect(engine, {static_cast<int>(p2)}));
    REQUIRE(run.player->max_hp == 74);
    REQUIRE(run.masterDeck[p2]->cardId != CardId::PARASITE);

    run.player->decreaseMaxHp(999);
    REQUIRE(run.player->max_hp == 1);
    REQUIRE(run.player->current_hp == 1);

    // 致死局外掉血置 RUN_OVER 判负
    RunActions::loseHpOutOfCombat(engine, 10);
    REQUIRE(run.phase == RunPhase::RUN_OVER);
    REQUIRE_FALSE(run.isVictory);

    // GoldenIdol +25% 金币（round）；OddMushroom 仅防御方 1.25x 易伤
    flow.startNewRun(engine, 315, 0, CharacterId::IRONCLAD);
    engine.runState->gold = 0;
    RunActions::grantRelic(engine, createRelic(RelicId::GOLDEN_IDOL));
    RunActions::gainGold(engine, 25);
    REQUIRE(engine.runState->gold == 31);
    RunActions::gainGold(engine, 100);
    REQUIRE(engine.runState->gold == 156);

    RunActions::grantRelic(engine, createRelic(RelicId::ODD_MUSHROOM));
    auto enemy = std::make_shared<Monster>("Dummy", 50, MonsterId::CULTIST);
    auto vulnPlayer = createPower(PowerId::VULNERABLE, 2);
    auto vulnEnemy = createPower(PowerId::VULNERABLE, 2);
    engine.runState->player->addPower(vulnPlayer);
    enemy->addPower(vulnEnemy);
    REQUIRE(vulnPlayer->atDamageReceive(10.0f, DamageType::ATTACK, enemy.get()) == Catch::Approx(12.5f));
    REQUIRE(vulnEnemy->atDamageReceive(10.0f, DamageType::ATTACK, engine.runState->player.get()) == Catch::Approx(15.0f));
}

TEST_CASE("EventSystem routing, unknown-room ramp, and all registered event contracts", "[runflow][event]") {
    SECTION("All registered events construct via factory and initialize options") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 400, 0, CharacterId::IRONCLAD);
        REQUIRE(kMaxEventNumId == 24);
        for (size_t i = 1; i <= kMaxEventNumId; ++i) {
            const EventDef& def = kEventDefs[i];
            REQUIRE(def.valid);
            REQUIRE(createEvent(def.id) != nullptr);
            EventSystem::enterEvent(engine, def.id);
            REQUIRE(engine.runState->eventCtx.has_value());
            REQUIRE(engine.runState->eventCtx->eventId == def.id);
            REQUIRE_FALSE(engine.runState->eventCtx->options.empty());
        }
    }

    SECTION("rollUnknownRoom resets hit bucket and ramps others") {
        const struct { NodeType hit; } expectations[] = {
            {NodeType::MONSTER},
            {NodeType::MERCHANT},
            {NodeType::TREASURE},
            {NodeType::UNKNOWN},
        };
        std::set<NodeType> hitTypes;
        for (unsigned int seed = 1; seed < 500 && hitTypes.size() < 4; ++seed) {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, seed, 0, CharacterId::IRONCLAD);
            auto& run = *engine.runState;
            run.eventMonsterChance = 25;
            run.eventShopChance = 25;
            run.eventTreasureChance = 25;

            NodeType rolled = EventSystem::rollUnknownRoom(run);
            hitTypes.insert(rolled);
            REQUIRE(run.eventMonsterChance ==
                    ((rolled == NodeType::MONSTER) ? kEconomyConfig.eventMonsterChanceInit
                                                   : 25 + kEconomyConfig.eventMonsterChanceStep));
            REQUIRE(run.eventShopChance ==
                    ((rolled == NodeType::MERCHANT) ? kEconomyConfig.eventShopChanceInit
                                                    : 25 + kEconomyConfig.eventShopChanceStep));
            REQUIRE(run.eventTreasureChance ==
                    ((rolled == NodeType::TREASURE) ? kEconomyConfig.eventTreasureChanceInit
                                                    : 25 + kEconomyConfig.eventTreasureChanceStep));
        }
        for (const auto& ex : expectations) {
            REQUIRE(hitTypes.count(ex.hit) == 1);
        }

        // 上一间已是商店时本轮临时禁刷商店，但 eventShopChance 照常递增
        GameEngine shopGuardEngine;
        RunFlow shopGuardFlow;
        shopGuardFlow.startNewRun(shopGuardEngine, 501, 0, CharacterId::IRONCLAD);
        auto& srun = *shopGuardEngine.runState;
        srun.currentNodeType = NodeType::MERCHANT;
        srun.eventMonsterChance = 0;
        srun.eventShopChance = 100;
        srun.eventTreasureChance = 0;
        REQUIRE(EventSystem::rollUnknownRoom(srun) == NodeType::UNKNOWN);
        REQUIRE(srun.eventShopChance == 100 + kEconomyConfig.eventShopChanceStep);
    }

    SECTION("drawNextEvent honors EventSpawnRule predicates without discarding skipped events") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 402, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        run.shrineList.clear();
        run.specialOneTimeEventList.clear();
        run.eventList = {
            EventId::BIG_FISH,
            EventId::THE_CLERIC,
            EventId::MUSHROOMS,
            EventId::DEAD_ADVENTURER,
        };
        run.currentFloor = 6;
        run.gold = 20;

        REQUIRE(EventSystem::drawNextEvent(run) == EventId::BIG_FISH);
        REQUIRE(run.eventList.size() == 3);
        REQUIRE(EventSystem::drawNextEvent(run) == EventId::NONE);
        REQUIRE(run.eventList.size() == 3);

        run.currentFloor = 7;
        run.gold = 35;
        REQUIRE(EventSystem::drawNextEvent(run) == EventId::DEAD_ADVENTURER);
        REQUIRE(EventSystem::drawNextEvent(run) == EventId::MUSHROOMS);
        REQUIRE(EventSystem::drawNextEvent(run) == EventId::THE_CLERIC);
        REQUIRE(run.eventList.empty());
    }

    SECTION("Event DECK_SELECT round-trips through onDeckSelectReturned back to MAP") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 405, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        size_t deckBefore = run.masterDeck.size();
        EventSystem::enterEvent(engine, EventId::PURIFIER);
        run.phase = RunPhase::EVENT;
        REQUIRE(flow.chooseEventOption(engine, 0));
        REQUIRE(run.phase == RunPhase::DECK_SELECT);
        REQUIRE(run.deckSelectCtx->returnPhase == RunPhase::EVENT);
        REQUIRE(RunActions::completeDeckSelect(engine, {0}));
        REQUIRE(run.phase == RunPhase::MAP);
        REQUIRE_FALSE(run.eventCtx.has_value());
        REQUIRE(run.masterDeck.size() == deckBefore - 1);
    }

    SECTION("GoldenIdolEvent scales damage and max HP loss by ascension") {
        const struct { int asc; int expectedDmg; int expectedMaxHpLoss; } cases[] = {
            {0, 20, 6},
            {15, 28, 8},
        };
        for (const auto& tc : cases) {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, 410, tc.asc, CharacterId::IRONCLAD);
            auto& run = *engine.runState;
            run.player->max_hp = 80;
            run.player->current_hp = 80;

            EventSystem::enterEvent(engine, EventId::GOLDEN_IDOL_EVENT);
            run.phase = RunPhase::EVENT;
            REQUIRE(flow.chooseEventOption(engine, 0));
            REQUIRE(run.phase == RunPhase::EVENT);
            REQUIRE(run.eventCtx->stage == 1);
            REQUIRE(run.player->hasRelic(getRelicDef(RelicId::GOLDEN_IDOL).name));
            REQUIRE(run.eventCtx->auxValue == tc.expectedDmg);
            REQUIRE(run.eventCtx->auxValue2 == tc.expectedMaxHpLoss);
            REQUIRE(flow.chooseEventOption(engine, 2));
            REQUIRE(run.phase == RunPhase::MAP);
            REQUIRE(run.player->max_hp == 80 - tc.expectedMaxHpLoss);
        }
    }

    SECTION("Mushrooms spawns 3 Fungi Beasts with normal card reward and ODD_MUSHROOM relic") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 420, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        EventSystem::enterEvent(engine, EventId::MUSHROOMS);
        run.phase = RunPhase::EVENT;
        REQUIRE(flow.chooseEventOption(engine, 0));
        REQUIRE(run.phase == RunPhase::COMBAT);
        REQUIRE(engine.combatState->monsters.size() == 3);
        REQUIRE(run.pendingEventReward.has_value());
        REQUIRE(run.pendingEventReward->relic == RelicId::ODD_MUSHROOM);
        REQUIRE_FALSE(run.pendingEventReward->eliteCardReward);

        resolveCombatToEnd(engine, flow);
        REQUIRE(run.phase == RunPhase::REWARD);
        REQUIRE(run.rewardCtx->relic == RelicId::ODD_MUSHROOM);
        REQUIRE(run.rewardCtx->cardChoices.size() == static_cast<size_t>(kEconomyConfig.rewardCardCount));
    }

    SECTION("DeadAdventurer shuffles search rewards and includes elite combat gold") {
        bool triggered = false;
        bool sawGoldFirst = false;
        bool sawRelicFirst = false;
        bool sawNothingFirst = false;
        for (unsigned int seed = 1; seed < 200; ++seed) {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, seed, 0, CharacterId::IRONCLAD);
            auto& run = *engine.runState;
            EventSystem::enterEvent(engine, EventId::DEAD_ADVENTURER);
            run.phase = RunPhase::EVENT;

            int goldBefore = run.gold;
            size_t relicsBefore = run.player->getRelicCount();
            REQUIRE(flow.chooseEventOption(engine, 0));
            if (run.phase == RunPhase::EVENT) {
                if (run.gold > goldBefore) sawGoldFirst = true;
                else if (run.player->getRelicCount() > relicsBefore) sawRelicFirst = true;
                else sawNothingFirst = true;
            }
            while (run.phase == RunPhase::EVENT) {
                REQUIRE(flow.chooseEventOption(engine, 0));
            }
            if (run.phase == RunPhase::COMBAT) {
                triggered = true;
                REQUIRE(run.pendingEventReward.has_value());
                REQUIRE(run.pendingEventReward->eliteCardReward);
                bool claimedGold = (run.gold > goldBefore);
                int expectedMin = kEconomyConfig.eliteGoldRewardMin + (claimedGold ? 0 : kDeadAdventurerParams.goldReward);
                int expectedMax = kEconomyConfig.eliteGoldRewardMax + (claimedGold ? 0 : kDeadAdventurerParams.goldReward);
                REQUIRE(run.pendingEventReward->gold >= expectedMin);
                REQUIRE(run.pendingEventReward->gold <= expectedMax);
            }
        }
        REQUIRE(triggered);
        REQUIRE(sawGoldFirst);
        REQUIRE(sawRelicFirst);
        REQUIRE(sawNothingFirst);
    }

    SECTION("MatchAndKeep handles mismatch, match, attempt exhaustion, and Asc15 curse pairs") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 430, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        EventSystem::enterEvent(engine, EventId::MATCH_AND_KEEP);
        run.phase = RunPhase::EVENT;
        REQUIRE(run.eventCtx->matchBoard.size() == 12);
        REQUIRE(run.eventCtx->attempts == 5);
        std::map<CardId, int> counts;
        for (CardId cid : run.eventCtx->matchBoard) counts[cid]++;
        for (const auto& kv : counts) REQUIRE(kv.second % 2 == 0);

        int matchA = -1, matchB = -1, mismatchB = -1;
        for (int i = 0; i < 12; ++i) {
            for (int j = i + 1; j < 12; ++j) {
                if (run.eventCtx->matchBoard[i] == run.eventCtx->matchBoard[j] && matchA == -1) {
                    matchA = i;
                    matchB = j;
                }
                if (i == 0 && run.eventCtx->matchBoard[0] != run.eventCtx->matchBoard[j] && mismatchB == -1) {
                    mismatchB = j;
                }
            }
        }
        size_t deckBefore = run.masterDeck.size();
        REQUIRE(flow.chooseEventOption(engine, 0));
        REQUIRE_FALSE(run.eventCtx->options[0].enabled);
        REQUIRE(flow.chooseEventOption(engine, mismatchB));
        REQUIRE(run.eventCtx->options[0].enabled);
        REQUIRE(run.eventCtx->attempts == 4);
        REQUIRE(run.masterDeck.size() == deckBefore);

        CardId expectedCard = run.eventCtx->matchBoard[matchA];
        REQUIRE(flow.chooseEventOption(engine, matchA));
        REQUIRE(flow.chooseEventOption(engine, matchB));
        REQUIRE(run.eventCtx->attempts == 3);
        REQUIRE_FALSE(run.eventCtx->options[matchA].enabled);
        REQUIRE_FALSE(run.eventCtx->options[matchB].enabled);
        REQUIRE(run.masterDeck.size() == deckBefore + 1);
        REQUIRE(run.masterDeck.back()->cardId == expectedCard);

        for (int k = 0; k < 3; ++k) {
            std::vector<int> avail;
            for (int i = 0; i < 12; ++i) {
                if (run.eventCtx->options[i].enabled) avail.push_back(i);
            }
            REQUIRE(flow.chooseEventOption(engine, avail[0]));
            REQUIRE(flow.chooseEventOption(engine, avail[1]));
        }
        REQUIRE(run.phase == RunPhase::MAP);

        flow.startNewRun(engine, 431, 15, CharacterId::IRONCLAD);
        EventSystem::enterEvent(engine, EventId::MATCH_AND_KEEP);
        int curseSlots = 0;
        for (CardId cid : engine.runState->eventCtx->matchBoard) {
            if (getCardDef(cid).type == CardType::CURSE) curseSlots++;
        }
        REQUIRE(curseSlots == 4);
    }

    SECTION("LivingWall empty deck adds Leave fallback and chooseEventOption rejects invalid or disabled options") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 440, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        EventSystem::enterEvent(engine, EventId::LIVING_WALL);
        run.phase = RunPhase::EVENT;
        REQUIRE(run.eventCtx->options.size() == 3);

        run.masterDeck.clear();
        EventSystem::enterEvent(engine, EventId::LIVING_WALL);
        run.phase = RunPhase::EVENT;
        REQUIRE(run.eventCtx->options.size() == 4);
        REQUIRE_FALSE(run.eventCtx->options[0].enabled);
        REQUIRE_FALSE(run.eventCtx->options[1].enabled);
        REQUIRE_FALSE(run.eventCtx->options[2].enabled);
        REQUIRE(run.eventCtx->options[3].enabled);
        REQUIRE_FALSE(flow.chooseEventOption(engine, 0));
        REQUIRE(flow.chooseEventOption(engine, 3));
        REQUIRE(run.phase == RunPhase::MAP);

        run.gold = 0;
        EventSystem::enterEvent(engine, EventId::THE_CLERIC);
        run.phase = RunPhase::EVENT;
        REQUIRE_FALSE(run.eventCtx->options[0].enabled);
        REQUIRE_FALSE(flow.chooseEventOption(engine, 0));
        REQUIRE_FALSE(flow.chooseEventOption(engine, -1));
        REQUIRE_FALSE(flow.chooseEventOption(engine, 99));
        REQUIRE(run.phase == RunPhase::EVENT);
    }
}

TEST_CASE("Act 1 wrap-up: AscendersBane, out-of-combat potions, shop potion variance, and event relic tiers",
          "[runflow][economy][potion][relic]") {
    SECTION("Asc10 grants SOULBOUND AscendersBane excluded from curse pool and REMOVE/TRANSFORM selection") {
        GameEngine e9, e10;
        RunFlow f9, f10;
        f9.startNewRun(e9, 600, 9, CharacterId::IRONCLAD);
        f10.startNewRun(e10, 600, 10, CharacterId::IRONCLAD);

        auto hasBane = [](const RunState& r) {
            return std::any_of(r.masterDeck.begin(), r.masterDeck.end(),
                               [](const auto& c) { return c && c->cardId == CardId::ASCENDERS_BANE; });
        };
        REQUIRE_FALSE(hasBane(*e9.runState));
        REQUIRE(hasBane(*e10.runState));

        auto cursePool = RewardSystem::collectRewardPool(CardColor::CURSE, CardRarity::CURSE);
        REQUIRE(std::find(cursePool.begin(), cursePool.end(), CardId::ASCENDERS_BANE) == cursePool.end());

        auto& run = *e10.runState;
        for (DeckSelectPurpose purpose : {DeckSelectPurpose::REMOVE, DeckSelectPurpose::TRANSFORM}) {
            REQUIRE(RunActions::openDeckSelect(e10, purpose, RunPhase::MAP, 1, 1));
            for (size_t idx : run.deckSelectCtx->candidateIndices) {
                REQUIRE(run.masterDeck[idx]->cardId != CardId::ASCENDERS_BANE);
            }
            RunActions::clearTransientContexts(run);
            run.phase = RunPhase::MAP;
        }
    }

    SECTION("Out-of-combat potions allow only BloodPotion and FruitJuice outside combat") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 601, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        run.player->max_hp = 80;
        run.player->current_hp = 50;

        REQUIRE(RunActions::obtainPotion(engine, createPotion(PotionId::FIRE_POTION)));
        REQUIRE(RunActions::obtainPotion(engine, createPotion(PotionId::BLOOD_POTION)));
        REQUIRE(RunActions::obtainPotion(engine, createPotion(PotionId::FRUIT_JUICE)));

        REQUIRE_FALSE(RunActions::usePotionOutOfCombat(engine, 0));
        REQUIRE(run.potions.size() == 3);

        // 战斗中不允许走局外喝药入口
        engine.startCombat(std::make_shared<Monster>("Dummy", 30));
        REQUIRE_FALSE(RunActions::usePotionOutOfCombat(engine, 1));
        engine.endCombat();
        REQUIRE(run.potions.size() == 3);

        REQUIRE(RunActions::usePotionOutOfCombat(engine, 1));
        REQUIRE(run.player->current_hp == 66);
        REQUIRE(run.potions.size() == 2);

        REQUIRE(RunActions::usePotionOutOfCombat(engine, 1));
        REQUIRE(run.player->max_hp == 85);
        REQUIRE(run.potions.size() == 1);
    }

    SECTION("Shop potion prices honor +/-5% variance and rollRelicTier covers all three rarities") {
        const auto& econ = kEconomyConfig;
        for (int asc : {0, 16}) {
            float mult = kAscensionTable[asc].shopPriceMult;
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, 610 + static_cast<unsigned int>(asc), asc, CharacterId::IRONCLAD);
            auto shop = RewardSystem::buildShop(*engine.runState);
            REQUIRE(static_cast<int>(shop.potions.size()) == econ.shopPotionCount);
            for (const auto& s : shop.potions) {
                PotionRarity r = getPotionDef(s.potion).rarity;
                int base = (r == PotionRarity::UNCOMMON) ? econ.shopPotionUncommonPrice
                         : (r == PotionRarity::RARE)     ? econ.shopPotionRarePrice
                                                         : econ.shopPotionCommonPrice;
                int lo = static_cast<int>(std::round(static_cast<int>(std::round(base * 0.95f)) * mult));
                int hi = static_cast<int>(std::round(static_cast<int>(std::round(base * 1.05f)) * mult));
                REQUIRE(s.price >= lo);
                REQUIRE(s.price <= hi);
            }
        }

        RngEngine rng(620);
        std::set<RelicRarity> seenTiers;
        for (int i = 0; i < 120; ++i) {
            seenTiers.insert(RewardSystem::rollRelicTier(rng));
        }
        REQUIRE(seenTiers.count(RelicRarity::COMMON) == 1);
        REQUIRE(seenTiers.count(RelicRarity::UNCOMMON) == 1);
        REQUIRE(seenTiers.count(RelicRarity::RARE) == 1);
    }
}

TEST_CASE("Special one-time events, Pain, WarpedTongs, and face relics", "[run][event][relic]") {
    SECTION("specialOneTimeEventList enforces spawn predicates and draws without replacement") {
        GameEngine engine;
        RunFlow flow;
        TestHelpers::startSilentRun(engine, flow, 700, 10, CharacterId::IRONCLAD);
        auto& run = *engine.runState;

        REQUIRE(run.specialOneTimeEventList.size() == 7);

        // A10 开局仅含不可移除的 AscendersBane，不应触发 Fountain of Cleansing
        REQUIRE_FALSE(EventSystem::canSpawn(getEventDef(EventId::FOUNTAIN_OF_CLEANSING), run));
        RunActions::addCardToMasterDeck(engine, createCard(CardId::DECAY));
        REQUIRE(EventSystem::canSpawn(getEventDef(EventId::FOUNTAIN_OF_CLEANSING), run));

        run.gold = 49;
        REQUIRE_FALSE(EventSystem::canSpawn(getEventDef(EventId::THE_WOMAN_IN_BLUE), run));
        run.gold = 50;
        REQUIRE(EventSystem::canSpawn(getEventDef(EventId::THE_WOMAN_IN_BLUE), run));

        run.currentAct = 1;
        REQUIRE(EventSystem::canSpawn(getEventDef(EventId::FACE_TRADER), run));
        run.currentAct = 2;
        REQUIRE(EventSystem::canSpawn(getEventDef(EventId::FACE_TRADER), run));
        run.currentAct = 3;
        REQUIRE_FALSE(EventSystem::canSpawn(getEventDef(EventId::FACE_TRADER), run));

        run.currentAct = 1;
        run.currentFloor = 10;
        std::set<EventId> drawnSpecials;
        while (!run.specialOneTimeEventList.empty()) {
            EventId id = EventSystem::drawNextEvent(run);
            REQUIRE(id != EventId::NONE);
            if (getEventDef(id).pool == EventPool::SPECIAL) {
                REQUIRE(drawnSpecials.insert(id).second);
            }
        }
        REQUIRE(drawnSpecials.size() == 7);
    }

    SECTION("AccursedBlacksmith grants WarpedTongs and Pain with exact combat semantics") {
        GameEngine engine;
        RunFlow flow;
        TestHelpers::startSilentRun(engine, flow, 701, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        run.masterDeck = {createCard(CardId::STRIKE), createCard(CardId::DEFEND)};

        EventSystem::enterEvent(engine, EventId::ACCURSED_BLACKSMITH);
        run.phase = RunPhase::EVENT;
        REQUIRE(flow.chooseEventOption(engine, 1));
        REQUIRE(run.phase == RunPhase::MAP);
        REQUIRE(run.player->hasRelic(getRelicDef(RelicId::WARPED_TONGS).name));
        REQUIRE(run.masterDeck.size() == 3);
        REQUIRE(run.masterDeck.back()->cardId == CardId::PAIN);

        // 3 张牌起手全抽入：WarpedTongs 须在抽牌后升级 1 张可升级手牌（不升级 Pain，不污染 masterDeck）
        auto dummy = std::make_shared<Monster>("Dummy", 40);
        engine.startCombat(dummy);
        engine.combatState->enableLogging = false;
        CombatFlow cflow;
        TestHelpers::advanceCombatToPhase(engine, cflow, BattlePhase::PLAYER_ACTION, 10);
        auto& combat = *engine.combatState;
        REQUIRE(combat.hand.size() == 3);

        int upgradedCount = 0;
        std::shared_ptr<AbstractCard> defendCard;
        for (const auto& c : combat.hand) {
            if (c->upgraded) {
                REQUIRE(c->cardId != CardId::PAIN);
                ++upgradedCount;
            }
            if (c->cardId == CardId::DEFEND) defendCard = c;
        }
        REQUIRE(upgradedCount == 1);
        for (const auto& c : run.masterDeck) {
            REQUIRE_FALSE(c->upgraded);
        }

        // 打出 Defend 时 Pain 在手牌中触发扣 1 血（HP_LOSS 无视格挡）
        int hpBefore = combat.player->current_hp;
        REQUIRE(defendCard != nullptr);
        REQUIRE(PlayerActions::playCard(engine, cflow, defendCard, combat.player));
        REQUIRE(combat.player->current_hp == hpBefore - 1);
        engine.endCombat();
    }

    SECTION("BonfireElementals settles by offered card rarity and avoids soulbound-only softlock") {
        struct Case {
            CardId card;
            int expectedHp;
            int expectedMaxHp;
            bool expectsSpiritPoop;
        };
        const std::vector<Case> cases = {
            {CardId::INJURY, 50, 80, true},
            {CardId::STRIKE, 50, 80, false},
            {CardId::ANGER, 55, 80, false},
            {CardId::CARNAGE, 80, 80, false},
            {CardId::DEMON_FORM, 90, 90, false},
        };
        for (const auto& tc : cases) {
            GameEngine engine;
            RunFlow flow;
            TestHelpers::startSilentRun(engine, flow, 702, 0, CharacterId::IRONCLAD);
            auto& run = *engine.runState;
            run.player->max_hp = 80;
            run.player->current_hp = 50;
            run.masterDeck = {createCard(tc.card)};

            EventSystem::enterEvent(engine, EventId::BONFIRE_ELEMENTALS);
            run.phase = RunPhase::EVENT;
            REQUIRE(flow.chooseEventOption(engine, 0));
            REQUIRE(run.phase == RunPhase::DECK_SELECT);
            REQUIRE(RunActions::completeDeckSelect(engine, {0}));
            REQUIRE(run.phase == RunPhase::MAP);
            REQUIRE(run.player->current_hp == tc.expectedHp);
            REQUIRE(run.player->max_hp == tc.expectedMaxHp);
            REQUIRE(run.player->hasRelic(getRelicDef(RelicId::SPIRIT_POOP).name) == tc.expectsSpiritPoop);
        }

        // 全是 SOULBOUND 牌时应可正常离开，不软锁
        GameEngine engine;
        RunFlow flow;
        TestHelpers::startSilentRun(engine, flow, 703, 10, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        run.masterDeck = {createCard(CardId::ASCENDERS_BANE)};
        EventSystem::enterEvent(engine, EventId::BONFIRE_ELEMENTALS);
        run.phase = RunPhase::EVENT;
        REQUIRE(run.eventCtx->options[0].enabled);
        REQUIRE(flow.chooseEventOption(engine, 0));
        REQUIRE(run.phase == RunPhase::MAP);
    }

    SECTION("FountainOfCleansing removes removable curses and keeps AscendersBane") {
        GameEngine engine;
        RunFlow flow;
        TestHelpers::startSilentRun(engine, flow, 704, 10, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        int initialMaxHp = run.player->max_hp;
        RunActions::addCardToMasterDeck(engine, createCard(CardId::DECAY));
        RunActions::addCardToMasterDeck(engine, createCard(CardId::PARASITE));

        EventSystem::enterEvent(engine, EventId::FOUNTAIN_OF_CLEANSING);
        run.phase = RunPhase::EVENT;
        REQUIRE(flow.chooseEventOption(engine, 0));
        REQUIRE(run.phase == RunPhase::MAP);

        bool hasBane = false;
        for (const auto& c : run.masterDeck) {
            if (c->cardId == CardId::ASCENDERS_BANE) hasBane = true;
            REQUIRE(c->cardId != CardId::DECAY);
            REQUIRE(c->cardId != CardId::PARASITE);
        }
        REQUIRE(hasBane);
        REQUIRE(run.player->max_hp == initialMaxHp - 3);
    }

    SECTION("Lab and TheWomanInBlue produce multi-potion rewards and A15 leave damage") {
        for (int asc : {0, 15}) {
            GameEngine engine;
            RunFlow flow;
            TestHelpers::startSilentRun(engine, flow, 710 + static_cast<unsigned int>(asc), asc, CharacterId::IRONCLAD);
            auto& run = *engine.runState;
            EventSystem::enterEvent(engine, EventId::LAB);
            run.phase = RunPhase::EVENT;
            REQUIRE(flow.chooseEventOption(engine, 0));
            REQUIRE(run.phase == RunPhase::REWARD);
            REQUIRE(static_cast<int>(run.rewardCtx->potions.size()) == (asc >= 15 ? 2 : 3));
            REQUIRE(RunActions::claimPotion(engine, 0));
            REQUIRE(RunActions::claimPotion(engine, 1));
            REQUIRE(run.potions.size() == 2);
        }

        GameEngine e0, e15;
        RunFlow f0, f15;
        TestHelpers::startSilentRun(e0, f0, 712, 0, CharacterId::IRONCLAD);
        TestHelpers::startSilentRun(e15, f15, 712, 15, CharacterId::IRONCLAD);
        e0.runState->gold = 100;
        e15.runState->gold = 100;

        EventSystem::enterEvent(e0, EventId::THE_WOMAN_IN_BLUE);
        e0.runState->phase = RunPhase::EVENT;
        REQUIRE(f0.chooseEventOption(e0, 2));
        REQUIRE(e0.runState->gold == 60);
        REQUIRE(e0.runState->rewardCtx->potions.size() == 3);

        int hpBefore = e15.runState->player->current_hp;
        int expectedDmg = static_cast<int>(std::ceil(e15.runState->player->max_hp * 0.05f));
        EventSystem::enterEvent(e15, EventId::THE_WOMAN_IN_BLUE);
        e15.runState->phase = RunPhase::EVENT;
        REQUIRE(f15.chooseEventOption(e15, 3));
        REQUIRE(e15.runState->player->current_hp == hpBefore - expectedDmg);
        REQUIRE(e15.runState->phase == RunPhase::MAP);
    }

    SECTION("WeMeetAgain tracks PotionId across shifts and rejects missing target potion") {
        // 喝掉非目标药水造成紧凑数组前移后，仍能正确交出目标药水换遗物
        GameEngine eShift;
        RunFlow fShift;
        TestHelpers::startSilentRun(eShift, fShift, 720, 0, CharacterId::IRONCLAD);
        auto& rShift = *eShift.runState;
        REQUIRE(RunActions::obtainPotion(eShift, createPotion(PotionId::FRUIT_JUICE)));
        REQUIRE(RunActions::obtainPotion(eShift, createPotion(PotionId::BLOOD_POTION)));
        EventSystem::enterEvent(eShift, EventId::WE_MEET_AGAIN);
        rShift.phase = RunPhase::EVENT;
        PotionId targetPid = static_cast<PotionId>(rShift.eventCtx->auxValue);
        size_t otherIdx = (rShift.potions[0]->potionId == targetPid) ? 1 : 0;
        size_t relicsBefore = rShift.player->getRelicCount();
        REQUIRE(RunActions::usePotionOutOfCombat(eShift, otherIdx));
        REQUIRE(fShift.chooseEventOption(eShift, 0));
        REQUIRE(rShift.phase == RunPhase::MAP);
        REQUIRE(rShift.potions.empty());
        REQUIRE(rShift.player->getRelicCount() == relicsBefore + 1);

        // 先喝掉目标药水再选交药：不给白嫖遗物，正常结束事件
        GameEngine eGone;
        RunFlow fGone;
        TestHelpers::startSilentRun(eGone, fGone, 721, 0, CharacterId::IRONCLAD);
        auto& rGone = *eGone.runState;
        REQUIRE(RunActions::obtainPotion(eGone, createPotion(PotionId::FRUIT_JUICE)));
        EventSystem::enterEvent(eGone, EventId::WE_MEET_AGAIN);
        rGone.phase = RunPhase::EVENT;
        size_t relicsBeforeGone = rGone.player->getRelicCount();
        REQUIRE(RunActions::usePotionOutOfCombat(eGone, 0));
        REQUIRE(fGone.chooseEventOption(eGone, 0));
        REQUIRE(rGone.phase == RunPhase::MAP);
        REQUIRE(rGone.player->getRelicCount() == relicsBeforeGone);
    }

    SECTION("FaceTrader and all five face relics enforce exact effects") {
        // Touch 掉血加金（A0: 75，A15: 50）
        for (int asc : {0, 15}) {
            GameEngine engine;
            RunFlow flow;
            TestHelpers::startSilentRun(engine, flow, 730 + static_cast<unsigned int>(asc), asc, CharacterId::IRONCLAD);
            auto& run = *engine.runState;
            run.gold = 100;
            int hpBefore = run.player->current_hp;
            int expectedDmg = std::max(1, run.player->max_hp / 10);
            EventSystem::enterEvent(engine, EventId::FACE_TRADER);
            run.phase = RunPhase::EVENT;
            REQUIRE(flow.chooseEventOption(engine, 0));
            REQUIRE(run.player->current_hp == hpBefore - expectedDmg);
            REQUIRE(run.gold == 100 + (asc >= 15 ? 50 : 75));
        }

        // Trade 只发未拥有的脸
        GameEngine eTrade;
        RunFlow fTrade;
        TestHelpers::startSilentRun(eTrade, fTrade, 732, 0, CharacterId::IRONCLAD);
        for (RelicId rid : {RelicId::CULTIST_MASK, RelicId::FACE_OF_CLERIC,
                            RelicId::GREMLIN_MASK, RelicId::NLOTHS_MASK}) {
            RunActions::grantRelic(eTrade, createRelic(rid));
        }
        EventSystem::enterEvent(eTrade, EventId::FACE_TRADER);
        eTrade.runState->phase = RunPhase::EVENT;
        REQUIRE(fTrade.chooseEventOption(eTrade, 1));
        REQUIRE(eTrade.runState->player->hasRelic(getRelicDef(RelicId::SSSERPENT_HEAD).name));

        // 战前虚弱（GremlinMask）+ 战后 +1 最大生命（FaceOfCleric）
        auto& rFace = *eTrade.runState;
        int maxHpBefore = rFace.player->max_hp;
        eTrade.startCombat(std::make_shared<Monster>("Weakling", 1));
        eTrade.combatState->enableLogging = false;
        CombatFlow cflow;
        TestHelpers::advanceCombatToPhase(eTrade, cflow, BattlePhase::PLAYER_ACTION, 10);
        auto weakPow = eTrade.combatState->player->getPower(PowerId::WEAK);
        REQUIRE(weakPow != nullptr);
        REQUIRE(weakPow->getAmount() == 1);
        eTrade.combatState->monsters[0]->current_hp = 0;
        eTrade.combatState->hasKilledMonster = true;
        cflow.setPhase(BattlePhase::BATTLE_END);
        cflow.tick(eTrade);
        eTrade.endCombat();
        REQUIRE(rFace.player->max_hp == maxHpBefore + 1);

        // NlothsMask 只吞掉下一个非 Boss 宝箱的遗物，保留金币并耗尽 counter = -2
        rFace.treasureCtx = TreasureContext{ChestSize::MEDIUM, false, 45, RelicId::TORII};
        rFace.phase = RunPhase::TREASURE;
        REQUIRE(RunActions::openChest(eTrade));
        REQUIRE(rFace.rewardCtx->gold == 45);
        REQUIRE(rFace.rewardCtx->relic == RelicId::NONE);
        REQUIRE(RunActions::leaveReward(eTrade));
        rFace.treasureCtx = TreasureContext{ChestSize::MEDIUM, false, 30, RelicId::TORII};
        rFace.phase = RunPhase::TREASURE;
        REQUIRE(RunActions::openChest(eTrade));
        REQUIRE(rFace.rewardCtx->relic == RelicId::TORII);
        REQUIRE(RunActions::leaveReward(eTrade));

        // SsserpentHead 进真正的 UNKNOWN 事件房时 +50 金币
        rFace.eventMonsterChance = 0;
        rFace.eventShopChance = 0;
        rFace.eventTreasureChance = 0;
        int goldBefore = rFace.gold;
        auto reachable = fTrade.getReachableNodes(rFace);
        REQUIRE_FALSE(reachable.empty());
        rFace.map[0].clear();
        MapNode evNode;
        evNode.x = reachable[0].x;
        evNode.y = 0;
        evNode.type = NodeType::UNKNOWN;
        evNode.next_x.push_back(0);
        rFace.map[0].push_back(evNode);
        REQUIRE(fTrade.enterNode(eTrade, evNode.x, 0));
        REQUIRE(rFace.gold == goldBefore + 50);
    }
}
