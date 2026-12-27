#include "src/relic/AbstractRelic.h"
#include <algorithm>

class TungstenRodRelic final : public AbstractRelic {
public:
    TungstenRodRelic() : AbstractRelic(RelicId::TUNGSTEN_ROD) {}

    int modifyHpLoss(int amount) const override {
        return std::max(0, amount - kTungstenRodParams.hpLossReduction);
    }
};

std::shared_ptr<AbstractRelic> makeRelic_TUNGSTEN_ROD() {
    return std::make_shared<TungstenRodRelic>();
}
