#include <catch_amalgamated.hpp>
#include <cmath>
#include <set>
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/room/EventSystem.h"
#include "src/test/TestHelpers.h"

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
