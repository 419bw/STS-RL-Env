#include "src/power/AbstractPower.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class BrutalityPower final : public AbstractPower {
public:
    explicit BrutalityPower(int amount) : AbstractPower(PowerId::BRUTALITY, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context == self->getOwner().get()) {
                    eng.actionManager.addAction(std::make_unique<LoseHpAction>(
                        self->getOwner(), self->getAmount(), self->getOwner()));
                    eng.actionManager.addAction(std::make_unique<DrawCardsAction>(self->getAmount()));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_BRUTALITY(int amount) {
    return std::make_shared<BrutalityPower>(amount);
}
