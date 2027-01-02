#include <catch_amalgamated.hpp>
#include <algorithm>
#include "src/action/CardPlayActions.h"
#include "src/action/CombatActions.h"
#include "src/action/PlayerActions.h"
#include "src/card/Cards.h"
#include "src/relic/Relics.h"
#include "src/test/TestHelpers.h"

TEST_CASE("Curse cards resolve end-of-turn effects and interactions with Ethereal and Block", "[curse][unit]") {
    SECTION("Regret counts cards still in hand before Ethereal exhaust and routes through TungstenRod") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        int initHp = p->current_hp;
        int playing = 0, played = 0, discarded = 0, exhausted = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYING, [&](GameEngine&, void*) { ++playing; return true; });
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED, [&](GameEngine&, void*) { ++played; return true; });
        engine.eventBus.subscribe(EventType::ON_CARD_DISCARDED, [&](GameEngine&, void*) { ++discarded; return true; });
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED, [&](GameEngine&, void*) { ++exhausted; return true; });

        p->addRelic(createRelic(RelicId::TUNGSTEN_ROD), engine);
        engine.combatState->hand = {
            createCard(CardId::REGRET),
            createCard(CardId::DAZED),
            createCard(CardId::STRIKE),
        };

        // Regret 结算时手牌仍含未消耗的 Dazed（3 张）；TungstenRod 使直接掉血 -1 → 2 点
        PlayerActions::endTurn(engine, flow);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);

        REQUIRE(p->current_hp == initHp - 2);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::DAZED);
        REQUIRE(playing == 0);
        REQUIRE(played == 0);
        REQUIRE(discarded == 1);
        REQUIRE(exhausted == 1);
    }

    SECTION("Decay deals blockable THORNS damage silently at end of turn") {
        struct Case { int initBlock; int expectedHpLoss; int expectedBlock; };
        const Case cases[] = {
            {0, 2, 0},
            {1, 1, 0},
            {5, 0, 3},
        };
        for (const auto& tc : cases) {
            auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto p = engine.combatState->player;
            int initHp = p->current_hp;
            int discarded = 0;
            engine.eventBus.subscribe(EventType::ON_CARD_DISCARDED, [&](GameEngine&, void*) { ++discarded; return true; });

            if (tc.initBlock > 0) {
                engine.actionManager.addAction(std::make_unique<GainBlockAction>(p, tc.initBlock));
                engine.actionManager.executeUntilBlocked(engine, flow);
            }
            engine.combatState->hand = {createCard(CardId::DECAY)};

            engine.eventBus.publish(EventType::PHASE_PLAYER_TURN_END, engine);
            engine.actionManager.executeUntilBlocked(engine, flow);

            REQUIRE(p->current_hp == initHp - tc.expectedHpLoss);
            REQUIRE(p->block == tc.expectedBlock);
            REQUIRE(engine.combatState->discardPile.size() == 1);
            REQUIRE(engine.combatState->discardPile[0]->cardId == CardId::DECAY);
            REQUIRE(discarded == 0);
        }
    }

    SECTION("Doubt Weak and Shame Frail persist into the player's next turn then expire") {
        struct Case { CardId curse; PowerId expectedPower; };
        const Case cases[] = {
            {CardId::DOUBT, PowerId::WEAK},
            {CardId::SHAME, PowerId::FRAIL},
        };
        for (const auto& tc : cases) {
            auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto p = engine.combatState->player;
            // 放 5 张 Strike 在抽牌堆，避免第 2 回合洗牌把同一张诅咒抽回再次触发
            for (int i = 0; i < 5; ++i) {
                engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
            }
            engine.combatState->hand = {createCard(tc.curse)};

            PlayerActions::endTurn(engine, flow);
            TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
            REQUIRE(p->getPower(tc.expectedPower) != nullptr);
            REQUIRE(p->getPower(tc.expectedPower)->getAmount() == 1);

            PlayerActions::endTurn(engine, flow);
            TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
            REQUIRE(p->getPower(tc.expectedPower) == nullptr);
        }
    }

    SECTION("Clumsy is unplayable and exhausts at turn end emitting ON_CARD_EXHAUSTED") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto clumsy = createCard(CardId::CLUMSY);
        int exhausted = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED, [&](GameEngine&, void*) { ++exhausted; return true; });
        engine.combatState->hand = {clumsy};

        REQUIRE_FALSE(PlayerActions::playCard(engine, flow, clumsy, nullptr));
        PlayerActions::endTurn(engine, flow);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);

        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::CLUMSY);
        REQUIRE(exhausted == 1);
    }

    SECTION("Normality caps plays at 3 per turn while in hand and resets next turn") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100), 901);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto target = combat.monsters[0];
        combat.player->resetEnergy(10);

        auto norm = createCard(CardId::NORMALITY);
        auto s1 = createCard(CardId::STRIKE);
        auto s2 = createCard(CardId::STRIKE);
        auto s3 = createCard(CardId::STRIKE);
        auto s4 = createCard(CardId::STRIKE);
        auto inflame = createCard(CardId::INFLAME);
        combat.hand = {norm, s1, s2, s3, s4};
        combat.drawPile = {inflame};

        REQUIRE_FALSE(PlayerActions::playCard(engine, flow, norm, nullptr));
        REQUIRE(PlayerActions::playCard(engine, flow, s1, target));
        REQUIRE(PlayerActions::playCard(engine, flow, s2, target));
        REQUIRE(PlayerActions::playCard(engine, flow, s3, target));
        REQUIRE(combat.cardsPlayedThisTurn == 3);
        REQUIRE_FALSE(PlayerActions::playCard(engine, flow, s4, target));

        // 第 4 张通过翻牌打出能力牌时被拦截，进弃牌堆而非蒸发
        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(false));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(combat.player->getPower(PowerId::STRENGTH) == nullptr);
        REQUIRE(std::find(combat.discardPile.begin(), combat.discardPile.end(), inflame) != combat.discardPile.end());

        // 凡庸离手后解除限制
        combat.hand.erase(std::find(combat.hand.begin(), combat.hand.end(), norm));
        combat.exhaustPile.push_back(norm);
        REQUIRE(PlayerActions::playCard(engine, flow, s4, target));

        // 下回合计数清零，重新拿到凡庸后仍可再打 3 张
        combat.drawPile = {norm, createCard(CardId::STRIKE), createCard(CardId::STRIKE), createCard(CardId::STRIKE), createCard(CardId::STRIKE)};
        PlayerActions::endTurn(engine, flow);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
        REQUIRE(combat.cardsPlayedThisTurn == 0);
        combat.player->resetEnergy(10);
        combat.hand = {createCard(CardId::NORMALITY), createCard(CardId::STRIKE), createCard(CardId::STRIKE), createCard(CardId::STRIKE)};
        REQUIRE(PlayerActions::playCard(engine, flow, combat.hand[1], target));
    }

    SECTION("Writhe is unplayable and innate into opening hand") {
        GameEngine engine;
        engine.startNewRun(902);
        engine.runState->enableLogging = false;
        engine.runState->masterDeck.clear();
        for (int i = 0; i < 8; ++i) {
            engine.runState->masterDeck.push_back(createCard(CardId::STRIKE));
        }
        engine.runState->masterDeck.push_back(createCard(CardId::WRITHE));

        engine.startCombat({std::make_shared<Monster>("Target", 100)});
        engine.combatState->enableLogging = false;
        BasicRules::registerRules(engine);
        CombatFlow flow;
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION, 10);

        auto it = std::find_if(engine.combatState->hand.begin(), engine.combatState->hand.end(),
                               [](const auto& c) { return c->cardId == CardId::WRITHE; });
        REQUIRE(it != engine.combatState->hand.end());
        REQUIRE((*it)->isInnate);
        REQUIRE_FALSE(PlayerActions::playCard(engine, flow, *it, nullptr));
    }
}
