#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { SCRATCH = 1 };

class GremlinWarriorBrain final : public IntentBrain {
public:
    explicit GremlinWarriorBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        scratchDmg_ = kGremlinWarriorMoves.scratchDmg[asc];
    }

    Intent decide(CombatState& combat, Monster*) override {
        recordMoveId(SCRATCH);
        return Intent::attack(scratchDmg_, 1, combat.player).withMove(SCRATCH, "Scratch");
    }

private:
    int scratchDmg_ = 0;
};

class GremlinWarrior final : public Monster {
public:
    explicit GremlinWarrior(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::GREMLIN_WARRIOR).name, 0, MonsterId::GREMLIN_WARRIOR),
          brain_(std::make_shared<GremlinWarriorBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::GREMLIN_WARRIOR);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        angryAmt_ = kGremlinWarriorMoves.angry[asc];
    }

    void usePreBattleAction(GameEngine& engine) override {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            shared_from_this(), shared_from_this(),
            createPower(PowerId::ANGRY, angryAmt_)));
    }

private:
    std::shared_ptr<GremlinWarriorBrain> brain_;
    int angryAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_GREMLIN_WARRIOR(int ascensionLevel) {
    return std::make_shared<GremlinWarrior>(ascensionLevel);
}
