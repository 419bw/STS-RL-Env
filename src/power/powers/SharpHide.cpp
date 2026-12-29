#include "src/power/AbstractPower.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/CombatActions.h"

class SharpHidePower final : public AbstractPower {
public:
    explicit SharpHidePower(int amount) : AbstractPower(PowerId::SHARP_HIDE, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        // 对齐原版 onUseCard：按每打出一张攻击牌触发 1 次（无关段数）
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (owner->isDead()) return false;
                auto* ctx = static_cast<CardPlayedContext*>(context);
                if (ctx->card && ctx->card->type == CardType::ATTACK) {
                    eng.actionManager.addAction(std::make_unique<DamageAction>(
                        owner, eng.combatState->player, self->getAmount(), DamageType::THORNS));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_SHARP_HIDE(int amount) {
    return std::make_shared<SharpHidePower>(amount);
}
