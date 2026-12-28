#include <catch_amalgamated.hpp>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/system/DeckSystem.h"
#include "src/card/Cards.h"
#include "src/rules/BasicRules.h"

static GameEngine createTestEngine() {
    GameEngine engine;
    engine.startNewRun(42);
    engine.startCombat(std::make_shared<Monster>("TestMonster", 100));
    engine.combatState->enableLogging = false;
    engine.combatState->currentPhase = StatePhase::PLAYING_CARD;
    BasicRules::registerRules(engine);
    return engine;
}

TEST_CASE("DrawCardsAction draws correct number of cards", "[deck][unit]") {
    GameEngine engine = createTestEngine();
    engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
    engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
    engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));

    CombatFlow flow;
    engine.actionManager.addAction(std::make_unique<DrawCardsAction>(3));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(engine.combatState->hand.size() == 3);
    REQUIRE(engine.combatState->drawPile.empty());
}

TEST_CASE("Shuffle discard into draw pile", "[deck][unit]") {
    GameEngine engine = createTestEngine();

    for (int i = 0; i < 5; ++i) {
        engine.combatState->discardPile.push_back(createCard(CardId::STRIKE));
    }

    CombatFlow flow;
    engine.actionManager.addAction(std::make_unique<ShuffleDiscardIntoDrawAction>());
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(engine.combatState->discardPile.empty());
    REQUIRE(engine.combatState->drawPile.size() == 5);
}

TEST_CASE("Draw more than available triggers shuffle", "[deck][unit]") {
    GameEngine engine = createTestEngine();

    for (int i = 0; i < 3; ++i) {
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
    }
    for (int i = 0; i < 5; ++i) {
        engine.combatState->discardPile.push_back(createCard(CardId::STRIKE));
    }

    CombatFlow flow;
    engine.actionManager.addAction(std::make_unique<DrawCardsAction>(5));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(engine.combatState->hand.size() == 5);
}

TEST_CASE("Draw from empty piles does not crash", "[deck][unit]") {
    GameEngine engine = createTestEngine();

    REQUIRE_NOTHROW([&]() {
        CombatFlow flow;
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(5));
        engine.actionManager.executeUntilBlocked(engine, flow);
    }());
}

TEST_CASE("DiscardHandAction empties hand", "[deck][unit]") {
    GameEngine engine = createTestEngine();
    engine.combatState->hand.push_back(createCard(CardId::STRIKE));
    engine.combatState->hand.push_back(createCard(CardId::STRIKE));

    CombatFlow flow;
    engine.actionManager.addAction(std::make_unique<DiscardHandAction>());
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(engine.combatState->hand.empty());
    REQUIRE(engine.combatState->discardPile.size() == 2);
}

TEST_CASE("Hand cap prevents drawing more than 10", "[deck][unit]") {
    GameEngine engine = createTestEngine();

    for (int i = 0; i < 8; ++i) {
        engine.combatState->hand.push_back(createCard(CardId::STRIKE));
    }
    for (int i = 0; i < 10; ++i) {
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
    }

    CombatFlow flow;
    engine.actionManager.addAction(std::make_unique<DrawCardsAction>(10));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(engine.combatState->hand.size() <= 10);
}

TEST_CASE("End-of-turn hand resolution handles Ethereal and Burn", "[deck][ethereal][burn][unit]") {
    CombatFlow flow;

    SECTION("PHASE_PLAYER_TURN_END exhausts Dazed and discards remaining cards") {
        GameEngine engine = createTestEngine();
        int exhausted = 0;
        int discarded = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED, [&](GameEngine&, void*) {
            ++exhausted;
            return true;
        });
        engine.eventBus.subscribe(EventType::ON_CARD_DISCARDED, [&](GameEngine&, void*) {
            ++discarded;
            return true;
        });

        engine.combatState->hand = {
            createCard(CardId::DAZED),
            createCard(CardId::WOUND),
            createCard(CardId::STRIKE),
        };

        engine.eventBus.publish(EventType::PHASE_PLAYER_TURN_END, engine);
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(engine.combatState->hand.empty());
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::DAZED);
        REQUIRE(engine.combatState->discardPile.size() == 2);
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
            GameEngine engine = createTestEngine();
            auto p = engine.combatState->player;
            int initHp = p->current_hp;
            p->block = tc.initBlock;

            int playing = 0;
            int played = 0;
            int discarded = 0;
            engine.eventBus.subscribe(EventType::ON_CARD_PLAYING, [&](GameEngine&, void*) { ++playing; return true; });
            engine.eventBus.subscribe(EventType::ON_CARD_PLAYED, [&](GameEngine&, void*) { ++played; return true; });
            engine.eventBus.subscribe(EventType::ON_CARD_DISCARDED, [&](GameEngine&, void*) { ++discarded; return true; });

            auto burn = createCard(CardId::BURN);
            if (tc.upgraded) burn->upgrade();
            engine.combatState->hand = {burn, createCard(CardId::STRIKE)};

            engine.eventBus.publish(EventType::PHASE_PLAYER_TURN_END, engine);
            engine.actionManager.executeUntilBlocked(engine, flow);

            REQUIRE(p->current_hp == initHp - tc.expectedHpLoss);
            REQUIRE(p->block == tc.expectedBlock);
            REQUIRE(engine.combatState->hand.empty());
            REQUIRE(engine.combatState->discardPile.size() == 2);
            REQUIRE(playing == 0);
            REQUIRE(played == 0);
            REQUIRE(discarded == 1);
        }
    }

    SECTION("EndOfTurnHandAction without DiscardHandAction mirrors Runic Pyramid") {
        GameEngine engine = createTestEngine();
        auto p = engine.combatState->player;
        int initHp = p->current_hp;
        engine.combatState->hand = {
            createCard(CardId::BURN),
            createCard(CardId::DAZED),
            createCard(CardId::WOUND),
            createCard(CardId::STRIKE),
        };

        engine.actionManager.addAction(std::make_unique<EndOfTurnHandAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(p->current_hp == initHp - 2);
        REQUIRE(engine.combatState->discardPile.size() == 1);
        REQUIRE(engine.combatState->discardPile[0]->cardId == CardId::BURN);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::DAZED);
        REQUIRE(engine.combatState->hand.size() == 2);
        REQUIRE(engine.combatState->hand[0]->cardId == CardId::WOUND);
        REQUIRE(engine.combatState->hand[1]->cardId == CardId::STRIKE);
    }
}
