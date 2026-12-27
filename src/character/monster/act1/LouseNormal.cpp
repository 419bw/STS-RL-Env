#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { BITE = 3, STRENGTHEN = 4 };

class LouseNormalBrain final : public IntentBrain {
public:
    explicit LouseNormalBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        biteDmg_ = (kLouseNormalMoves.biteMin[asc_] + kLouseNormalMoves.biteMax[asc_]) / 2;
    }

    Intent decide(CombatState& combat, Monster*) override {
        int roll = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
        Intent intent = pickMove(combat, roll);
        recordMoveId(intent.move_id);
        return intent;
    }

private:
    int asc_ = 0;
    int biteDmg_ = 0;

    Intent pickMove(CombatState& combat, int roll) {
        if (roll < 25) {
            bool blocked = (asc_ >= 17) ? lastMove(STRENGTHEN) : lastTwoMoves(STRENGTHEN);
            if (!blocked) {
                return Intent(IntentType::BUFF, 0, 1, 0, {}).withMove(STRENGTHEN, "Grow");
            }
            return Intent(IntentType::ATTACK, biteDmg_, 1, 0, combat.player).withMove(BITE, "Bite");
        }
        if (lastTwoMoves(BITE)) {
            return Intent(IntentType::BUFF, 0, 1, 0, {}).withMove(STRENGTHEN, "Grow");
        }
        return Intent(IntentType::ATTACK, biteDmg_, 1, 0, combat.player).withMove(BITE, "Bite");
    }
};

class LouseNormal final : public Monster {
public:
    explicit LouseNormal(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::LOUSE_NORMAL).name, 0, MonsterId::LOUSE_NORMAL),
          brain_(std::make_shared<LouseNormalBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::LOUSE_NORMAL);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        growStr_ = kLouseNormalMoves.growStr[asc];
        curlUp_ = (kLouseNormalMoves.curlUpMin[asc] + kLouseNormalMoves.curlUpMax[asc]) / 2;
    }

    void usePreBattleAction(GameEngine& engine) override {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            shared_from_this(), shared_from_this(), createPower(PowerId::CURL_UP, curlUp_)));
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == STRENGTHEN) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), shared_from_this(), createPower(PowerId::STRENGTH, growStr_)));
        }
    }

private:
    std::shared_ptr<LouseNormalBrain> brain_;
    int growStr_ = 0;
    int curlUp_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_LOUSE_NORMAL(int ascensionLevel) {
    return std::make_shared<LouseNormal>(ascensionLevel);
}
