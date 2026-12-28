#include "src/power/AbstractPower.h"
#include "src/card/AbstractCard.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/PowerActions.h"

class EntanglePower final : public AbstractPower {
public:
    explicit EntanglePower(int amount) : AbstractPower(PowerId::ENTANGLE, amount) {}

    void stackPower(int) override {}

    void onQuery(CanPlayCardQuery& query) override {
        if (query.card && query.card->type == CardType::ATTACK) {
            query.canPlay = false;
        }
    }

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (context == owner.get()) {
                    eng.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(owner, self));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_ENTANGLE(int amount) {
    return std::make_shared<EntanglePower>(amount);
}
