#include <catch_amalgamated.hpp>
#include "src/action/LambdaAction.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/rules/BasicRules.h"

static GameEngine createReadyEngine() {
    GameEngine engine;
    engine.startNewRun(42);
    engine.startCombat(std::make_shared<Monster>("TestMonster", 100));
    engine.combatState->enableLogging = false;
    engine.combatState->currentPhase = StatePhase::PLAYING_CARD;
    BasicRules::registerRules(engine);
    return engine;
}

TEST_CASE("LambdaAction source liveness guards execution", "[lambdaaction][unit]") {
    GameEngine engine = createReadyEngine();
    CombatFlow flow;
    int value = 0;

    SECTION("alive source executes") {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(LambdaAction::make(
            std::weak_ptr<Character>(player),
            [&value](GameEngine&, Character*) { value = 42; }));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(value == 42);
    }

    SECTION("expired weak_ptr skips") {
        engine.actionManager.addAction(LambdaAction::make(
            std::weak_ptr<Character>(),
            [&value](GameEngine&, Character*) { value = 42; }));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(value == 0);
    }

    SECTION("dead source skips") {
        auto deadPlayer = std::make_shared<Player>("Dead", 0);
        engine.actionManager.addAction(LambdaAction::make(
            std::weak_ptr<Character>(deadPlayer),
            [&value](GameEngine&, Character*) { value = 42; }));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(value == 0);
    }
}

TEST_CASE("LambdaAction captures by value not reference", "[lambdaaction][unit]") {
    GameEngine engine = createReadyEngine();
    CombatFlow flow;
    int capturedValue = 100;
    int result = 0;

    auto player = engine.combatState->player;
    engine.actionManager.addAction(LambdaAction::make(
        std::weak_ptr<Character>(player),
        [capturedValue, &result](GameEngine&, Character*) {
            result = capturedValue;
        }));

    capturedValue = 999;
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(result == 100);
}
