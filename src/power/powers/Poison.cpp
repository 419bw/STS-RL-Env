#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"
#include "src/utils/Logger.h"

class PoisonPower final : public AbstractPower {
public:
    explicit PoisonPower(int amount) : AbstractPower(PowerId::POISON, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) {
                    return false;
                }

                Character* current_turn_char = static_cast<Character*>(context);
                if (current_turn_char == self->getOwner().get()) {
                    if (self->getAmount() == 0) {
                        eng.actionManager.addAction(std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
                    } else {
                        ENGINE_TRACE("PoisonPower 触发: " << self->getAmount() << " 层中毒造成伤害");
                        eng.actionManager.addAction(std::make_unique<LoseHpAction>(self->getOwner(), self->getAmount()));
                        eng.actionManager.addAction(std::make_unique<ReducePowerAction>(self->getOwner(), self, 1));
                    }
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_POISON(int amount) {
    return std::make_shared<PoisonPower>(amount);
}
