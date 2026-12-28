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

enum MoveId { FLAME_TACKLE = 1, SPLIT = 3, FRAIL_LICK = 4 };

class SpikeSlimeLBrain final : public IntentBrain {
public:
    explicit SpikeSlimeLBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        tackleDmg_ = kSpikeSlimeLMoves.tackleDmg[asc_];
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
    int tackleDmg_ = 0;
    bool splitPending_ = false;

    Intent makeTackle(CombatState& combat) const {
        return Intent::attackDebuff(tackleDmg_, 1, combat.player)
               .withMove(FLAME_TACKLE, "Flame Tackle");
    }

    Intent makeLick(CombatState& combat) const {
        return Intent::debuff(combat.player)
               .withMove(FRAIL_LICK, "Lick");
    }

    Intent pickMove(CombatState& combat, int roll) {
        if (roll < 30) {
            return lastTwoMoves(FLAME_TACKLE) ? makeLick(combat) : makeTackle(combat);
        }
        bool blocked = (asc_ >= 17) ? lastMove(FRAIL_LICK) : lastTwoMoves(FRAIL_LICK);
        return blocked ? makeTackle(combat) : makeLick(combat);
    }
};

class SpikeSlimeL final : public Monster {
public:
    explicit SpikeSlimeL(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::SPIKE_SLIME_L).name, 0, MonsterId::SPIKE_SLIME_L),
          brain_(std::make_shared<SpikeSlimeLBrain>(ascensionLevel)),
          asc_(std::max(0, std::min(20, ascensionLevel))) {
        setBrain(brain_);
        const MonsterDef& def = getMonsterDef(MonsterId::SPIKE_SLIME_L);
        max_hp = (def.hpMin[asc_] + def.hpMax[asc_]) / 2;
        current_hp = max_hp;
        slimedCount_ = kSpikeSlimeLMoves.slimedCount[asc_];
        frailAmt_ = kSpikeSlimeLMoves.frail[asc_];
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
                auto* selfPtr = static_cast<SpikeSlimeL*>(m.get());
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
        if (move == FLAME_TACKLE) {
            engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                createCard(CardId::SLIMED), PileType::DISCARD_PILE, slimedCount_));
        } else if (move == FRAIL_LICK) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                shared_from_this(), engine.combatState->player,
                createPower(PowerId::FRAIL, frailAmt_)));
        } else if (move == SPLIT) {
            auto self = std::static_pointer_cast<Monster>(shared_from_this());
            engine.actionManager.addAction(std::make_unique<SplitMonsterAction>(
                self, std::vector<std::shared_ptr<Monster>>{
                    createMonster(MonsterId::SPIKE_SLIME_M, asc_),
                    createMonster(MonsterId::SPIKE_SLIME_M, asc_),
                }));
        }
    }

private:
    std::shared_ptr<SpikeSlimeLBrain> brain_;
    int asc_ = 0;
    int slimedCount_ = 0;
    int frailAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_SPIKE_SLIME_L(int ascensionLevel) {
    return std::make_shared<SpikeSlimeL>(ascensionLevel);
}
