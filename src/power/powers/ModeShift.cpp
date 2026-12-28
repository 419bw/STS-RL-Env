#include "src/power/AbstractPower.h"

class ModeShiftPower final : public AbstractPower {
public:
    explicit ModeShiftPower(int amount) : AbstractPower(PowerId::MODE_SHIFT, amount) {}
};

std::shared_ptr<AbstractPower> makePower_MODE_SHIFT(int amount) {
    return std::make_shared<ModeShiftPower>(amount);
}
