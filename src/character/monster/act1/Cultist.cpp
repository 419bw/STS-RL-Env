#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { DARK_STRIKE = 1, INCANTATION = 3 };

class CultistBrain final : public IntentBrain {
public:
    explicit CultistBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        darkStrikeDmg_ = kCultistMoves.darkStrikeDmg[asc];
    }

    void reset() override {
        IntentBrain::reset();
        firstMove_ = true;
    }

    Intent decide(CombatState& combat, Monster*) override {
        if (firstMove_) {
            firstMove_ = false;
            recordMoveId(INCANTATION);
            return Intent(IntentType::BUFF, 0, 1, 0, {}).withMove(INCANTATION, "Incantation");
        }
        recordMoveId(DARK_STRIKE);
        return Intent(IntentType::ATTACK, darkStrikeDmg_, 1, 0, combat.player)
               .withMove(DARK_STRIKE, "Dark Strike");
    }

private:
    int darkStrikeDmg_ = 0;
    bool firstMove_ = true;
};

class Cultist final : public Monster {
public:
    explicit Cultist(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::CULTIST).name, 0, MonsterId::CULTIST),
          brain_(std::make_shared<CultistBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::CULTIST);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        ritualAmount_ = kCultistMoves.ritual[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == INCANTATION) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), shared_from_this(), createPower(PowerId::RITUAL, ritualAmount_)));
        }
    }

private:
    std::shared_ptr<CultistBrain> brain_;
    int ritualAmount_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_CULTIST(int ascensionLevel) {
    return std::make_shared<Cultist>(ascensionLevel);
}
