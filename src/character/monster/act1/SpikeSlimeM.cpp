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

enum MoveId { FLAME_TACKLE = 1, FRAIL_LICK = 4 };

class SpikeSlimeMBrain final : public IntentBrain {
public:
    explicit SpikeSlimeMBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        tackleDmg_ = kSpikeSlimeMMoves.tackleDmg[asc_];
    }

    Intent decide(CombatState& combat, Monster*) override {
        int roll = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
        Intent intent = pickMove(combat, roll);
        recordMoveId(intent.move_id);
        return intent;
    }

private:
    int asc_ = 0;
    int tackleDmg_ = 0;

    Intent makeTackle(CombatState& combat) const {
        return Intent(IntentType::ATTACK_DEBUFF, tackleDmg_, 1, 0, combat.player)
               .withMove(FLAME_TACKLE, "Flame Tackle");
    }

    Intent makeLick(CombatState& combat) const {
        return Intent(IntentType::DEBUFF, 0, 1, 0, combat.player)
               .withMove(FRAIL_LICK, "Lick");
    }

    Intent pickMove(CombatState& combat, int roll) {
        if (roll < 30) {
            return lastTwoMoves(FLAME_TACKLE) ? makeLick(combat) : makeTackle(combat);
        }
        bool blocked = (asc_ >= 17) ? lastMove(FRAIL_LICK) : lastTwoMoves(FRAIL_LICK);
        return blocked ? makeTackle(combat) : makeLick(combat);
    }
};

class SpikeSlimeM final : public Monster {
public:
    explicit SpikeSlimeM(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::SPIKE_SLIME_M).name, 0, MonsterId::SPIKE_SLIME_M),
          brain_(std::make_shared<SpikeSlimeMBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::SPIKE_SLIME_M);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        slimedCount_ = kSpikeSlimeMMoves.slimedCount[asc];
        frailAmt_ = kSpikeSlimeMMoves.frail[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        if (move == FLAME_TACKLE) {
            engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                createCard(CardId::SLIMED), PileType::DISCARD_PILE, slimedCount_));
        } else if (move == FRAIL_LICK) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::FRAIL, frailAmt_)));
        }
    }

private:
    std::shared_ptr<SpikeSlimeMBrain> brain_;
    int slimedCount_ = 0;
    int frailAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_SPIKE_SLIME_M(int ascensionLevel) {
    return std::make_shared<SpikeSlimeM>(ascensionLevel);
}
