#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/PowerActions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { RUSH = 1, SKULL_BASH = 2, BELLOW = 3 };

class GremlinNobBrain final : public IntentBrain {
public:
    explicit GremlinNobBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        rushDmg_ = kGremlinNobMoves.rushDmg[asc_];
        bashDmg_ = kGremlinNobMoves.bashDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        usedBellow_ = false;
    }

    Intent decide(CombatState& combat, Monster*) override {
        if (!usedBellow_) {
            usedBellow_ = true;
            recordMoveId(BELLOW);
            return Intent::buff().withMove(BELLOW, "Bellow");
        }

        int move;
        if (asc_ >= 18) {
            if (!lastMove(SKULL_BASH) && !lastMoveBefore(SKULL_BASH)) {
                move = SKULL_BASH;
            } else if (lastTwoMoves(RUSH)) {
                move = SKULL_BASH;
            } else {
                move = RUSH;
            }
        } else {
            int num = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
            if (num < 33 || lastTwoMoves(RUSH)) {
                move = SKULL_BASH;
            } else {
                move = RUSH;
            }
        }

        recordMoveId(move);
        if (move == SKULL_BASH) {
            return Intent::attackDebuff(bashDmg_, 1, combat.player).withMove(SKULL_BASH, "Skull Bash");
        }
        return Intent::attack(rushDmg_, 1, combat.player).withMove(RUSH, "Rush");
    }

private:
    int asc_ = 0;
    int rushDmg_ = 0;
    int bashDmg_ = 0;
    bool usedBellow_ = false;
};

class GremlinNob final : public Monster {
public:
    explicit GremlinNob(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::GREMLIN_NOB).name, 0, MonsterId::GREMLIN_NOB),
          brain_(std::make_shared<GremlinNobBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::GREMLIN_NOB);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        enrageAmt_ = kGremlinNobMoves.enrage[asc];
        vulnAmt_ = kGremlinNobMoves.vuln[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        if (move == BELLOW) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), shared_from_this(),
                createPower(PowerId::ENRAGE, enrageAmt_)));
        } else if (move == SKULL_BASH) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::VULNERABLE, vulnAmt_)));
        }
    }

private:
    std::shared_ptr<GremlinNobBrain> brain_;
    int enrageAmt_ = 0;
    int vulnAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_GREMLIN_NOB(int ascensionLevel) {
    return std::make_shared<GremlinNob>(ascensionLevel);
}
