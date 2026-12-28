#include "TurnActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/intent/IntentBrain.h"
#include "src/utils/Logger.h"

bool DummyAction::update(GameEngine& engine) {
    STS_LOG(*engine.combatState, "    [动作队列执行] -> " << name << "\n");
    return true;
}

bool RollAllMonsterIntentsAction::update(GameEngine& engine) {
    for (auto& monster : engine.combatState->monsters) {
        if (!monster->isDead()) {
            monster->rollIntent(engine);
        }
    }
    return true;
}

bool MonsterTakeTurnAction::update(GameEngine& engine) {
    if (!monster->isDead()) {
        monster->takeTurn(engine);
    }
    return true;
}

bool ResetAllBrainsAction::update(GameEngine& engine) {
    for (auto& monster : engine.combatState->monsters) {
        if (!monster || monster->isDead()) {
            continue;
        }
        auto brain = monster->getBrain();
        if (brain) {
            brain->reset();
        }
    }
    return true;
}
