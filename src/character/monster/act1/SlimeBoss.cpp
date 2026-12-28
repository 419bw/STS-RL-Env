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

namespace {

enum MoveId { SLAM = 1, PREP_SLAM = 2, SPLIT = 3, STICKY = 4 };

class SlimeBossBrain final : public IntentBrain {
public:
    explicit SlimeBossBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        slamDmg_ = kSlimeBossMoves.slamDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        splitPending_ = false;
        cycleStep_ = 0;
    }

    void triggerSplit() { splitPending_ = true; }
    bool isSplitPending() const { return splitPending_; }

    Intent decide(CombatState& combat, Monster*) override {
        if (splitPending_) {
            return Intent::unknown().withMove(SPLIT, "Split");
        }
        int step = cycleStep_;
        cycleStep_ = (cycleStep_ + 1) % 3;
        if (step == 0) {
            recordMoveId(STICKY);
            return Intent::debuff(combat.player).withMove(STICKY, "Goop Spray");
        }
        if (step == 1) {
            recordMoveId(PREP_SLAM);
            return Intent::unknown().withMove(PREP_SLAM, "Preparing");
        }
        recordMoveId(SLAM);
        return Intent::attack(slamDmg_, 1, combat.player).withMove(SLAM, "Slam");
    }

private:
    int asc_ = 0;
    int slamDmg_ = 0;
    int cycleStep_ = 0;
    bool splitPending_ = false;
};

class SlimeBoss final : public Monster {
public:
    explicit SlimeBoss(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::SLIME_BOSS).name, 0, MonsterId::SLIME_BOSS),
          brain_(std::make_shared<SlimeBossBrain>(ascensionLevel)),
          asc_(std::max(0, std::min(20, ascensionLevel))) {
        setBrain(brain_);
        const MonsterDef& def = getMonsterDef(MonsterId::SLIME_BOSS);
        max_hp = def.hpMin[asc_];
        current_hp = max_hp;
        slimedCount_ = kSlimeBossMoves.slimedCount[asc_];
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
                auto* selfPtr = static_cast<SlimeBoss*>(m.get());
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
        if (move == STICKY) {
            engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                createCard(CardId::SLIMED), PileType::DISCARD_PILE, slimedCount_));
        } else if (move == SPLIT) {
            auto self = std::static_pointer_cast<Monster>(shared_from_this());
            engine.actionManager.addAction(std::make_unique<SplitMonsterAction>(
                self, std::vector<std::shared_ptr<Monster>>{
                    createMonster(MonsterId::ACID_SLIME_L, asc_),
                    createMonster(MonsterId::SPIKE_SLIME_L, asc_),
                }));
        }
    }

private:
    std::shared_ptr<SlimeBossBrain> brain_;
    int asc_ = 0;
    int slimedCount_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_SLIME_BOSS(int ascensionLevel) {
    return std::make_shared<SlimeBoss>(ascensionLevel);
}
