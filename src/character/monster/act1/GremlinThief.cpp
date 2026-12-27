#include "src/character/Character.h"
#include "src/intent/IntentBrain.h"
#include "src/state/CombatState.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { PUNCTURE = 1 };

class GremlinThiefBrain final : public IntentBrain {
public:
    explicit GremlinThiefBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        punctureDmg_ = kGremlinThiefMoves.punctureDmg[asc];
    }

    Intent decide(CombatState& combat, Monster*) override {
        recordMoveId(PUNCTURE);
        return Intent::attack(punctureDmg_, 1, combat.player).withMove(PUNCTURE, "Puncture");
    }

private:
    int punctureDmg_ = 0;
};

class GremlinThief final : public Monster {
public:
    explicit GremlinThief(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::GREMLIN_THIEF).name, 0, MonsterId::GREMLIN_THIEF),
          brain_(std::make_shared<GremlinThiefBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::GREMLIN_THIEF);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
    }

private:
    std::shared_ptr<GremlinThiefBrain> brain_;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_GREMLIN_THIEF(int ascensionLevel) {
    return std::make_shared<GremlinThief>(ascensionLevel);
}
