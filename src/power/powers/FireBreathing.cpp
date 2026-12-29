#include "src/power/AbstractPower.h"
#include "src/action/CombatActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class FireBreathingPower final : public AbstractPower {
public:
    explicit FireBreathingPower(int amount) : AbstractPower(PowerId::FIRE_BREATHING, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_DRAWN,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* card = static_cast<AbstractCard*>(context);
                if (card->type == CardType::STATUS || card->type == CardType::CURSE) {
                    auto& combat = *eng.combatState;
                    for (const auto& m : combat.monsters) {
                        if (!m->isDead()) {
                            eng.actionManager.addAction(std::make_unique<DamageAction>(
                                combat.player, m, self->getAmount(), DamageType::THORNS));
                        }
                    }
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_FIRE_BREATHING(int amount) {
    return std::make_shared<FireBreathingPower>(amount);
}
