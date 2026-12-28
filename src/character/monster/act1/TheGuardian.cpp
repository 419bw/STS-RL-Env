#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId {
    CLOSE_UP = 1,
    FIERCE_BASH = 2,
    ROLL_ATTACK = 3,
    TWIN_SLAM = 4,
    WHIRLWIND = 5,
    CHARGING_UP = 6,
    VENT_STEAM = 7,
};

class TheGuardianBrain final : public IntentBrain {
public:
    explicit TheGuardianBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        fierceBashDmg_ = kTheGuardianMoves.fierceBashDmg[asc_];
        rollDmg_ = kTheGuardianMoves.rollDmg[asc_];
        whirlwindDmg_ = kTheGuardianMoves.whirlwindDmg[asc_];
        twinSlamDmg_ = kTheGuardianMoves.twinSlamDmg[asc_];
        chargingBlock_ = kTheGuardianMoves.chargingBlock[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        isOpen_ = true;
        closeUpPending_ = false;
        offenseStep_ = 0;
        defenseStep_ = 0;
    }

    bool isOpen() const { return isOpen_; }
    bool isCloseUpPending() const { return closeUpPending_; }

    void triggerCloseUp() {
        isOpen_ = false;
        closeUpPending_ = true;
        defenseStep_ = 0;
    }

    void onCloseUpDone() {
        closeUpPending_ = false;
    }

    void enterOffense() {
        isOpen_ = true;
        closeUpPending_ = false;
        // 对齐原版：Twin Slam 后切回进攻形态直接接 Whirlwind
        offenseStep_ = 3;
    }

    Intent decide(CombatState& combat, Monster*) override {
        if (!isOpen_) {
            if (closeUpPending_) {
                recordMoveId(CLOSE_UP);
                return Intent::buff().withMove(CLOSE_UP, "Close Up");
            }
            if (defenseStep_ == 0) {
                defenseStep_ = 1;
                recordMoveId(ROLL_ATTACK);
                return Intent::attack(rollDmg_, 1, combat.player).withMove(ROLL_ATTACK, "Roll Attack");
            }
            recordMoveId(TWIN_SLAM);
            return Intent::attackDebuff(twinSlamDmg_, 2, combat.player).withMove(TWIN_SLAM, "Twin Slam");
        }

        int step = offenseStep_;
        offenseStep_ = (offenseStep_ + 1) % 4;
        switch (step) {
            case 0:
                recordMoveId(CHARGING_UP);
                return Intent::defend(chargingBlock_).withMove(CHARGING_UP, "Charging Up");
            case 1:
                recordMoveId(FIERCE_BASH);
                return Intent::attack(fierceBashDmg_, 1, combat.player).withMove(FIERCE_BASH, "Fierce Bash");
            case 2:
                recordMoveId(VENT_STEAM);
                return Intent::debuff(combat.player).withMove(VENT_STEAM, "Vent Steam");
            default:
                recordMoveId(WHIRLWIND);
                return Intent::attack(whirlwindDmg_, 4, combat.player).withMove(WHIRLWIND, "Whirlwind");
        }
    }

private:
    int asc_ = 0;
    int fierceBashDmg_ = 0;
    int rollDmg_ = 0;
    int whirlwindDmg_ = 0;
    int twinSlamDmg_ = 0;
    int chargingBlock_ = 0;
    bool isOpen_ = true;
    bool closeUpPending_ = false;
    int offenseStep_ = 0;
    int defenseStep_ = 0;
};

class TheGuardian final : public Monster {
public:
    explicit TheGuardian(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::THE_GUARDIAN).name, 0, MonsterId::THE_GUARDIAN),
          brain_(std::make_shared<TheGuardianBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::THE_GUARDIAN);
        max_hp = def.hpMin[asc];
        current_hp = max_hp;
        defensiveBlock_ = kTheGuardianMoves.defensiveBlock[asc];
        ventDebuff_ = kTheGuardianMoves.ventDebuff[asc];
        sharpHide_ = kTheGuardianMoves.sharpHide[asc];
        dmgThreshold_ = kTheGuardianMoves.modeShift[asc];
    }

    void usePreBattleAction(GameEngine& engine) override {
        auto self = std::static_pointer_cast<Monster>(shared_from_this());
        engine.actionManager.addAction(
            std::make_unique<ApplyPowerAction>(self, self, createPower(PowerId::MODE_SHIFT, dmgThreshold_)));

        std::weak_ptr<Monster> weakSelf = self;
        engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto m = weakSelf.lock();
                if (!m) return false;
                auto* selfPtr = static_cast<TheGuardian*>(m.get());
                if (!selfPtr->brain_->isOpen() || selfPtr->brain_->isCloseUpPending() || m->current_hp <= 0) {
                    return true;
                }
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target != m.get()) return true;

                auto modeShift = m->getPower(PowerId::MODE_SHIFT);
                if (!modeShift) return true;

                int remaining = modeShift->getAmount() - ctx->info.amount;
                if (remaining <= 0) {
                    selfPtr->dmgThreshold_ += 10;
                    selfPtr->brain_->triggerCloseUp();
                    m->setIntent(Intent::buff().withMove(CLOSE_UP, "Close Up"));
                    eng.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(m, modeShift));
                    eng.actionManager.addAction(
                        std::make_unique<GainBlockAction>(m, selfPtr->defensiveBlock_));
                } else {
                    // 立即扣减，确保同批次多段伤害能读到最新剩余阈值
                    modeShift->setAmount(remaining);
                }
                return true;
            });
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        auto self = shared_from_this();
        if (move == VENT_STEAM) {
            auto player = engine.combatState->player;
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                self, player, createPower(PowerId::WEAK, ventDebuff_)));
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                self, player, createPower(PowerId::VULNERABLE, ventDebuff_)));
        } else if (move == CLOSE_UP) {
            brain_->onCloseUpDone();
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                self, self, createPower(PowerId::SHARP_HIDE, sharpHide_)));
        } else if (move == TWIN_SLAM) {
            if (auto sh = getPower(PowerId::SHARP_HIDE)) {
                engine.actionManager.addAction(
                    std::make_unique<RemoveSpecificPowerAction>(self, sh));
            }
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                self, self, createPower(PowerId::MODE_SHIFT, dmgThreshold_)));
            brain_->enterOffense();
        }
    }

private:
    std::shared_ptr<TheGuardianBrain> brain_;
    int defensiveBlock_ = 0;
    int ventDebuff_ = 0;
    int sharpHide_ = 0;
    int dmgThreshold_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_THE_GUARDIAN(int ascensionLevel) {
    return std::make_shared<TheGuardian>(ascensionLevel);
}
