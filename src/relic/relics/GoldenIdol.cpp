#include "src/relic/AbstractRelic.h"
#include <cmath>

class GoldenIdolRelic final : public AbstractRelic {
public:
    GoldenIdolRelic() : AbstractRelic(RelicId::GOLDEN_IDOL) {}

    int modifyGoldGain(int amount) const override {
        return amount + static_cast<int>(std::round(amount * kGoldenIdolParams.goldBonusFraction));
    }
};

std::shared_ptr<AbstractRelic> makeRelic_GOLDEN_IDOL() {
    return std::make_shared<GoldenIdolRelic>();
}
