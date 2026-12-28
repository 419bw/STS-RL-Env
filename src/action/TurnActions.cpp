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

bool SplitMonsterAction::update(GameEngine& engine) {
    if (!parent || parent->isDead()) {
        return true;
    }

    auto& combat = *engine.combatState;
    int childHp = parent->current_hp;
    auto pos = combat.removeMonsterSilently(engine, parent);
    if (!pos.has_value()) {
        return true;
    }

    for (size_t i = 0; i < children.size(); ++i) {
        children[i]->max_hp = childHp;
        children[i]->current_hp = childHp;
        combat.spawnMonster(engine, children[i], *pos + i);
    }
    return true;
}

bool EscapeAction::update(GameEngine& engine) {
    if (monster && !monster->isDead()) {
        engine.combatState->removeMonsterSilently(engine, monster);
    }
    return true;
}
