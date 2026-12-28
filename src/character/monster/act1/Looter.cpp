#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/LambdaAction.h"
#include "src/action/PowerActions.h"
#include "src/action/TurnActions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { MUG = 1, SMOKE_BOMB = 2, ESCAPE = 3, LUNGE = 4 };

class LooterBrain final : public IntentBrain {
public:
    explicit LooterBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        mugDmg_ = kLooterMoves.mugDmg[asc_];
        lungeDmg_ = kLooterMoves.lungeDmg[asc_];
        escapeDef_ = kLooterMoves.escapeDef[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        slashCount_ = 0;
        smoked_ = false;
    }

    void onSlash() { ++slashCount_; }
    void onSmokeBomb() { smoked_ = true; }

    Intent decide(CombatState& combat, Monster*) override {
        if (smoked_) {
            recordMoveId(ESCAPE);
            return Intent::unknown().withMove(ESCAPE, "Escape");
        }
        if (slashCount_ < 2) {
            recordMoveId(MUG);
            return Intent::attack(mugDmg_, 1, combat.player).withMove(MUG, "Mug");
        }
        if (slashCount_ == 2) {
            if (std::bernoulli_distribution(0.5)(combat.combatRng.aiRng)) {
                recordMoveId(LUNGE);
                return Intent::attack(lungeDmg_, 1, combat.player).withMove(LUNGE, "Lunge");
            }
            recordMoveId(SMOKE_BOMB);
            return Intent::defend(escapeDef_).withMove(SMOKE_BOMB, "Smoke Bomb");
        }
        recordMoveId(SMOKE_BOMB);
        return Intent::defend(escapeDef_).withMove(SMOKE_BOMB, "Smoke Bomb");
    }

private:
    int asc_ = 0;
    int mugDmg_ = 0;
    int lungeDmg_ = 0;
    int escapeDef_ = 0;
    int slashCount_ = 0;
    bool smoked_ = false;
};

class Looter final : public Monster {
public:
    explicit Looter(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::LOOTER).name, 0, MonsterId::LOOTER),
          brain_(std::make_shared<LooterBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::LOOTER);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        goldAmt_ = kLooterMoves.goldAmt[asc];
    }

    void usePreBattleAction(GameEngine& engine) override {
        auto self = std::static_pointer_cast<Monster>(shared_from_this());
        engine.actionManager.addAction(
            std::make_unique<ApplyPowerAction>(self, self, createPower(PowerId::THIEVERY, goldAmt_)));

        std::weak_ptr<Monster> weakSelf = self;
        engine.eventBus.subscribe(EventType::ON_MONSTER_DEATH,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto m = weakSelf.lock();
                if (!m) return false;
                if (context != m.get()) return true;
                auto* selfPtr = static_cast<Looter*>(m.get());
                if (!m->isEscaped && selfPtr->stolenGold_ > 0 && eng.runState) {
                    eng.runState->gold += selfPtr->stolenGold_;
                    selfPtr->stolenGold_ = 0;
                }
                return false;
            });
    }

    void takeTurn(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        Monster::takeTurn(engine);

        if (move == MUG || move == LUNGE) {
            brain_->onSlash();
            auto self = std::static_pointer_cast<Monster>(shared_from_this());
            int stealAmt = goldAmt_;
            engine.actionManager.addAction(LambdaAction::make(
                self,
                [stealAmt](GameEngine& eng, Character* src) {
                    if (!eng.runState) return;
                    int stolen = std::min(eng.runState->gold, stealAmt);
                    eng.runState->gold -= stolen;
                    static_cast<Looter*>(src)->stolenGold_ += stolen;
                }));
        } else if (move == SMOKE_BOMB) {
            brain_->onSmokeBomb();
        }
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == ESCAPE) {
            auto self = std::static_pointer_cast<Monster>(shared_from_this());
            engine.actionManager.addAction(std::make_unique<EscapeAction>(self));
        }
    }

private:
    std::shared_ptr<LooterBrain> brain_;
    int goldAmt_ = 0;
    int stolenGold_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_LOOTER(int ascensionLevel) {
    return std::make_shared<Looter>(ascensionLevel);
}
