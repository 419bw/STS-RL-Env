#include "src/character/Character.h"
#include "src/state/CombatState.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { TACKLE = 1 };

class SpikeSlimeSBrain final : public IntentBrain {
public:
    explicit SpikeSlimeSBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        tackleDmg_ = kSpikeSlimeSMoves.tackleDmg[asc];
    }

    Intent decide(CombatState& combat, Monster*) override {
        recordMoveId(TACKLE);
        return Intent(IntentType::ATTACK, tackleDmg_, 1, 0, combat.player).withMove(TACKLE, "Tackle");
    }

private:
    int tackleDmg_ = 0;
};

class SpikeSlimeS final : public Monster {
public:
    explicit SpikeSlimeS(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::SPIKE_SLIME_S).name, 0, MonsterId::SPIKE_SLIME_S),
          brain_(std::make_shared<SpikeSlimeSBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::SPIKE_SLIME_S);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
    }

private:
    std::shared_ptr<SpikeSlimeSBrain> brain_;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_SPIKE_SLIME_S(int ascensionLevel) {
    return std::make_shared<SpikeSlimeS>(ascensionLevel);
}
