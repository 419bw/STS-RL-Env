#include <catch_amalgamated.hpp>
#include "src/action/DeckActions.h"
#include "src/card/Cards.h"
#include "src/test/TestHelpers.h"

TEST_CASE("Deck draw reshuffles when needed and enforces 10-card hand cap", "[deck][unit]") {
    SECTION("Drawing past drawPile reshuffles discardPile and conserves cards") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        for (int i = 0; i < 3; ++i) fx.engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
        for (int i = 0; i < 5; ++i) fx.engine.combatState->discardPile.push_back(createCard(CardId::DEFEND));

        int shuffles = 0;
        fx.engine.eventBus.subscribe(EventType::ON_SHUFFLE, [&](GameEngine&, void*) {
            ++shuffles;
            return true;
        });

        fx.engine.actionManager.addAction(std::make_unique<DrawCardsAction>(5));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(shuffles == 1);
        REQUIRE(fx.engine.combatState->hand.size() == 5);
        REQUIRE(fx.engine.combatState->drawPile.size() == 3);
        REQUIRE(fx.engine.combatState->discardPile.empty());
    }

    SECTION("Hand cap stops drawing at 10 cards") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        for (int i = 0; i < 8; ++i) fx.engine.combatState->hand.push_back(createCard(CardId::STRIKE));
        for (int i = 0; i < 10; ++i) fx.engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));

        fx.engine.actionManager.addAction(std::make_unique<DrawCardsAction>(10));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(fx.engine.combatState->hand.size() == 10);
        REQUIRE(fx.engine.combatState->drawPile.size() == 8);
    }
}

TEST_CASE("End-of-turn hand resolution handles Ethereal and Burn", "[deck][ethereal][burn][unit]") {
    SECTION("PHASE_PLAYER_TURN_END exhausts Dazed and discards remaining cards") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        int exhausted = 0;
        int discarded = 0;
        fx.engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED, [&](GameEngine&, void*) {
            ++exhausted;
            return true;
        });
        fx.engine.eventBus.subscribe(EventType::ON_CARD_DISCARDED, [&](GameEngine&, void*) {
            ++discarded;
            return true;
        });

        fx.engine.combatState->hand = {
            createCard(CardId::DAZED),
            createCard(CardId::WOUND),
            createCard(CardId::STRIKE),
        };

        fx.engine.eventBus.publish(EventType::PHASE_PLAYER_TURN_END, fx.engine);
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(fx.engine.combatState->hand.empty());
        REQUIRE(fx.engine.combatState->exhaustPile.size() == 1);
        REQUIRE(fx.engine.combatState->exhaustPile[0]->cardId == CardId::DAZED);
        REQUIRE(fx.engine.combatState->discardPile.size() == 2);
        REQUIRE(exhausted == 1);
        REQUIRE(discarded == 2);
    }

    SECTION("Burn deals THORNS damage and moves to discard without play or discard events") {
        const struct {
            bool upgraded;
            int initBlock;
            int expectedHpLoss;
            int expectedBlock;
        } cases[] = {
            {false, 0, 2, 0},
            {true, 0, 4, 0},
            {true, 3, 1, 0},
            {false, 5, 0, 3},
        };

        for (const auto& tc : cases) {
            auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
            auto p = fx.engine.combatState->player;
            int initHp = p->current_hp;
            if (tc.initBlock > 0) {
                fx.engine.actionManager.addAction(std::make_unique<GainBlockAction>(p, tc.initBlock));
                fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
            }

            int playing = 0;
            int played = 0;
            int discarded = 0;
            fx.engine.eventBus.subscribe(EventType::ON_CARD_PLAYING, [&](GameEngine&, void*) { ++playing; return true; });
            fx.engine.eventBus.subscribe(EventType::ON_CARD_PLAYED, [&](GameEngine&, void*) { ++played; return true; });
            fx.engine.eventBus.subscribe(EventType::ON_CARD_DISCARDED, [&](GameEngine&, void*) { ++discarded; return true; });

            auto burn = createCard(CardId::BURN);
            if (tc.upgraded) burn->upgrade();
            fx.engine.combatState->hand = {burn, createCard(CardId::STRIKE)};

            fx.engine.eventBus.publish(EventType::PHASE_PLAYER_TURN_END, fx.engine);
            fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

            REQUIRE(p->current_hp == initHp - tc.expectedHpLoss);
            REQUIRE(p->block == tc.expectedBlock);
            REQUIRE(fx.engine.combatState->hand.empty());
            REQUIRE(fx.engine.combatState->discardPile.size() == 2);
            REQUIRE(playing == 0);
            REQUIRE(played == 0);
            REQUIRE(discarded == 1);
        }
    }

    SECTION("EndOfTurnHandAction without DiscardHandAction mirrors Runic Pyramid") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        auto p = fx.engine.combatState->player;
        int initHp = p->current_hp;
        fx.engine.combatState->hand = {
            createCard(CardId::BURN),
            createCard(CardId::DAZED),
            createCard(CardId::WOUND),
            createCard(CardId::STRIKE),
        };

        fx.engine.actionManager.addAction(std::make_unique<EndOfTurnHandAction>());
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(p->current_hp == initHp - 2);
        REQUIRE(fx.engine.combatState->discardPile.size() == 1);
        REQUIRE(fx.engine.combatState->discardPile[0]->cardId == CardId::BURN);
        REQUIRE(fx.engine.combatState->exhaustPile.size() == 1);
        REQUIRE(fx.engine.combatState->exhaustPile[0]->cardId == CardId::DAZED);
        REQUIRE(fx.engine.combatState->hand.size() == 2);
        REQUIRE(fx.engine.combatState->hand[0]->cardId == CardId::WOUND);
        REQUIRE(fx.engine.combatState->hand[1]->cardId == CardId::STRIKE);
    }
}
