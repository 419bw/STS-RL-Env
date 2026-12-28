#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/PowerActions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { STAB = 1, ENTANGLE = 2, SCRAPE = 3 };

class SlaverRedBrain final : public IntentBrain {
public:
    explicit SlaverRedBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        stabDmg_ = kSlaverRedMoves.stabDmg[asc_];
        scrapeDmg_ = kSlaverRedMoves.scrapeDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        firstTurn_ = true;
        usedEntangle_ = false;
    }

    void markEntangleUsed() { usedEntangle_ = true; }

    Intent decide(CombatState& combat, Monster*) override {
        if (firstTurn_) {
            firstTurn_ = false;
            recordMoveId(STAB);
            return Intent::attack(stabDmg_, 1, combat.player).withMove(STAB, "Stab");
        }

        int num = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
        int move;
        if (num >= 75 && !usedEntangle_) {
            move = ENTANGLE;
        } else if (num >= 55 && usedEntangle_ && !lastTwoMoves(STAB)) {
            move = STAB;
        } else if (asc_ >= 17) {
            move = !lastMove(SCRAPE) ? SCRAPE : STAB;
        } else {
            move = !lastTwoMoves(SCRAPE) ? SCRAPE : STAB;
        }

        recordMoveId(move);
        if (move == ENTANGLE) {
            return Intent::debuff(combat.player).withMove(ENTANGLE, "Entangle");
        }
        if (move == STAB) {
            return Intent::attack(stabDmg_, 1, combat.player).withMove(STAB, "Stab");
        }
        return Intent::attackDebuff(scrapeDmg_, 1, combat.player).withMove(SCRAPE, "Scrape");
    }

private:
    int asc_ = 0;
    int stabDmg_ = 0;
    int scrapeDmg_ = 0;
    bool firstTurn_ = true;
    bool usedEntangle_ = false;
};

class SlaverRed final : public Monster {
public:
    explicit SlaverRed(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::SLAVER_RED).name, 0, MonsterId::SLAVER_RED),
          brain_(std::make_shared<SlaverRedBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::SLAVER_RED);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        vulnAmt_ = kSlaverRedMoves.vulnerable[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        if (move == ENTANGLE) {
            brain_->markEntangleUsed();
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::ENTANGLE, -1)));
        } else if (move == SCRAPE) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::VULNERABLE, vulnAmt_)));
        }
    }

private:
    std::shared_ptr<SlaverRedBrain> brain_;
    int vulnAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_SLAVER_RED(int ascensionLevel) {
    return std::make_shared<SlaverRed>(ascensionLevel);
}
