#include "src/power/AbstractPower.h"

class ThieveryPower final : public AbstractPower {
public:
    explicit ThieveryPower(int amount) : AbstractPower(PowerId::THIEVERY, amount) {}
};

std::shared_ptr<AbstractPower> makePower_THIEVERY(int amount) {
    return std::make_shared<ThieveryPower>(amount);
}
