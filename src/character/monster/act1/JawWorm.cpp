#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/utils/Logger.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { CHOMP = 1, BELLOW = 2, THRASH = 3 };

constexpr double PROB_BELLOW_VS_THRASH = 45.0 / (45.0 + 35.0);
constexpr double PROB_CHOMP_VS_BELLOW_FROM_THRASH = 0.357;
constexpr double PROB_CHOMP_VS_THRASH_FROM_BELLOW = 0.416;

class JawWormBrain final : public IntentBrain {
public:
    explicit JawWormBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        int asc = std::max(0, std::min(20, ascensionLevel));
        bellowBlock = kJawWormMoves.bellowBlk[asc];
        chompDmg = kJawWormMoves.chompDmg[asc];
        thrashDmg = kJawWormMoves.thrashDmg[asc];
        thrashBlock = kJawWormMoves.thrashBlk[asc];
    }

    Intent decide(CombatState& combat, Monster* owner) override {
        if (firstMove) {
            firstMove = false;
            recordMoveId(CHOMP);
            return Intent(IntentType::ATTACK, chompDmg, 1, 0, combat.player)
                   .withMove(CHOMP, "Chomp");
        }

        int randomNum = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.monsterRng);
        Intent intent = decideNextMove(combat, owner, randomNum);
        recordMoveId(intent.move_id);
        return intent;
    }

private:
    int chompDmg = 11;
    int thrashDmg = 7;
    int bellowBlock = 6;
    int thrashBlock = 5;
    bool firstMove = true;

    Intent decideNextMove(CombatState& combat, Monster*, int randomNum) {
        if (randomNum < 25) {
            if (lastMove(CHOMP)) {
                if (std::bernoulli_distribution(PROB_BELLOW_VS_THRASH)(combat.combatRng.monsterRng)) {
                    return Intent(IntentType::BUFF, 0, 1, bellowBlock, {})
                           .withMove(BELLOW, "Bellow");
                }
                return Intent(IntentType::ATTACK_DEFEND, thrashDmg, 1, thrashBlock, combat.player)
                       .withMove(THRASH, "Thrash");
            }
            return Intent(IntentType::ATTACK, chompDmg, 1, 0, combat.player)
                   .withMove(CHOMP, "Chomp");
        }
        if (randomNum < 55) {
            if (lastTwoMoves(THRASH)) {
                if (std::bernoulli_distribution(PROB_CHOMP_VS_BELLOW_FROM_THRASH)(combat.combatRng.monsterRng)) {
                    return Intent(IntentType::ATTACK, chompDmg, 1, 0, combat.player)
                           .withMove(CHOMP, "Chomp");
                }
                return Intent(IntentType::BUFF, 0, 1, bellowBlock, {})
                       .withMove(BELLOW, "Bellow");
            }
            return Intent(IntentType::ATTACK_DEFEND, thrashDmg, 1, thrashBlock, combat.player)
                   .withMove(THRASH, "Thrash");
        }
        if (lastMove(BELLOW)) {
            if (std::bernoulli_distribution(PROB_CHOMP_VS_THRASH_FROM_BELLOW)(combat.combatRng.monsterRng)) {
                return Intent(IntentType::ATTACK, chompDmg, 1, 0, combat.player)
                       .withMove(CHOMP, "Chomp");
            }
            return Intent(IntentType::ATTACK_DEFEND, thrashDmg, 1, thrashBlock, combat.player)
                   .withMove(THRASH, "Thrash");
        }
        return Intent(IntentType::BUFF, 0, 1, bellowBlock, {})
               .withMove(BELLOW, "Bellow");
    }
};

class JawWorm final : public Monster {
public:
    explicit JawWorm(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::JAW_WORM).name, 42, MonsterId::JAW_WORM),
          brain_(std::make_shared<JawWormBrain>(ascensionLevel)) {
        setBrain(brain_);
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) {
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::JAW_WORM);
        // 无 RNG 构造默认取区间中值；Phase 3 spawnEncounter 将用 monsterHpRng 在 [hpMin, hpMax] 掷值
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        brain_->initializeStats(asc);
        bellowStr = kJawWormMoves.bellowStr[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        auto& combat = *engine.combatState;
        const Intent& intent = getRealIntent();
        if (intent.move_id == BELLOW) {
            STS_LOG(combat, "    [" << name << "] BELLOW，获得护盾 + 力量\n");
            engine.actionManager.addAction(std::make_unique<GainBlockAction>(
                shared_from_this(), intent.effect_value));
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), shared_from_this(), createPower(PowerId::STRENGTH, bellowStr)));
        }
    }

private:
    std::shared_ptr<JawWormBrain> brain_;
    int bellowStr = 3;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_JAW_WORM(int ascensionLevel) {
    return std::make_shared<JawWorm>(ascensionLevel);
}
