#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { TACKLE = 1, DEBUFF = 2 };

class AcidSlimeSBrain final : public IntentBrain {
public:
    explicit AcidSlimeSBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        tackleDmg_ = kAcidSlimeSMoves.tackleDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        firstMove_ = true;
    }

    Intent decide(CombatState& combat, Monster*) override {
        int move;
        if (firstMove_) {
            firstMove_ = false;
            if (asc_ >= 17) {
                move = DEBUFF;
            } else {
                move = std::bernoulli_distribution(0.5)(combat.combatRng.aiRng) ? TACKLE : DEBUFF;
            }
        } else {
            move = lastMove(TACKLE) ? DEBUFF : TACKLE;
        }
        recordMoveId(move);
        if (move == TACKLE) {
            return Intent(IntentType::ATTACK, tackleDmg_, 1, 0, combat.player).withMove(TACKLE, "Tackle");
        }
        return Intent(IntentType::DEBUFF, 0, 1, 0, combat.player).withMove(DEBUFF, "Lick");
    }

private:
    int asc_ = 0;
    int tackleDmg_ = 0;
    bool firstMove_ = true;
};

class AcidSlimeS final : public Monster {
public:
    explicit AcidSlimeS(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::ACID_SLIME_S).name, 0, MonsterId::ACID_SLIME_S),
          brain_(std::make_shared<AcidSlimeSBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::ACID_SLIME_S);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        weakAmt_ = kAcidSlimeSMoves.weak[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == DEBUFF) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::WEAK, weakAmt_)));
        }
    }

private:
    std::shared_ptr<AcidSlimeSBrain> brain_;
    int weakAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_ACID_SLIME_S(int ascensionLevel) {
    return std::make_shared<AcidSlimeS>(ascensionLevel);
}
