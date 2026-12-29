#include "src/power/AbstractPower.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class JuggernautPower final : public AbstractPower {
public:
    explicit JuggernautPower(int amount) : AbstractPower(PowerId::JUGGERNAUT, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_BLOCK_GAINED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context == self->getOwner().get()) {
                    eng.actionManager.addAction(std::make_unique<RandomDamageAction>(
                        self->getOwner(), self->getAmount(), DamageType::THORNS));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_JUGGERNAUT(int amount) {
    return std::make_shared<JuggernautPower>(amount);
}
