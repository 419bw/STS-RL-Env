#include <catch_amalgamated.hpp>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/relic/AbstractRelic.h"
#include "src/character/Character.h"
#include "src/core/Queries.h"
#include "src/test/TestHelpers.h"

class TestAttackerRelic : public AbstractRelic {
public:
    float bonusMultiplier = 0.25f;
    TestAttackerRelic(std::string n = "TestAttackerRelic") : AbstractRelic(std::move(n)) {}

    void onQuery(VulnerableMultiplierQuery& query) override {
        if (query.source && query.source == getOwner()) {
            query.multiplier += bonusMultiplier;
        }
    }
};

class TestDefenderNerfRelic : public AbstractRelic {
public:
    float penaltyMultiplier = -0.25f;
    TestDefenderNerfRelic() : AbstractRelic("TestDefenderRelic") {}

    void onQuery(VulnerableMultiplierQuery& query) override {
        if (query.target && query.target == getOwner()) {
            query.multiplier += penaltyMultiplier;
        }
    }
};

TEST_CASE("Relics modify vulnerable multiplier on correct sides", "[vulnerable][unit]") {
    struct Case { int attackerRelics; bool defenderRelic; int expectedDmg; };
    auto tc = GENERATE(
        Case{1, false, 17},
        Case{0, true, 12},
        Case{1, true, 15},
        Case{2, false, 20}
    );

    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto monster = engine.combatState->monsters[0];

    for (int i = 0; i < tc.attackerRelics; ++i) {
        player->addRelic(std::make_shared<TestAttackerRelic>("Attacker" + std::to_string(i)), engine);
    }
    if (tc.defenderRelic) {
        monster->addRelic(std::make_shared<TestDefenderNerfRelic>(), engine);
    }

    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        player, monster, createPower(PowerId::VULNERABLE, 2)));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(monster->calculateFinalDamage(10, player.get()) == tc.expectedDmg);
}

TEST_CASE("Vulnerable multiplier relics do not trigger without vulnerable or on wrong side", "[vulnerable][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto monster = engine.combatState->monsters[0];
    player->addRelic(std::make_shared<TestAttackerRelic>(), engine);

    SECTION("no vulnerable") {
        int initialHp = monster->current_hp;
        engine.actionManager.addAction(std::make_unique<DamageAction>(player, monster, 10));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(initialHp - monster->current_hp == 10);
    }

    SECTION("attacker relic does not amplify incoming damage") {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            monster, player, createPower(PowerId::VULNERABLE, 2)));
        int initialHp = player->current_hp;
        engine.actionManager.addAction(std::make_unique<DamageAction>(monster, player, 10));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(initialHp - player->current_hp == 15);
    }
}

TEST_CASE("Vulnerable stacking and justApplied protection", "[vulnerable][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto monster = engine.combatState->monsters[0];

    SECTION("stacks duration") {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, monster, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, monster, createPower(PowerId::VULNERABLE, 3)));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(monster->getPower(PowerId::VULNERABLE)->getAmount() == 5);
    }

    SECTION("player apply has no protection") {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, monster, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(!monster->getPower(PowerId::VULNERABLE)->isJustApplied());
    }

    SECTION("monster apply during enemy turn is protected") {
        PlayerActions::endTurn(engine, flow);
        flow.tick(engine);
        REQUIRE_FALSE(engine.combatState->isPlayerTurn);
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            monster, player, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(player->getPower(PowerId::VULNERABLE)->isJustApplied());
    }
}

TEST_CASE("Vulnerable damage interacts with block", "[vulnerable][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto monster = engine.combatState->monsters[0];

    engine.actionManager.addAction(std::make_unique<GainBlockAction>(monster, 5));
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        player, monster, createPower(PowerId::VULNERABLE, 2)));
    int initialHp = monster->current_hp;
    engine.actionManager.addAction(std::make_unique<DamageAction>(player, monster, 10));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(monster->block == 0);
    REQUIRE(initialHp - monster->current_hp == 10);
}
