#include <catch_amalgamated.hpp>
#include "src/engine/GameEngine.h"
#include "src/character/Character.h"
#include "src/character/Monsters.h"
#include "src/intent/Intent.h"
#include "src/intent/FixedBrain.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/flow/CombatFlow.h"
#include "src/rules/BasicRules.h"
#include "src/generated/MonsterData.gen.h"

static GameEngine createTestEngine(int playerHp = 100) {
    GameEngine engine;
    engine.startNewRun(1337);
    engine.startCombat(std::make_shared<Monster>("Test Monster", 100));
    engine.combatState->enableLogging = false;
    engine.combatState->currentPhase = StatePhase::PLAYING_CARD;
    engine.combatState->player->current_hp = playerHp;
    engine.combatState->player->max_hp = playerHp;
    BasicRules::registerRules(engine);
    return engine;
}

class SpecialRecordingMonster : public Monster {
public:
    int specialCalls = 0;
    SpecialRecordingMonster(int hp) : Monster("Recorder", hp) {}
    void executeSpecialIntent(GameEngine&) override { specialCalls++; }
};

TEST_CASE("Monster damage and block resolution", "[monster][unit]") {
    struct Case {
        int initialBlock;
        int damage;
        int expectedHp;
        int expectedBlock;
        bool expectedDead;
    };
    auto tc = GENERATE(
        Case{0, 30, 70, 0, false},
        Case{0, 100, 0, 0, true},
        Case{0, 150, 0, 0, true},
        Case{10, 5, 100, 5, false},
        Case{10, 10, 100, 0, false},
        Case{5, 12, 93, 0, false}
    );

    GameEngine engine = createTestEngine();
    CombatFlow flow;
    auto monster = engine.combatState->monsters[0];

    if (tc.initialBlock > 0) {
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(monster, tc.initialBlock));
    }
    engine.actionManager.addAction(std::make_unique<DamageAction>(
        engine.combatState->player, monster, tc.damage));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(monster->current_hp == tc.expectedHp);
    REQUIRE(monster->block == tc.expectedBlock);
    REQUIRE(monster->isDead() == tc.expectedDead);
}

TEST_CASE("Monster block stacks across GainBlockAction", "[monster][unit]") {
    GameEngine engine = createTestEngine();
    CombatFlow flow;
    auto monster = engine.combatState->monsters[0];

    engine.actionManager.addAction(std::make_unique<GainBlockAction>(monster, 10));
    engine.actionManager.addAction(std::make_unique<GainBlockAction>(monster, 15));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(monster->block == 25);
}

TEST_CASE("Monster intent composition helpers", "[monster][intent][unit]") {
    struct Case {
        IntentType type;
        bool attack;
        bool defend;
        bool special;
    };
    auto tc = GENERATE(
        Case{IntentType::ATTACK, true, false, false},
        Case{IntentType::DEFEND, false, true, false},
        Case{IntentType::BUFF, false, false, true},
        Case{IntentType::DEBUFF, false, false, true},
        Case{IntentType::ATTACK_DEFEND, true, true, false},
        Case{IntentType::ATTACK_DEBUFF, true, false, true},
        Case{IntentType::UNKNOWN, false, false, true}
    );

    REQUIRE(hasAttack(tc.type) == tc.attack);
    REQUIRE(hasDefend(tc.type) == tc.defend);
    REQUIRE(hasSpecial(tc.type) == tc.special);
}

TEST_CASE("Monster takeTurn dispatches composite intents", "[monster][regression]") {
    struct Case {
        IntentType type;
        int dmg;
        int hits;
        int effect;
        int expectedHpLost;
        int expectedBlock;
        int expectedSpecialCalls;
    };
    auto tc = GENERATE(
        Case{IntentType::ATTACK, 10, 1, 0, 10, 0, 0},
        Case{IntentType::ATTACK, 10, 3, 0, 30, 0, 0},
        Case{IntentType::DEFEND, 0, 1, 15, 0, 15, 0},
        Case{IntentType::ATTACK_DEFEND, 10, 1, 8, 10, 8, 0},
        Case{IntentType::ATTACK_DEBUFF, 7, 1, 0, 7, 0, 1},
        Case{IntentType::UNKNOWN, -1, 0, 0, 0, 0, 1}
    );

    GameEngine engine = createTestEngine(100);
    CombatFlow flow;
    auto monster = std::make_shared<SpecialRecordingMonster>(100);
    engine.combatState->monsters[0] = monster;

    monster->setBrain(std::make_shared<FixedBrain>(std::vector<Intent>{
        Intent{tc.type, tc.dmg, tc.hits, tc.effect, engine.combatState->player}
    }));
    monster->rollIntent(engine);
    engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(monster));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(100 - engine.combatState->player->current_hp == tc.expectedHpLost);
    REQUIRE(monster->block == tc.expectedBlock);
    REQUIRE(monster->specialCalls == tc.expectedSpecialCalls);
}

TEST_CASE("Monster rollIntent without brain keeps default intent", "[monster][unit]") {
    GameEngine engine = createTestEngine();
    auto monster = engine.combatState->monsters[0];
    monster->rollIntent(engine);
    REQUIRE(monster->getRealIntent().type == IntentType::ATTACK);
}

TEST_CASE("JawWorm ascension HP scaling", "[monster][jawworm][unit]") {
    struct Case { int asc; int expectedMin; int expectedMax; int expectedDefaultHp; };
    auto tc = GENERATE(
        Case{0, 40, 44, 42},
        Case{6, 40, 44, 42},
        Case{7, 42, 46, 44},
        Case{17, 42, 46, 44},
        Case{20, 42, 46, 44}
    );

    const MonsterDef& def = getMonsterDef(MonsterId::JAW_WORM);
    REQUIRE(def.hpMin[tc.asc] == tc.expectedMin);
    REQUIRE(def.hpMax[tc.asc] == tc.expectedMax);

    auto worm = createMonster(MonsterId::JAW_WORM, tc.asc);
    REQUIRE(worm->monsterId == MonsterId::JAW_WORM);
    REQUIRE(worm->max_hp == tc.expectedDefaultHp);
    REQUIRE(worm->current_hp == tc.expectedDefaultHp);
}

TEST_CASE("JawWorm first move is Chomp and Bellow grants block and strength", "[monster][jawworm][unit]") {
    GameEngine engine;
    engine.startNewRun(1337);
    engine.startCombat(createMonster(MonsterId::JAW_WORM, 0));
    engine.combatState->enableLogging = false;
    engine.combatState->currentPhase = StatePhase::PLAYING_CARD;
    BasicRules::registerRules(engine);

    auto worm = engine.combatState->monsters[0];
    worm->rollIntent(engine);
    REQUIRE(worm->getRealIntent().type == IntentType::ATTACK);
    REQUIRE(worm->getRealIntent().move_name == "Chomp");
    REQUIRE(worm->getRealIntent().base_damage == 11);

    CombatFlow flow;
    worm->setBrain(std::make_shared<FixedBrain>(std::vector<Intent>{
        Intent(IntentType::BUFF, 0, 1, 6, {}).withMove(2, "Bellow")
    }));
    worm->rollIntent(engine);
    engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(worm));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(worm->block == 6);
    REQUIRE(worm->getPower(PowerId::STRENGTH) != nullptr);
    REQUIRE(worm->getPower(PowerId::STRENGTH)->getAmount() == 3);
}

TEST_CASE("IntentBrain move history tracks lastMove and lastTwoMoves", "[monster][brain][unit]") {
    GameEngine engine = createTestEngine();
    auto worm = createMonster(MonsterId::JAW_WORM, 0);
    auto brain = std::make_shared<FixedBrain>(std::vector<Intent>{
        Intent(IntentType::ATTACK, 10, 1, 0, engine.combatState->player).withMove(1, "Attack1"),
        Intent(IntentType::DEFEND, 0, 1, 5, {}).withMove(2, "Defend"),
        Intent(IntentType::ATTACK, 10, 1, 0, engine.combatState->player).withMove(3, "Attack2")
    });

    brain->decide(*engine.combatState, worm.get());
    REQUIRE(brain->lastMove(1));
    REQUIRE(!brain->lastMove(2));

    brain->decide(*engine.combatState, worm.get());
    REQUIRE(brain->lastMove(2));
    REQUIRE(!brain->lastTwoMoves(2));

    brain->decide(*engine.combatState, worm.get());
    REQUIRE(brain->lastMove(3));
    REQUIRE(!brain->lastTwoMoves(3));
}
