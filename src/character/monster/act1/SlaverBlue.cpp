#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { STAB = 1, RAKE = 4 };

class SlaverBlueBrain final : public IntentBrain {
public:
    explicit SlaverBlueBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        stabDmg_ = kSlaverBlueMoves.stabDmg[asc_];
        rakeDmg_ = kSlaverBlueMoves.rakeDmg[asc_];
    }

    Intent decide(CombatState& combat, Monster*) override {
        int num = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
        int move;
        if (num >= 40 && !lastTwoMoves(STAB)) {
            move = STAB;
        } else if (asc_ >= 17) {
            move = !lastMove(RAKE) ? RAKE : STAB;
        } else {
            move = !lastTwoMoves(RAKE) ? RAKE : STAB;
        }
        recordMoveId(move);
        if (move == STAB) {
            return Intent::attack(stabDmg_, 1, combat.player).withMove(STAB, "Stab");
        }
        return Intent::attackDebuff(rakeDmg_, 1, combat.player).withMove(RAKE, "Rake");
    }

private:
    int asc_ = 0;
    int stabDmg_ = 0;
    int rakeDmg_ = 0;
};

class SlaverBlue final : public Monster {
public:
    explicit SlaverBlue(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::SLAVER_BLUE).name, 0, MonsterId::SLAVER_BLUE),
          brain_(std::make_shared<SlaverBlueBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::SLAVER_BLUE);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        weakAmt_ = kSlaverBlueMoves.weak[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == RAKE) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::WEAK, weakAmt_)));
        }
    }

private:
    std::shared_ptr<SlaverBlueBrain> brain_;
    int weakAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_SLAVER_BLUE(int ascensionLevel) {
    return std::make_shared<SlaverBlue>(ascensionLevel);
}
