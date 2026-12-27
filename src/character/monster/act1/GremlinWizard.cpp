#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { BLAST = 1, CHARGE = 2 };

class GremlinWizardBrain final : public IntentBrain {
public:
    explicit GremlinWizardBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        blastDmg_ = kGremlinWizardMoves.blastDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        firstMove_ = true;
        charge_ = 1;
    }

    void onTurnExecuted(int moveId) {
        if (moveId == CHARGE) {
            ++charge_;
        } else if (moveId == BLAST) {
            charge_ = 0;
        }
    }

    Intent decide(CombatState& combat, Monster*) override {
        int move;
        if (firstMove_) {
            firstMove_ = false;
            move = CHARGE;
        } else if (lastMove(CHARGE)) {
            move = (charge_ == 3) ? BLAST : CHARGE;
        } else {
            move = (asc_ >= 17) ? BLAST : CHARGE;
        }
        recordMoveId(move);
        if (move == BLAST) {
            return Intent::attack(blastDmg_, 1, combat.player).withMove(BLAST, "Ultimate Blast");
        }
        return Intent::unknown().withMove(CHARGE, "Charging");
    }

private:
    int asc_ = 0;
    int blastDmg_ = 0;
    // 原版初始充能为 1，前两次施放蓄力后在第 3 回合释放 Ultimate Blast
    int charge_ = 1;
    bool firstMove_ = true;
};

class GremlinWizard final : public Monster {
public:
    explicit GremlinWizard(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::GREMLIN_WIZARD).name, 0, MonsterId::GREMLIN_WIZARD),
          brain_(std::make_shared<GremlinWizardBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::GREMLIN_WIZARD);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
    }

    void takeTurn(GameEngine& engine) override {
        int moveId = getRealIntent().move_id;
        Monster::takeTurn(engine);
        brain_->onTurnExecuted(moveId);
    }

private:
    std::shared_ptr<GremlinWizardBrain> brain_;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_GREMLIN_WIZARD(int ascensionLevel) {
    return std::make_shared<GremlinWizard>(ascensionLevel);
}
