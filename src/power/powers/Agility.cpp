#include "src/power/AbstractPower.h"
#include "src/utils/Logger.h"
#include <cmath>

class AgilityPower final : public AbstractPower {
public:
    explicit AgilityPower(int amount) : AbstractPower(PowerId::AGILITY, amount) {
        syncType();
    }

    void stackPower(int stackAmount) override {
        AbstractPower::stackPower(stackAmount);
        syncType();
    }

    float atBlockGive(float block) override {
        float newBlock = block + getAmount();
        if (std::isnan(newBlock) || !std::isfinite(newBlock)) {
            ENGINE_TRACE("[" << name << "] 检测到非法格挡值: " << newBlock << "，强制归零");
            newBlock = 0;
        } else if (newBlock < 0) {
            newBlock = 0;
        }

        ENGINE_TRACE("[" << name << "] 格挡修饰: " << block << " -> " << newBlock);
        return newBlock;
    }

private:
    void syncType() {
        type = (getAmount() < 0) ? PowerType::DEBUFF : PowerType::BUFF;
    }
};

std::shared_ptr<AbstractPower> makePower_AGILITY(int amount) {
    return std::make_shared<AgilityPower>(amount);
}
