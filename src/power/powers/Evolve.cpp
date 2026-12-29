#include "src/power/AbstractPower.h"
#include "src/action/DeckActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class EvolvePower final : public AbstractPower {
public:
    explicit EvolvePower(int amount) : AbstractPower(PowerId::EVOLVE, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_DRAWN,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* card = static_cast<AbstractCard*>(context);
                if (card->type == CardType::STATUS) {
                    eng.actionManager.addAction(std::make_unique<DrawCardsAction>(self->getAmount()));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_EVOLVE(int amount) {
    return std::make_shared<EvolvePower>(amount);
}
