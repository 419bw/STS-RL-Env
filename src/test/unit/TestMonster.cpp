#include <catch_amalgamated.hpp>
#include "src/action/TurnActions.h"
#include "src/character/Monsters.h"
#include "src/generated/MonsterData.gen.h"
#include "src/intent/FixedBrain.h"
#include "src/power/Powers.h"
#include "src/test/TestHelpers.h"

namespace {

class SpecialRecordingMonster final : public Monster {
public:
    int specialCalls = 0;
    explicit SpecialRecordingMonster(int hp) : Monster("Recorder", hp) {}
    void executeSpecialIntent(GameEngine&) override { ++specialCalls; }
};

}  // namespace

TEST_CASE("Monster damage resolution and composite takeTurn dispatch", "[monster][regression]") {
    SECTION("Damage depletes block before HP and sets dead on lethal") {
        struct Case { int initBlock; int damage; int expectedHp; int expectedBlock; bool expectedDead; };
        const Case cases[] = {
            {0, 30, 70, 0, false},
            {0, 100, 0, 0, true},
            {0, 150, 0, 0, true},
            {10, 5, 100, 5, false},
            {10, 10, 100, 0, false},
            {5, 12, 93, 0, false},
        };
        for (const auto& tc : cases) {
            auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
            auto monster = fx.engine.combatState->monsters[0];
            if (tc.initBlock > 0) {
                fx.engine.actionManager.addAction(std::make_unique<GainBlockAction>(monster, tc.initBlock));
            }
            fx.engine.actionManager.addAction(std::make_unique<DamageAction>(
                fx.engine.combatState->player, monster, tc.damage));
            fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

            REQUIRE(monster->current_hp == tc.expectedHp);
            REQUIRE(monster->block == tc.expectedBlock);
            REQUIRE(monster->isDead() == tc.expectedDead);
        }
    }

    SECTION("takeTurn dispatches attack, multi-hit, defend, and special intents") {
        struct Case {
            IntentType type;
            int dmg;
            int hits;
            int effect;
            int expectedHpLost;
            int expectedBlock;
            int expectedSpecialCalls;
        };
        const Case cases[] = {
            {IntentType::ATTACK, 10, 1, 0, 10, 0, 0},
            {IntentType::ATTACK, 10, 3, 0, 30, 0, 0},
            {IntentType::DEFEND, 0, 1, 15, 0, 15, 0},
            {IntentType::ATTACK_DEFEND, 10, 1, 8, 10, 8, 0},
            {IntentType::ATTACK_DEBUFF, 7, 1, 0, 7, 0, 1},
            {IntentType::UNKNOWN, -1, 0, 0, 0, 0, 1},
        };
        for (const auto& tc : cases) {
            auto monster = std::make_shared<SpecialRecordingMonster>(100);
            auto fx = TestHelpers::makeReadyCombat(monster);
            int initHp = fx.engine.combatState->player->current_hp;
            monster->setBrain(std::make_shared<FixedBrain>(std::vector<Intent>{
                Intent{tc.type, tc.dmg, tc.hits, tc.effect, fx.engine.combatState->player}
            }));
            monster->rollIntent(fx.engine);
            fx.engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(monster));
            fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

            REQUIRE(initHp - fx.engine.combatState->player->current_hp == tc.expectedHpLost);
            REQUIRE(monster->block == tc.expectedBlock);
            REQUIRE(monster->specialCalls == tc.expectedSpecialCalls);
        }
    }
}

TEST_CASE("JawWorm ascension scaling, opening move, Bellow, and move history", "[monster][jawworm][unit]") {
    SECTION("Ascension HP table matches created JawWorm stats") {
        struct Case { int asc; int minHp; int maxHp; int defaultHp; };
        const Case cases[] = {
            {0, 40, 44, 42},
            {6, 40, 44, 42},
            {7, 42, 46, 44},
            {17, 42, 46, 44},
            {20, 42, 46, 44},
        };
        const MonsterDef& def = getMonsterDef(MonsterId::JAW_WORM);
        for (const auto& tc : cases) {
            REQUIRE(def.hpMin[tc.asc] == tc.minHp);
            REQUIRE(def.hpMax[tc.asc] == tc.maxHp);
            auto worm = createMonster(MonsterId::JAW_WORM, tc.asc);
            REQUIRE(worm->monsterId == MonsterId::JAW_WORM);
            REQUIRE(worm->max_hp == tc.defaultHp);
            REQUIRE(worm->current_hp == tc.defaultHp);
        }
    }

    SECTION("JawWorm opens with Chomp and real Bellow grants block and strength") {
        auto fx = TestHelpers::makeReadyCombat(createMonster(MonsterId::JAW_WORM, 0), 1337);
        auto worm = fx.engine.combatState->monsters[0];
        REQUIRE(worm->getRealIntent().type == IntentType::ATTACK);
        REQUIRE(worm->getRealIntent().move_name == "Chomp");
        REQUIRE(worm->getRealIntent().base_damage == 11);

        for (int i = 0; i < 20 && worm->getRealIntent().move_name != "Bellow"; ++i) {
            worm->rollIntent(fx.engine);
        }
        REQUIRE(worm->getRealIntent().type == IntentType::DEFEND_BUFF);
        REQUIRE(worm->getRealIntent().move_name == "Bellow");

        int expectedBlock = worm->getRealIntent().effect_value;
        fx.engine.actionManager.addAction(std::make_unique<ClearBlockAction>(worm));
        fx.engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(worm));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(worm->block == expectedBlock);
        REQUIRE(worm->getPower(PowerId::STRENGTH) != nullptr);
        REQUIRE(worm->getPower(PowerId::STRENGTH)->getAmount() == 3);
    }

    SECTION("IntentBrain tracks lastMove and lastTwoMoves") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        auto worm = createMonster(MonsterId::JAW_WORM, 0);
        auto brain = std::make_shared<FixedBrain>(std::vector<Intent>{
            Intent(IntentType::ATTACK, 10, 1, 0, fx.engine.combatState->player).withMove(1, "Attack1"),
            Intent(IntentType::DEFEND, 0, 1, 5, {}).withMove(2, "Defend"),
            Intent(IntentType::ATTACK, 10, 1, 0, fx.engine.combatState->player).withMove(3, "Attack2"),
        });

        brain->decide(*fx.engine.combatState, worm.get());
        REQUIRE(brain->lastMove(1));
        REQUIRE_FALSE(brain->lastMove(2));

        brain->decide(*fx.engine.combatState, worm.get());
        REQUIRE(brain->lastMove(2));
        REQUIRE_FALSE(brain->lastTwoMoves(2));

        brain->decide(*fx.engine.combatState, worm.get());
        REQUIRE(brain->lastMove(3));
        REQUIRE_FALSE(brain->lastTwoMoves(3));
    }
}
