#include "src/power/AbstractPower.h"

class SplitPower final : public AbstractPower {
public:
    explicit SplitPower(int amount) : AbstractPower(PowerId::SPLIT, amount) {}

    void stackPower(int) override {}
};

std::shared_ptr<AbstractPower> makePower_SPLIT(int amount) {
    return std::make_shared<SplitPower>(amount);
}
