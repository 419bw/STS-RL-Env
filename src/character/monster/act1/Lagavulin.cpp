#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/PowerActions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { SIPHON_SOUL = 1, ATTACK = 3, STUNNED = 4, SLEEP = 5 };

class LagavulinBrain final : public IntentBrain {
public:
    explicit LagavulinBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        attackDmg_ = kLagavulinMoves.attackDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        asleep_ = true;
        stunned_ = false;
        idleCount_ = 0;
        debuffTurnCount_ = 0;
    }

    bool isAsleep() const { return asleep_; }
    void wakeUp(bool stun) {
        asleep_ = false;
        stunned_ = stun;
    }
    void clearStun() { stunned_ = false; }
    int incrementIdle() { return ++idleCount_; }
    void onAttack() { ++debuffTurnCount_; }
    void onSiphonSoul() { debuffTurnCount_ = 0; }

    Intent decide(CombatState& combat, Monster*) override {
        if (asleep_) {
            recordMoveId(SLEEP);
            return Intent::unknown().withMove(SLEEP, "Sleep");
        }
        if (stunned_) {
            recordMoveId(STUNNED);
            return Intent::stun().withMove(STUNNED, "Stunned");
        }
        if (debuffTurnCount_ >= 2 || lastTwoMoves(ATTACK)) {
            recordMoveId(SIPHON_SOUL);
            return Intent::debuff(combat.player).withMove(SIPHON_SOUL, "Siphon Soul");
        }
        recordMoveId(ATTACK);
        return Intent::attack(attackDmg_, 1, combat.player).withMove(ATTACK, "Attack");
    }

private:
    int asc_ = 0;
    int attackDmg_ = 0;
    bool asleep_ = true;
    bool stunned_ = false;
    int idleCount_ = 0;
    int debuffTurnCount_ = 0;
};

class Lagavulin final : public Monster {
public:
    explicit Lagavulin(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::LAGAVULIN).name, 0, MonsterId::LAGAVULIN),
          brain_(std::make_shared<LagavulinBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::LAGAVULIN);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        debuffAmt_ = kLagavulinMoves.debuffAmt[asc];
        metallicizeAmt_ = kLagavulinMoves.metallicize[asc];
    }

    void usePreBattleAction(GameEngine& engine) override {
        auto self = std::static_pointer_cast<Monster>(shared_from_this());
        block = metallicizeAmt_;
        engine.actionManager.addAction(
            std::make_unique<ApplyPowerAction>(self, self, createPower(PowerId::METALLICIZE, metallicizeAmt_)));

        std::weak_ptr<Monster> weakSelf = self;
        engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto m = weakSelf.lock();
                if (!m) return false;
                auto* selfPtr = static_cast<Lagavulin*>(m.get());
                if (!selfPtr->brain_->isAsleep()) return false;
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target != m.get()) return true;
                if (m->current_hp > 0) {
                    selfPtr->brain_->wakeUp(true);
                    m->setIntent(Intent::stun().withMove(STUNNED, "Stunned"));
                    if (auto met = m->getPower(PowerId::METALLICIZE)) {
                        eng.actionManager.addAction(
                            std::make_unique<RemoveSpecificPowerAction>(m, met));
                    }
                    return false;
                }
                return true;
            });
    }

    void takeTurn(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        Monster::takeTurn(engine);

        if (move == STUNNED) {
            brain_->clearStun();
        } else if (move == ATTACK) {
            brain_->onAttack();
        }
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        if (move == SLEEP) {
            if (brain_->incrementIdle() >= 3) {
                brain_->wakeUp(false);
                if (auto met = getPower(PowerId::METALLICIZE)) {
                    engine.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(shared_from_this(), met));
                }
            }
        } else if (move == SIPHON_SOUL) {
            brain_->onSiphonSoul();
            auto self = shared_from_this();
            auto player = engine.combatState->player;
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                self, player, createPower(PowerId::AGILITY, debuffAmt_)));
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                self, player, createPower(PowerId::STRENGTH, debuffAmt_)));
        }
    }

private:
    std::shared_ptr<LagavulinBrain> brain_;
    int debuffAmt_ = 0;
    int metallicizeAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_LAGAVULIN(int ascensionLevel) {
    return std::make_shared<Lagavulin>(ascensionLevel);
}
