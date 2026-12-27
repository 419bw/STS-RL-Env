#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { WOUND_TACKLE = 1, NORMAL_TACKLE = 2, WEAK_LICK = 4 };

class AcidSlimeMBrain final : public IntentBrain {
public:
    explicit AcidSlimeMBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        spitDmg_ = kAcidSlimeMMoves.spitDmg[asc_];
        tackleDmg_ = kAcidSlimeMMoves.tackleDmg[asc_];
    }

    Intent decide(CombatState& combat, Monster*) override {
        int roll = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
        Intent intent = pickMove(combat, roll);
        recordMoveId(intent.move_id);
        return intent;
    }

private:
    int asc_ = 0;
    int spitDmg_ = 0;
    int tackleDmg_ = 0;

    Intent makeSpit(CombatState& combat) const {
        return Intent(IntentType::ATTACK_DEBUFF, spitDmg_, 1, 0, combat.player)
               .withMove(WOUND_TACKLE, "Corrosive Spit");
    }

    Intent makeTackle(CombatState& combat) const {
        return Intent(IntentType::ATTACK, tackleDmg_, 1, 0, combat.player)
               .withMove(NORMAL_TACKLE, "Tackle");
    }

    Intent makeLick(CombatState& combat) const {
        return Intent(IntentType::DEBUFF, 0, 1, 0, combat.player)
               .withMove(WEAK_LICK, "Lick");
    }

    Intent pickMove(CombatState& combat, int roll) {
        int spitCut = (asc_ >= 17) ? 40 : 30;
        int tackleCut = (asc_ >= 17) ? 80 : 70;
        if (roll < spitCut) {
            if (lastTwoMoves(WOUND_TACKLE)) {
                return std::bernoulli_distribution(0.5)(combat.combatRng.aiRng)
                    ? makeTackle(combat) : makeLick(combat);
            }
            return makeSpit(combat);
        }
        if (roll < tackleCut) {
            bool blocked = (asc_ >= 17) ? lastTwoMoves(NORMAL_TACKLE) : lastMove(NORMAL_TACKLE);
            if (blocked) {
                return std::bernoulli_distribution(asc_ >= 17 ? 0.5 : 0.4)(combat.combatRng.aiRng)
                    ? makeSpit(combat) : makeLick(combat);
            }
            return makeTackle(combat);
        }
        bool blocked = (asc_ >= 17) ? lastMove(WEAK_LICK) : lastTwoMoves(WEAK_LICK);
        if (blocked) {
            return std::bernoulli_distribution(0.4)(combat.combatRng.aiRng)
                ? makeSpit(combat) : makeTackle(combat);
        }
        return makeLick(combat);
    }
};

class AcidSlimeM final : public Monster {
public:
    explicit AcidSlimeM(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::ACID_SLIME_M).name, 0, MonsterId::ACID_SLIME_M),
          brain_(std::make_shared<AcidSlimeMBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::ACID_SLIME_M);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        slimedCount_ = kAcidSlimeMMoves.slimedCount[asc];
        weakAmt_ = kAcidSlimeMMoves.weak[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        if (move == WOUND_TACKLE) {
            engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                createCard(CardId::SLIMED), PileType::DISCARD_PILE, slimedCount_));
        } else if (move == WEAK_LICK) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::WEAK, weakAmt_)));
        }
    }

private:
    std::shared_ptr<AcidSlimeMBrain> brain_;
    int slimedCount_ = 0;
    int weakAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_ACID_SLIME_M(int ascensionLevel) {
    return std::make_shared<AcidSlimeM>(ascensionLevel);
}
