#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"
#include "src/character/Character.h"
#include "src/core/Queries.h"
#include "src/utils/Logger.h"

class VulnerablePower final : public AbstractPower {
public:
    explicit VulnerablePower(int amount) : AbstractPower(PowerId::VULNERABLE, amount) {}

    float atDamageReceive(float damage, DamageType type, Character* source = nullptr) override {
        if (type != DamageType::ATTACK || getAmount() <= 0) {
            return damage;
        }

        VulnerableMultiplierQuery query{source, getOwner().get()};
        if (source) {
            source->processQuery(query);
        }
        if (getOwner()) {
            getOwner()->processQuery(query);
        }

        float final_damage = damage * query.multiplier;
        ENGINE_TRACE("[" << name << "] 伤害修饰: " << damage << " -> " << final_damage
                     << " (x" << query.multiplier << " 倍率)");
        return final_damage;
    }

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_ROUND_END,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) {
                    return false;
                }

                if (self->isJustApplied()) {
                    self->setJustApplied(false);
                    ENGINE_TRACE("VulnerablePower 保护罩解除: 下轮次开始正常掉层");
                    return true;
                }

                if (self->getAmount() == 0) {
                    eng.actionManager.addAction(std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
                } else {
                    eng.actionManager.addAction(std::make_unique<ReducePowerAction>(self->getOwner(), self, 1));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_VULNERABLE(int amount) {
    return std::make_shared<VulnerablePower>(amount);
}
