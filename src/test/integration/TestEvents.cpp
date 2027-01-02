#include <catch_amalgamated.hpp>
#include <algorithm>
#include <cmath>
#include <set>
#include <vector>
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/potion/Potions.h"
#include "src/power/Powers.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"
#include "src/room/Events.h"
#include "src/system/RewardSystem.h"
#include "src/test/TestHelpers.h"

using TestHelpers::resolveCombatToEnd;

TEST_CASE("WheelOfChange covers all six outcomes including DeckSelect and lethal damage", "[event][wheel][integration]") {
    std::set<std::string> seen;

    for (unsigned int seed = 1; seed < 200 && seen.size() < 6; ++seed) {
        GameEngine engine;
        RunFlow flow;
        TestHelpers::startSilentRun(engine, flow, seed, 0, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        RunActions::loseHpOutOfCombat(engine, 20);
        int hpBefore = run.player->current_hp;
        int goldBefore = run.gold;
        size_t relicsBefore = run.player->getRelicCount();
        size_t deckBefore = run.masterDeck.size();

        EventSystem::enterEvent(engine, EventId::WHEEL_OF_CHANGE);
        run.phase = RunPhase::EVENT;
        REQUIRE(flow.chooseEventOption(engine, 0));

        if (run.phase == RunPhase::DECK_SELECT) {
            seen.insert("remove");
            REQUIRE(run.deckSelectCtx->returnPhase == RunPhase::EVENT);
            REQUIRE(RunActions::completeDeckSelect(engine, {0}));
            REQUIRE(run.phase == RunPhase::MAP);
            REQUIRE(run.masterDeck.size() == deckBefore - 1);
        } else if (run.gold > goldBefore) {
            seen.insert("gold");
            REQUIRE(run.phase == RunPhase::MAP);
            REQUIRE(run.gold == goldBefore + kWheelOfChangeParams.goldAct1);
        } else if (run.player->getRelicCount() > relicsBefore) {
            seen.insert("relic");
            REQUIRE(run.phase == RunPhase::MAP);
        } else if (run.player->current_hp == run.player->max_hp) {
            seen.insert("heal");
            REQUIRE(run.phase == RunPhase::MAP);
        } else if (run.masterDeck.size() == deckBefore + 1) {
            seen.insert("curse");
            REQUIRE(run.phase == RunPhase::MAP);
            REQUIRE(run.masterDeck.back()->cardId == CardId::DECAY);
        } else {
            seen.insert("damage");
            REQUIRE(run.phase == RunPhase::MAP);
            int expectedDmg = static_cast<int>(std::round(run.player->max_hp * kWheelOfChangeParams.hpLossPctAsc0));
            REQUIRE(run.player->current_hp == hpBefore - expectedDmg);
        }
    }

    REQUIRE(seen.size() == 6);

    bool hitLethal = false;
    for (unsigned int seed = 1; seed < 200 && !hitLethal; ++seed) {
        GameEngine engine;
        RunFlow flow;
        TestHelpers::startSilentRun(engine, flow, seed, 15, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        RunActions::loseHpOutOfCombat(engine, run.player->current_hp - 1);
        EventSystem::enterEvent(engine, EventId::WHEEL_OF_CHANGE);
        run.phase = RunPhase::EVENT;
        REQUIRE(flow.chooseEventOption(engine, 0));
        if (run.phase == RunPhase::RUN_OVER) {
            hitLethal = true;
            REQUIRE_FALSE(run.isVictory);
            REQUIRE(run.player->current_hp == 0);
        }
    }
    REQUIRE(hitLethal);
}

TEST_CASE("ScrapOoze escalates damage, grants relic on success, and halts on death", "[event][scrap_ooze][integration]") {
    SECTION("Repeated reaches escalate damage until relic is obtained") {
        bool sawMultiAttempt = false;
        for (unsigned int seed = 1; seed < 100 && !sawMultiAttempt; ++seed) {
            GameEngine engine;
            RunFlow flow;
            TestHelpers::startSilentRun(engine, flow, seed, 0, CharacterId::IRONCLAD);
            auto& run = *engine.runState;
            size_t relicsBefore = run.player->getRelicCount();
            int expectedHp = run.player->current_hp;
            int attempts = 0;

            EventSystem::enterEvent(engine, EventId::SCRAP_OOZE);
            run.phase = RunPhase::EVENT;
            while (run.phase == RunPhase::EVENT) {
                expectedHp -= (kScrapOozeParams.baseDamageAsc0 + attempts);
                REQUIRE(flow.chooseEventOption(engine, 0));
                REQUIRE(run.player->current_hp == expectedHp);
                attempts++;
            }
            REQUIRE(run.phase == RunPhase::MAP);
            REQUIRE(run.player->getRelicCount() == relicsBefore + 1);
            if (attempts >= 2) {
                sawMultiAttempt = true;
            }
        }
        REQUIRE(sawMultiAttempt);
    }

    SECTION("Lethal reach transitions to RUN_OVER without granting a relic") {
        GameEngine engine;
        RunFlow flow;
        TestHelpers::startSilentRun(engine, flow, 1, 15, CharacterId::IRONCLAD);
        auto& run = *engine.runState;
        RunActions::loseHpOutOfCombat(engine, run.player->current_hp - 1);
        size_t relicsBefore = run.player->getRelicCount();

        EventSystem::enterEvent(engine, EventId::SCRAP_OOZE);
        run.phase = RunPhase::EVENT;
        REQUIRE(flow.chooseEventOption(engine, 0));
        REQUIRE(run.phase == RunPhase::RUN_OVER);
        REQUIRE_FALSE(run.isVictory);
        REQUIRE(run.player->getRelicCount() == relicsBefore);
    }
}

TEST_CASE("WorldOfGoop clamps gold loss at zero and handles lethal gold gathering", "[event][world_of_goop][integration]") {
    GameEngine engine;
    RunFlow flow;
    TestHelpers::startSilentRun(engine, flow, 10, 0, CharacterId::IRONCLAD);
    auto& run = *engine.runState;
    int hpBefore = run.player->current_hp;
    int goldBefore = run.gold;

    EventSystem::enterEvent(engine, EventId::WORLD_OF_GOOP);
    run.phase = RunPhase::EVENT;
    REQUIRE(flow.chooseEventOption(engine, 0));
    REQUIRE(run.phase == RunPhase::MAP);
    REQUIRE(run.gold == goldBefore + kWorldOfGoopParams.goldGain);
    REQUIRE(run.player->current_hp == hpBefore - kWorldOfGoopParams.damage);

    RunActions::loseGold(engine, run.gold - 3);
    REQUIRE(run.gold == 3);
    EventSystem::enterEvent(engine, EventId::WORLD_OF_GOOP);
    run.phase = RunPhase::EVENT;
    REQUIRE(run.eventCtx->auxValue == 3);
    REQUIRE(flow.chooseEventOption(engine, 1));
    REQUIRE(run.phase == RunPhase::MAP);
    REQUIRE(run.gold == 0);

    RunActions::loseHpOutOfCombat(engine, run.player->current_hp - 1);
    EventSystem::enterEvent(engine, EventId::WORLD_OF_GOOP);
    run.phase = RunPhase::EVENT;
    REQUIRE(flow.chooseEventOption(engine, 0));
    REQUIRE(run.phase == RunPhase::RUN_OVER);
    REQUIRE_FALSE(run.isVictory);
}

TEST_CASE("ShiningLight upgrades up to two cards and stops cleanly on empty or lethal runs", "[event][shining_light][integration]") {
    GameEngine engine;
    RunFlow flow;
    TestHelpers::startSilentRun(engine, flow, 20, 0, CharacterId::IRONCLAD);
    auto& run = *engine.runState;
    int hpBefore = run.player->current_hp;
    int expectedDmg = static_cast<int>(std::round(run.player->max_hp * kShiningLightParams.hpLossPctAsc0));

    EventSystem::enterEvent(engine, EventId::SHINING_LIGHT);
    run.phase = RunPhase::EVENT;
    REQUIRE(flow.chooseEventOption(engine, 0));
    REQUIRE(run.phase == RunPhase::MAP);
    REQUIRE(run.player->current_hp == hpBefore - expectedDmg);

    int upgraded = 0;
    for (const auto& c : run.masterDeck) {
        if (c->upgraded) ++upgraded;
    }
    REQUIRE(upgraded == kShiningLightParams.upgradeCount);

    // 仅剩 1 张可升级牌时安全升级那 1 张；全部已升级时不崩溃
    while (run.masterDeck.size() > 1) {
        RunActions::removeCardFromMasterDeck(engine, run.masterDeck.size() - 1);
    }
    REQUIRE_FALSE(run.masterDeck[0]->upgraded);
    EventSystem::enterEvent(engine, EventId::SHINING_LIGHT);
    run.phase = RunPhase::EVENT;
    REQUIRE(flow.chooseEventOption(engine, 0));
    REQUIRE(run.masterDeck[0]->upgraded);

    EventSystem::enterEvent(engine, EventId::SHINING_LIGHT);
    run.phase = RunPhase::EVENT;
    REQUIRE(flow.chooseEventOption(engine, 0));
    REQUIRE(run.phase == RunPhase::MAP);

    // 致死时不升级剩余牌
    auto fresh = createCard(CardId::STRIKE);
    RunActions::addCardToMasterDeck(engine, fresh);
    RunActions::loseHpOutOfCombat(engine, run.player->current_hp - 1);
    EventSystem::enterEvent(engine, EventId::SHINING_LIGHT);
    run.phase = RunPhase::EVENT;
    REQUIRE(flow.chooseEventOption(engine, 0));
    REQUIRE(run.phase == RunPhase::RUN_OVER);
    REQUIRE_FALSE(fresh->upgraded);
}

TEST_CASE("GoldenWing gates gold option by attack damage and round-trips removal", "[event][golden_wing][integration]") {
    GameEngine engine;
    RunFlow flow;
    TestHelpers::startSilentRun(engine, flow, 30, 0, CharacterId::IRONCLAD);
    auto& run = *engine.runState;

    // Ironclad 初始最大伤害为 BASH（8 < 10）应禁用选项 1；升级 BASH+（10 == 门槛）后启用
    EventSystem::enterEvent(engine, EventId::GOLDEN_WING);
    run.phase = RunPhase::EVENT;
    REQUIRE_FALSE(run.eventCtx->options[1].enabled);
    REQUIRE_FALSE(flow.chooseEventOption(engine, 1));

    size_t deckBefore = run.masterDeck.size();
    int hpBefore = run.player->current_hp;
    REQUIRE(flow.chooseEventOption(engine, 0));
    REQUIRE(run.phase == RunPhase::DECK_SELECT);
    REQUIRE(run.player->current_hp == hpBefore - kGoldenWingParams.damage);
    REQUIRE(RunActions::completeDeckSelect(engine, {0}));
    REQUIRE(run.phase == RunPhase::MAP);
    REQUIRE(run.masterDeck.size() == deckBefore - 1);

    size_t bashIdx = run.masterDeck.size();
    for (size_t i = 0; i < run.masterDeck.size(); ++i) {
        if (run.masterDeck[i]->cardId == CardId::BASH) {
            bashIdx = i;
            break;
        }
    }
    REQUIRE(bashIdx < run.masterDeck.size());
    REQUIRE(RunActions::upgradeCardInMasterDeck(engine, bashIdx));

    EventSystem::enterEvent(engine, EventId::GOLDEN_WING);
    run.phase = RunPhase::EVENT;
    REQUIRE(run.eventCtx->options[1].enabled);
    int goldBefore = run.gold;
    REQUIRE(flow.chooseEventOption(engine, 1));
    REQUIRE(run.phase == RunPhase::MAP);
    REQUIRE(run.gold >= goldBefore + kGoldenWingParams.goldMin);
    REQUIRE(run.gold <= goldBefore + kGoldenWingParams.goldMax);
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
        rFace.treasureCtx = TreasureContext{ChestSize::MEDIUM, false, 45, RelicRarity::COMMON};
        rFace.phase = RunPhase::TREASURE;
        REQUIRE(RunActions::openChest(eTrade));
        REQUIRE(rFace.rewardCtx->gold == 45);
        REQUIRE(rFace.rewardCtx->relic == RelicId::NONE);
        REQUIRE(RunActions::leaveReward(eTrade));
        rFace.treasureCtx = TreasureContext{ChestSize::MEDIUM, false, 30, RelicRarity::COMMON};
        rFace.phase = RunPhase::TREASURE;
        REQUIRE(RunActions::openChest(eTrade));
        REQUIRE(rFace.rewardCtx->relic != RelicId::NONE);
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
