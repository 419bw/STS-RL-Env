#include "src/power/AbstractPower.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/PowerActions.h"
#include "src/power/Powers.h"

class EnragePower final : public AbstractPower {
public:
    explicit EnragePower(int amount) : AbstractPower(PowerId::ENRAGE, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        // 订阅 ON_CARD_PLAYING（早于技能牌自身动作），对齐原版 AngerPower.onUseCard
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYING,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (owner->isDead()) return false;
                auto* card = static_cast<AbstractCard*>(context);
                if (card && card->type == CardType::SKILL) {
                    eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                        owner, owner, createPower(PowerId::STRENGTH, self->getAmount())));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_ENRAGE(int amount) {
    return std::make_shared<EnragePower>(amount);
}
