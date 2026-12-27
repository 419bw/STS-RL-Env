#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/intent/IntentBrain.h"
#include "src/state/CombatState.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { PROTECT = 1, BASH = 2 };

class GremlinTsundereBrain final : public IntentBrain {
public:
    explicit GremlinTsundereBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        blockAmt_ = kGremlinTsundereMoves.block[asc];
        bashDmg_ = kGremlinTsundereMoves.bashDmg[asc];
    }

    void reset() override {
        IntentBrain::reset();
        firstMove_ = true;
    }

    Intent decide(CombatState& combat, Monster*) override {
        int aliveCount = 0;
        for (const auto& m : combat.monsters) {
            if (!m->isDead()) ++aliveCount;
        }
        int move;
        if (firstMove_) {
            firstMove_ = false;
            move = PROTECT;
        } else if (lastMove(BASH) || aliveCount <= 1) {
            move = BASH;
        } else {
            move = PROTECT;
        }
        recordMoveId(move);
        if (move == PROTECT) {
            return Intent::defend(blockAmt_).withMove(PROTECT, "Protect");
        }
        return Intent::attack(bashDmg_, 1, combat.player).withMove(BASH, "Shield Bash");
    }

private:
    int blockAmt_ = 0;
    int bashDmg_ = 0;
    bool firstMove_ = true;
};

class GremlinTsundere final : public Monster {
public:
    explicit GremlinTsundere(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::GREMLIN_TSUNDERE).name, 0, MonsterId::GREMLIN_TSUNDERE),
          brain_(std::make_shared<GremlinTsundereBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::GREMLIN_TSUNDERE);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        blockAmt_ = kGremlinTsundereMoves.block[asc];
    }

    void takeTurn(GameEngine& engine) override {
        if (getRealIntent().move_id == PROTECT) {
            engine.actionManager.addAction(std::make_unique<GainBlockRandomMonsterAction>(
                shared_from_this(), blockAmt_));
            return;
        }
        Monster::takeTurn(engine);
    }

private:
    std::shared_ptr<GremlinTsundereBrain> brain_;
    int blockAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_GREMLIN_TSUNDERE(int ascensionLevel) {
    return std::make_shared<GremlinTsundere>(ascensionLevel);
}
