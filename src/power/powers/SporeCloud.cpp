#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/state/CombatState.h"

class SporeCloudPower final : public AbstractPower {
public:
    explicit SporeCloudPower(int amount) : AbstractPower(PowerId::SPORE_CLOUD, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_MONSTER_DEATH,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (context != owner.get()) return true;

                // 原版 isBattleEnding()：战斗已结束时不挂孢子云易伤
                bool anyAlive = false;
                for (const auto& m : eng.combatState->monsters) {
                    if (!m->isDead()) {
                        anyAlive = true;
                        break;
                    }
                }
                if (!anyAlive) return false;

                eng.actionManager.addActionToFront(std::make_unique<ApplyPowerAction>(
                    owner, eng.combatState->player, createPower(PowerId::VULNERABLE, self->getAmount())));
                return false;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_SPORE_CLOUD(int amount) {
    return std::make_shared<SporeCloudPower>(amount);
}
