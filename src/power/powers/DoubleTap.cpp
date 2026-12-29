#include "src/power/AbstractPower.h"
#include "src/action/CardPlayActions.h"
#include "src/action/PowerActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class DoubleTapPower final : public AbstractPower {
public:
    explicit DoubleTapPower(int amount) : AbstractPower(PowerId::DOUBLE_TAP, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* ctx = static_cast<CardPlayedContext*>(context);
                if (ctx->afterPlay == CardAfterPlay::PURGE
                    || ctx->card->type != CardType::ATTACK
                    || self->getAmount() <= 0) {
                    return true;
                }
                auto copy = ctx->card->clone();
                copy->energyOnUse = ctx->rawEnergyOnUse;
                eng.combatState->limbo.push_back(copy);

                CardPlayOptions opts;
                opts.freeToPlay = true;
                opts.recheckLegality = true;
                opts.preserveEnergyOnUse = true;
                opts.afterPlay = CardAfterPlay::PURGE;
                eng.actionManager.addAction(
                    std::make_unique<PlayCardAction>(copy, ctx->target, opts));

                self->setAmount(self->getAmount() - 1);
                if (self->getAmount() <= 0) {
                    eng.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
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

std::shared_ptr<AbstractPower> makePower_DOUBLE_TAP(int amount) {
    return std::make_shared<DoubleTapPower>(amount);
}
