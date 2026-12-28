#include "src/character/Character.h"
#include "src/character/Monsters.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/DeckActions.h"
#include "src/action/PowerActions.h"
#include "src/action/TurnActions.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

enum MoveId { WOUND_TACKLE = 1, NORMAL_TACKLE = 2, SPLIT = 3, WEAK_LICK = 4 };

class AcidSlimeLBrain final : public IntentBrain {
public:
    explicit AcidSlimeLBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        spitDmg_ = kAcidSlimeLMoves.spitDmg[asc_];
        tackleDmg_ = kAcidSlimeLMoves.tackleDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        splitPending_ = false;
    }

    void triggerSplit() { splitPending_ = true; }
    bool isSplitPending() const { return splitPending_; }

    Intent decide(CombatState& combat, Monster*) override {
        if (splitPending_) {
            return Intent::unknown().withMove(SPLIT, "Split");
        }
        int roll = std::uniform_int_distribution<int>(0, 99)(combat.combatRng.aiRng);
        Intent intent = pickMove(combat, roll);
        recordMoveId(intent.move_id);
        return intent;
    }

private:
    int asc_ = 0;
    int spitDmg_ = 0;
    int tackleDmg_ = 0;
    bool splitPending_ = false;

    Intent makeSpit(CombatState& combat) const {
        return Intent::attackDebuff(spitDmg_, 1, combat.player)
               .withMove(WOUND_TACKLE, "Corrosive Spit");
    }

    Intent makeTackle(CombatState& combat) const {
        return Intent::attack(tackleDmg_, 1, combat.player)
               .withMove(NORMAL_TACKLE, "Tackle");
    }

    Intent makeLick(CombatState& combat) const {
        return Intent::debuff(combat.player)
               .withMove(WEAK_LICK, "Lick");
    }

    Intent pickMove(CombatState& combat, int roll) {
        int spitCut = (asc_ >= 17) ? 40 : 30;
        if (roll < spitCut) {
            if (lastTwoMoves(WOUND_TACKLE)) {
                return std::bernoulli_distribution(0.5)(combat.combatRng.aiRng)
                    ? makeTackle(combat) : makeLick(combat);
            }
            return makeSpit(combat);
        }
        if (roll < 70) {
            bool blocked = (asc_ >= 17) ? lastTwoMoves(NORMAL_TACKLE) : lastMove(NORMAL_TACKLE);
            if (blocked) {
                return std::bernoulli_distribution(asc_ >= 17 ? 0.5 : 0.4)(combat.combatRng.aiRng)
                    ? makeSpit(combat) : makeLick(combat);
            }
            return makeTackle(combat);
        }
        bool blocked = (asc_ >= 17) ? lastMove(WEAK_LICK) : lastTwoMoves(WEAK_LICK);
        if (blocked) {
            return std::bernoulli_distribution(0.4)(combat.combatRng.aiRng)
                ? makeSpit(combat) : makeTackle(combat);
        }
        return makeLick(combat);
    }
};

class AcidSlimeL final : public Monster {
public:
    explicit AcidSlimeL(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::ACID_SLIME_L).name, 0, MonsterId::ACID_SLIME_L),
          brain_(std::make_shared<AcidSlimeLBrain>(ascensionLevel)),
          asc_(std::max(0, std::min(20, ascensionLevel))) {
        setBrain(brain_);
        const MonsterDef& def = getMonsterDef(MonsterId::ACID_SLIME_L);
        max_hp = (def.hpMin[asc_] + def.hpMax[asc_]) / 2;
        current_hp = max_hp;
        slimedCount_ = kAcidSlimeLMoves.slimedCount[asc_];
        weakAmt_ = kAcidSlimeLMoves.weak[asc_];
    }

    void usePreBattleAction(GameEngine& engine) override {
        auto self = std::static_pointer_cast<Monster>(shared_from_this());
        engine.actionManager.addAction(
            std::make_unique<ApplyPowerAction>(self, self, createPower(PowerId::SPLIT, -1)));

        std::weak_ptr<Monster> weakSelf = self;
        engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [weakSelf](GameEngine&, void* context) -> bool {
                auto m = weakSelf.lock();
                if (!m) return false;
                auto* selfPtr = static_cast<AcidSlimeL*>(m.get());
                if (selfPtr->brain_->isSplitPending()) return false;
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target != m.get()) return true;
                if (m->current_hp > 0 && m->current_hp <= m->max_hp / 2) {
                    selfPtr->brain_->triggerSplit();
                    m->setIntent(Intent::unknown().withMove(SPLIT, "Split"));
                    return false;
                }
                return true;
            });
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        if (move == WOUND_TACKLE) {
            engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                createCard(CardId::SLIMED), PileType::DISCARD_PILE, slimedCount_));
        } else if (move == WEAK_LICK) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::WEAK, weakAmt_)));
        } else if (move == SPLIT) {
            auto self = std::static_pointer_cast<Monster>(shared_from_this());
            engine.actionManager.addAction(std::make_unique<SplitMonsterAction>(
                self, std::vector<std::shared_ptr<Monster>>{
                    createMonster(MonsterId::ACID_SLIME_M, asc_),
                    createMonster(MonsterId::ACID_SLIME_M, asc_),
                }));
        }
    }

private:
    std::shared_ptr<AcidSlimeLBrain> brain_;
    int asc_ = 0;
    int slimedCount_ = 0;
    int weakAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_ACID_SLIME_L(int ascensionLevel) {
    return std::make_shared<AcidSlimeL>(ascensionLevel);
}
