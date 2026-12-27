#include "src/power/AbstractPower.h"

class StrengthPower final : public AbstractPower {
public:
    explicit StrengthPower(int amount) : AbstractPower(PowerId::STRENGTH, amount) {}

    float atDamageGive(float damage, DamageType type) override {
        if (type != DamageType::ATTACK) return damage;
        return damage + getAmount();
    }
};

std::shared_ptr<AbstractPower> makePower_STRENGTH(int amount) {
    return std::make_shared<StrengthPower>(amount);
}
