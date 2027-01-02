#include "src/power/AbstractPower.h"
#include "src/action/PowerActions.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class NoDrawPower final : public AbstractPower {
public:
    explicit NoDrawPower(int amount) : AbstractPower(PowerId::NO_DRAW, amount) {}

    void onQuery(CanDrawQuery& query) override {
        if (query.player == getOwner().get()) {
            query.canDraw = false;
        }
    }

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context == self->getOwner().get()) {
                    eng.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_NO_DRAW(int amount) {
    return std::make_shared<NoDrawPower>(amount);
}
