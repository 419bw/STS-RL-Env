#include <catch_amalgamated.hpp>
#include <algorithm>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/PlayerActions.h"
#include "src/potion/AbstractPotion.h"
#include "src/potion/Potions.h"
#include "src/power/Powers.h"
#include "src/character/Character.h"
#include "src/rules/BasicRules.h"

static GameEngine createReadyEngine(CombatFlow& flow) {
    GameEngine engine;
    engine.startNewRun(1337);
    engine.startCombat(std::make_shared<Monster>("TestMonster", 30));
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);
    for (int i = 0; i < 10 && flow.getCurrentPhase() != BattlePhase::PLAYER_ACTION; ++i) {
        flow.tick(engine);
    }
    return engine;
}

TEST_CASE("UsePotion rejects invalid states without consuming potion", "[potion][unit]") {
    CombatFlow flow;
    GameEngine engine = createReadyEngine(flow);
    auto potion = createPotion(PotionId::STRENGTH_POTION);

    SECTION("wrong phase") {
        engine.runState->potions.push_back(potion);
        engine.combatState->currentPhase = StatePhase::WAITING_FOR_CARD_SELECTION;
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
        REQUIRE(engine.runState->potions.size() == 1);
    }

    SECTION("not player turn") {
        engine.runState->potions.push_back(potion);
        engine.combatState->isPlayerTurn = false;
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
        REQUIRE(engine.runState->potions.size() == 1);
    }

    SECTION("potion not in inventory") {
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
    }

    SECTION("enemy potion rejects self target") {
        potion->targetType = PotionTarget::ENEMY;
        engine.runState->potions.push_back(potion);
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
        REQUIRE(engine.runState->potions.size() == 1);
    }
}

TEST_CASE("UsePotion StrengthPotion grants 2 strength and consumes potion", "[potion][unit]") {
    CombatFlow flow;
    GameEngine engine = createReadyEngine(flow);
    auto potion = createPotion(PotionId::STRENGTH_POTION);
    engine.runState->potions.push_back(potion);

    REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == true);
    REQUIRE(engine.combatState->player->getPower(PowerId::STRENGTH) != nullptr);
    REQUIRE(engine.combatState->player->getPower(PowerId::STRENGTH)->getAmount() == 2);
    REQUIRE(std::find(engine.runState->potions.begin(), engine.runState->potions.end(), potion)
            == engine.runState->potions.end());
}

TEST_CASE("UsePotion removes potion before ON_POTION_USED so mutating potions vector is safe", "[potion][unit]") {
    CombatFlow flow;
    GameEngine engine = createReadyEngine(flow);
    auto used = createPotion(PotionId::STRENGTH_POTION);
    engine.runState->potions.push_back(used);

    bool callbackRan = false;
    engine.eventBus.subscribe(EventType::ON_POTION_USED, [&](GameEngine& e, void*) {
        callbackRan = true;
        // 触发时当前药水应已移除，且追加新元素引发扩容不会影响后续流程
        REQUIRE(e.runState->potions.empty());
        for (int i = 0; i < 8; ++i) {
            e.runState->potions.push_back(createPotion(PotionId::BLOCK_POTION));
        }
        return false;
    });

    REQUIRE(PlayerActions::usePotion(engine, flow, used, engine.combatState->player) == true);
    REQUIRE(callbackRan);
    REQUIRE(engine.runState->potions.size() == 8);
    REQUIRE(std::find(engine.runState->potions.begin(), engine.runState->potions.end(), used)
            == engine.runState->potions.end());
}
