#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { SMASH = 2 };

class GremlinFatBrain final : public IntentBrain {
public:
    explicit GremlinFatBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        smashDmg_ = kGremlinFatMoves.smashDmg[asc];
    }

    Intent decide(CombatState& combat, Monster*) override {
        recordMoveId(SMASH);
        return Intent::attackDebuff(smashDmg_, 1, combat.player).withMove(SMASH, "Smash");
    }

private:
    int smashDmg_ = 0;
};

class GremlinFat final : public Monster {
public:
    explicit GremlinFat(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::GREMLIN_FAT).name, 0, MonsterId::GREMLIN_FAT),
          brain_(std::make_shared<GremlinFatBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::GREMLIN_FAT);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        weakAmt_ = kGremlinFatMoves.weak[asc];
        frailAmt_ = kGremlinFatMoves.frail[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == SMASH) {
            auto player = engine.combatState->player;
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), player, createPower(PowerId::WEAK, weakAmt_)));
            if (frailAmt_ > 0) {
                engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    shared_from_this(), player, createPower(PowerId::FRAIL, frailAmt_)));
            }
        }
    }

private:
    std::shared_ptr<GremlinFatBrain> brain_;
    int weakAmt_ = 0;
    int frailAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_GREMLIN_FAT(int ascensionLevel) {
    return std::make_shared<GremlinFat>(ascensionLevel);
}
