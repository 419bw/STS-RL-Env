#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/CombatActions.h"

class MetallicizePower final : public AbstractPower {
public:
    explicit MetallicizePower(int amount) : AbstractPower(PowerId::METALLICIZE, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (context == owner.get()) {
                    eng.actionManager.addAction(
                        std::make_unique<GainBlockAction>(owner, self->getAmount()));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_METALLICIZE(int amount) {
    return std::make_shared<MetallicizePower>(amount);
}
