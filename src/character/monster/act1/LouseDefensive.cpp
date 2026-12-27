#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { BITE = 3, WEAKEN = 4 };

class LouseDefensiveBrain final : public IntentBrain {
public:
    explicit LouseDefensiveBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        biteDmg_ = (kLouseDefensiveMoves.biteMin[asc_] + kLouseDefensiveMoves.biteMax[asc_]) / 2;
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
            bool blocked = (asc_ >= 17) ? lastMove(WEAKEN) : lastTwoMoves(WEAKEN);
            if (!blocked) {
                return Intent(IntentType::DEBUFF, 0, 1, 0, combat.player).withMove(WEAKEN, "Spit Web");
            }
            return Intent(IntentType::ATTACK, biteDmg_, 1, 0, combat.player).withMove(BITE, "Bite");
        }
        if (lastTwoMoves(BITE)) {
            return Intent(IntentType::DEBUFF, 0, 1, 0, combat.player).withMove(WEAKEN, "Spit Web");
        }
        return Intent(IntentType::ATTACK, biteDmg_, 1, 0, combat.player).withMove(BITE, "Bite");
    }
};

class LouseDefensive final : public Monster {
public:
    explicit LouseDefensive(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::LOUSE_DEFENSIVE).name, 0, MonsterId::LOUSE_DEFENSIVE),
          brain_(std::make_shared<LouseDefensiveBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::LOUSE_DEFENSIVE);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        spitWebWeak_ = kLouseDefensiveMoves.spitWebWeak[asc];
        curlUp_ = (kLouseDefensiveMoves.curlUpMin[asc] + kLouseDefensiveMoves.curlUpMax[asc]) / 2;
    }

    void usePreBattleAction(GameEngine& engine) override {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            shared_from_this(), shared_from_this(), createPower(PowerId::CURL_UP, curlUp_)));
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == WEAKEN) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::WEAK, spitWebWeak_)));
        }
    }

private:
    std::shared_ptr<LouseDefensiveBrain> brain_;
    int spitWebWeak_ = 0;
    int curlUp_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_LOUSE_DEFENSIVE(int ascensionLevel) {
    return std::make_shared<LouseDefensive>(ascensionLevel);
}
