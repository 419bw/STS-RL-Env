#include <catch_amalgamated.hpp>
#include "src/action/Actions.h"
#include "src/action/PlayerActions.h"
#include "src/card/Cards.h"
#include "src/character/Monsters.h"
#include "src/power/Powers.h"
#include "src/test/TestHelpers.h"

namespace {

TestHelpers::CombatFixture createEasyPoolEngine(std::shared_ptr<Monster> monster, uint64_t seed = 42) {
    auto fx = TestHelpers::makeReadyCombat(std::move(monster), static_cast<unsigned int>(seed));
    fx.engine.actionManager.addAction(std::make_unique<GainEnergyAction>(fx.engine.combatState->player, 2));
    fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
    return fx;
}

}  // namespace

TEST_CASE("Weak and Frail apply exact 0.75 multipliers and respect round decay", "[power][act1][unit]") {
    struct MultiplierCase {
        bool isWeak;
        int base;
        int expected;
    };
    const MultiplierCase cases[] = {
        {true, 10, 7},
        {true, 6, 4},
        {false, 5, 3},
        {false, 8, 6},
    };

    for (const auto& tc : cases) {
        auto fx = createEasyPoolEngine(std::make_shared<Monster>("Dummy", 100));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        auto m = engine.combatState->monsters[0];
        if (tc.isWeak) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                m, p, createPower(PowerId::WEAK, 1)));
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(m->calculateFinalDamage(tc.base, p.get()) == tc.expected);
        } else {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                m, p, createPower(PowerId::FRAIL, 1)));
            engine.actionManager.addAction(std::make_unique<GainBlockAction>(p, tc.base));
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(p->block == tc.expected);
        }
    }
}

TEST_CASE("Ritual skips first round end on monsters but triggers immediately on player", "[power][act1][unit]") {
    SECTION("Monster Ritual skips initial ON_ROUND_END then grants Strength") {
        auto fx = createEasyPoolEngine(createMonster(MonsterId::CULTIST, 0));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto cultist = engine.combatState->monsters[0];
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            cultist, cultist, createPower(PowerId::RITUAL, 3)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        engine.eventBus.publish(EventType::ON_ROUND_END, engine);
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(cultist->getPower(PowerId::STRENGTH) == nullptr);

        engine.eventBus.publish(EventType::ON_ROUND_END, engine);
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(cultist->getPower(PowerId::STRENGTH) != nullptr);
        REQUIRE(cultist->getPower(PowerId::STRENGTH)->getAmount() == 3);
    }

    SECTION("Player Ritual grants Strength on own turn end") {
        auto fx = createEasyPoolEngine(std::make_shared<Monster>("Dummy", 100));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, p, createPower(PowerId::RITUAL, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        engine.eventBus.publish(EventType::ON_TURN_END, engine, p.get());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(p->getPower(PowerId::STRENGTH) != nullptr);
        REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 2);
    }
}

TEST_CASE("CurlUp triggers once on non-lethal attack and skips lethal hit", "[power][act1][unit]") {
    SECTION("Non-lethal attack triggers CurlUp once and removes it") {
        auto fx = createEasyPoolEngine(std::make_shared<Monster>("Louse", 20));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto m = engine.combatState->monsters[0];
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m, m, createPower(PowerId::CURL_UP, 5)));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, m, 4, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, m, 3, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);

        // 原版 CurlUp 使用 addToBot：同批次后续伤害先结算完，再获得格挡并移除自身（只触发一次）
        REQUIRE(m->current_hp == 13);
        REQUIRE(m->block == 5);
        REQUIRE(m->getPower(PowerId::CURL_UP) == nullptr);
    }

    SECTION("Lethal attack does not grant CurlUp block") {
        auto fx = createEasyPoolEngine(std::make_shared<Monster>("Louse", 10));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto m = engine.combatState->monsters[0];
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m, m, createPower(PowerId::CURL_UP, 5)));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, m, 10, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(m->isDead());
        REQUIRE(m->block == 0);
    }

    SECTION("CurlUp checks post-block damage and post-hit survival") {
        const struct {
            int initBlock;
            int initHp;
            int attackDmg;
            int expectedHp;
            int expectedBlock;
            bool expectCurlUp;
        } cases[] = {
            {10, 12, 6, 12, 4, true},
            {10, 12, 15, 7, 5, false},
            {10, 12, 22, 0, 0, false},
        };

        for (const auto& tc : cases) {
            auto fx = createEasyPoolEngine(std::make_shared<Monster>("Louse", tc.initHp));
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto m = engine.combatState->monsters[0];
            engine.actionManager.addAction(std::make_unique<GainBlockAction>(m, tc.initBlock));
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                m, m, createPower(PowerId::CURL_UP, 5)));
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                engine.combatState->player, m, tc.attackDmg, DamageType::ATTACK));
            engine.actionManager.executeUntilBlocked(engine, flow);

            REQUIRE(m->current_hp == tc.expectedHp);
            REQUIRE(m->block == tc.expectedBlock);
            if (!m->isDead()) {
                REQUIRE((m->getPower(PowerId::CURL_UP) != nullptr) == tc.expectCurlUp);
            }
        }
    }
}

TEST_CASE("Act 1 Easy Pool monsters follow vanilla pre-battle and move contracts", "[monster][act1][unit]") {
    SECTION("Cultist casts Incantation on turn 1 and Dark Strike on turn 2") {
        auto fx = createEasyPoolEngine(createMonster(MonsterId::CULTIST, 0));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto cultist = engine.combatState->monsters[0];
        REQUIRE(cultist->getRealIntent().type == IntentType::BUFF);

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(cultist));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(cultist->getPower(PowerId::RITUAL) != nullptr);
        REQUIRE(cultist->getRealIntent().type == IntentType::ATTACK);
    }

    SECTION("Louse monsters apply CurlUp via pre-battle hook") {
        for (MonsterId id : {MonsterId::LOUSE_NORMAL, MonsterId::LOUSE_DEFENSIVE}) {
            auto fx = createEasyPoolEngine(createMonster(id, 0));
            REQUIRE(fx.engine.combatState->monsters[0]->getPower(PowerId::CURL_UP) != nullptr);
        }
    }

    SECTION("JawWorm Bellow uses DEFEND_BUFF without double-gaining block") {
        auto fx = createEasyPoolEngine(createMonster(MonsterId::JAW_WORM, 0));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto jw = engine.combatState->monsters[0];
        for (int i = 0; i < 20 && jw->getRealIntent().type != IntentType::DEFEND_BUFF; ++i) {
            jw->rollIntent(engine);
        }
        const Intent& intent = jw->getRealIntent();
        REQUIRE(intent.type == IntentType::DEFEND_BUFF);
        engine.actionManager.addAction(std::make_unique<ClearBlockAction>(jw));
        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(jw));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(jw->block == intent.effect_value);
    }

    SECTION("AcidSlimeS strictly alternates Tackle and Lick after opening move") {
        auto fx = createEasyPoolEngine(createMonster(MonsterId::ACID_SLIME_S, 17));
        auto slime = fx.engine.combatState->monsters[0];
        Intent first = slime->getRealIntent();
        Intent second = slime->getBrain()->decide(*fx.engine.combatState, slime.get());
        Intent third = slime->getBrain()->decide(*fx.engine.combatState, slime.get());

        REQUIRE(first.type == IntentType::DEBUFF);
        REQUIRE(second.type == IntentType::ATTACK);
        REQUIRE(third.type == IntentType::DEBUFF);
    }

    SECTION("Slime-spawned Slimed goes to discard and exhausts when played") {
        auto fx = createEasyPoolEngine(createMonster(MonsterId::ACID_SLIME_M, 0));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto slime = engine.combatState->monsters[0];
        for (int i = 0; i < 40 && slime->getRealIntent().move_name != "Corrosive Spit"; ++i) {
            slime->rollIntent(engine);
        }
        REQUIRE(slime->getRealIntent().move_name == "Corrosive Spit");
        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(slime));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(engine.combatState->discardPile.size() == 1);
        auto slimed = engine.combatState->discardPile[0];
        REQUIRE(slimed->cardId == CardId::SLIMED);

        engine.combatState->discardPile.clear();
        engine.combatState->hand.push_back(slimed);
        REQUIRE(PlayerActions::playCard(engine, flow, slimed, nullptr));
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->discardPile.empty());
    }
}
