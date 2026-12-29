#include "src/power/AbstractPower.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class DarkEmbracePower final : public AbstractPower {
public:
    explicit DarkEmbracePower(int amount) : AbstractPower(PowerId::DARK_EMBRACE, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                eng.actionManager.addAction(std::make_unique<DrawCardsAction>(self->getAmount()));
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_DARK_EMBRACE(int amount) {
    return std::make_shared<DarkEmbracePower>(amount);
}
