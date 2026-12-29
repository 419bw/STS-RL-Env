#include "src/power/AbstractPower.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class RagePower final : public AbstractPower {
public:
    explicit RagePower(int amount) : AbstractPower(PowerId::RAGE, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* ctx = static_cast<CardPlayedContext*>(context);
                if (ctx->card->type == CardType::ATTACK) {
                    eng.actionManager.addAction(std::make_unique<GainBlockAction>(
                        self->getOwner(), self->getAmount()));
                }
                return true;
            });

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

std::shared_ptr<AbstractPower> makePower_RAGE(int amount) {
    return std::make_shared<RagePower>(amount);
}
