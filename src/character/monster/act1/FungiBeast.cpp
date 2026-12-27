#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { BITE = 1, GROW = 2 };

class FungiBeastBrain final : public IntentBrain {
public:
    explicit FungiBeastBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        biteDmg_ = kFungiBeastMoves.biteDmg[asc];
    }

    Intent decide(CombatState& combat, Monster*) override {
        int num = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
        int move;
        if (num < 60) {
            move = lastTwoMoves(BITE) ? GROW : BITE;
        } else {
            move = lastMove(GROW) ? BITE : GROW;
        }
        recordMoveId(move);
        if (move == BITE) {
            return Intent::attack(biteDmg_, 1, combat.player).withMove(BITE, "Bite");
        }
        return Intent::buff().withMove(GROW, "Grow");
    }

private:
    int biteDmg_ = 0;
};

class FungiBeast final : public Monster {
public:
    explicit FungiBeast(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::FUNGI_BEAST).name, 0, MonsterId::FUNGI_BEAST),
          brain_(std::make_shared<FungiBeastBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::FUNGI_BEAST);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        strAmt_ = kFungiBeastMoves.str[asc];
        sporeCloudAmt_ = kFungiBeastMoves.sporeCloud[asc];
    }

    void usePreBattleAction(GameEngine& engine) override {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            shared_from_this(), shared_from_this(),
            createPower(PowerId::SPORE_CLOUD, sporeCloudAmt_)));
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == GROW) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), shared_from_this(),
                createPower(PowerId::STRENGTH, strAmt_)));
        }
    }

private:
    std::shared_ptr<FungiBeastBrain> brain_;
    int strAmt_ = 0;
    int sporeCloudAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_FUNGI_BEAST(int ascensionLevel) {
    return std::make_shared<FungiBeast>(ascensionLevel);
}
