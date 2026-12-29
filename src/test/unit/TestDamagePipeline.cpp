#include <catch_amalgamated.hpp>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/power/AbstractPower.h"
#include "src/relic/Relics.h"
#include "src/relic/AbstractRelic.h"
#include "src/character/Character.h"
#include "src/test/TestHelpers.h"

class TestStrengthPower : public AbstractPower {
public:
    explicit TestStrengthPower(int amount)
        : AbstractPower("Strength", amount, PowerType::BUFF) {}
    float atDamageGive(float damage, DamageType type) override {
        return type == DamageType::ATTACK ? damage + getAmount() : damage;
    }
};

class TestWeakPower : public AbstractPower {
public:
    explicit TestWeakPower(int amount)
        : AbstractPower("Weak", amount, PowerType::DEBUFF) {}
    float atDamageGive(float damage, DamageType type) override {
        return type == DamageType::ATTACK ? damage * 0.75f : damage;
    }
};

class TestIntangiblePower : public AbstractPower {
public:
    explicit TestIntangiblePower(int amount)
        : AbstractPower("Intangible", amount, PowerType::BUFF) {}
    float atDamageFinalReceive(float damage, DamageType) override {
        return damage > 1.0f ? 1.0f : damage;
    }
};

class TestAttackerBuffRelic : public AbstractRelic {
public:
    TestAttackerBuffRelic() : AbstractRelic("TestAttackerRelic") {}
    float atDamageGive(float damage, DamageType) override { return damage * 1.25f; }
};

class TestDexterityPower : public AbstractPower {
public:
    explicit TestDexterityPower(int amount)
        : AbstractPower("Dexterity", amount, PowerType::BUFF) {}
    float atBlockGive(float block) override { return block + getAmount(); }
};

class TestBlockBuffRelic : public AbstractRelic {
public:
    TestBlockBuffRelic() : AbstractRelic("TestBlockRelic") {}
    float atBlockGive(float block) override { return block * 1.25f; }
};

class RemovableTrackingPower : public AbstractPower {
public:
    int* removeCount;
    RemovableTrackingPower(int amount, int* count)
        : AbstractPower("Trackable", amount, PowerType::BUFF, PowerId::STRENGTH), removeCount(count) {}
    void onRemove(GameEngine&) override { (*removeCount)++; }
};

TEST_CASE("Damage calculation pipeline stages", "[damage][unit]") {
    struct Case {
        const char* name;
        bool hasSource;
        int str;
        bool weak;
        bool attackerRelic;
        int vuln;
        bool intangible;
        int baseDmg;
        int expected;
    };
    auto tc = GENERATE(
        Case{"no modifiers", true, 0, false, false, 0, false, 10, 10},
        Case{"no source", false, 0, false, false, 0, false, 10, 10},
        Case{"vulnerable 2", true, 0, false, false, 2, false, 10, 15},
        Case{"vulnerable 0", true, 0, false, false, 0, false, 10, 10},
        Case{"vulnerable -1", true, 0, false, false, -1, false, 10, 10},
        Case{"strength 3", true, 3, false, false, 0, false, 10, 13},
        Case{"attacker relic 1.25x", true, 0, false, true, 0, false, 10, 12},
        Case{"weak", true, 0, true, false, 0, false, 10, 7},
        Case{"weak + vulnerable", true, 0, true, false, 2, false, 10, 11},
        Case{"intangible caps at 1", true, 0, false, false, 0, true, 10, 1},
        Case{"strength + vulnerable", true, 3, false, false, 2, false, 10, 19}
    );

    INFO(tc.name);
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto monster = engine.combatState->monsters[0];

    if (tc.str != 0) player->addPower(std::make_shared<TestStrengthPower>(tc.str));
    if (tc.weak) player->addPower(std::make_shared<TestWeakPower>(1));
    if (tc.attackerRelic) player->addRelic(std::make_shared<TestAttackerBuffRelic>(), engine);
    if (tc.intangible) monster->addPower(std::make_shared<TestIntangiblePower>(1));
    if (tc.vuln != 0) {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, monster, createPower(PowerId::VULNERABLE, tc.vuln)));
        engine.actionManager.executeUntilBlocked(engine, flow);
    }

    REQUIRE(monster->calculateFinalDamage(tc.baseDmg, tc.hasSource ? player.get() : nullptr) == tc.expected);
}

TEST_CASE("Torii and TungstenRod damage mitigation", "[damage][relic][unit]") {
    struct Case {
        bool torii;
        bool rod;
        int block;
        int damage;
        int expectedHpLost;
        int expectedBlock;
    };
    auto tc = GENERATE(
        Case{true, false, 0, 0, 0, 0},
        Case{true, false, 0, 1, 1, 0},
        Case{true, false, 0, 3, 1, 0},
        Case{true, false, 0, 5, 1, 0},
        Case{true, false, 0, 10, 10, 0},
        Case{true, false, 10, 5, 0, 5},
        Case{true, false, 3, 8, 1, 0},
        Case{false, true, 0, 1, 0, 0},
        Case{false, true, 0, 10, 9, 0},
        Case{false, true, 10, 5, 0, 5},
        Case{true, true, 0, 5, 0, 0}
    );

    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto monster = engine.combatState->monsters[0];

    if (tc.torii) player->addRelic(createRelic(RelicId::TORII), engine);
    if (tc.rod) player->addRelic(createRelic(RelicId::TUNGSTEN_ROD), engine);
    if (tc.block > 0) {
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(player, tc.block));
    }

    int initialHp = player->current_hp;
    engine.actionManager.addAction(std::make_unique<DamageAction>(monster, player, tc.damage));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(initialHp - player->current_hp == tc.expectedHpLost);
    REQUIRE(player->block == tc.expectedBlock);
}

TEST_CASE("TungstenRod reduces direct HP loss", "[damage][tungsten][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    player->addRelic(createRelic(RelicId::TUNGSTEN_ROD), engine);
    int initialHp = player->current_hp;

    engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 5));
    engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 1));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(initialHp - player->current_hp == 4);
}

TEST_CASE("Vulnerable combines with TungstenRod in DamageAction", "[damage][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto monster = engine.combatState->monsters[0];
    player->addRelic(createRelic(RelicId::TUNGSTEN_ROD), engine);

    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        monster, player, createPower(PowerId::VULNERABLE, 2)));
    int initialHp = player->current_hp;
    engine.actionManager.addAction(std::make_unique<DamageAction>(monster, player, 10));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(initialHp - player->current_hp == 14);
}

TEST_CASE("Block calculation pipeline", "[block][unit]") {
    struct Case { int dex; bool relic; int base; int expected; };
    auto tc = GENERATE(
        Case{0, false, 5, 5},
        Case{2, false, 5, 7},
        Case{0, true, 4, 5},
        Case{2, true, 5, 8}
    );

    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    if (tc.dex != 0) fx.engine.combatState->player->addPower(std::make_shared<TestDexterityPower>(tc.dex));
    if (tc.relic) fx.engine.combatState->player->addRelic(std::make_shared<TestBlockBuffRelic>(), fx.engine);
    REQUIRE(fx.engine.combatState->player->calculateFinalBlock(tc.base) == tc.expected);
}

TEST_CASE("ApplyPowerAction removes power and calls onRemove when stacks cancel to zero", "[power][regression]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 100), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    int removeCount = 0;

    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        player, player, std::make_shared<RemovableTrackingPower>(2, &removeCount)));
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        player, player, std::make_shared<RemovableTrackingPower>(-2, &removeCount)));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(player->getPower(PowerId::STRENGTH) == nullptr);
    REQUIRE(removeCount == 1);
}
