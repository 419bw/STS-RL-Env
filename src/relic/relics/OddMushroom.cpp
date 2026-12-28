#include "src/relic/AbstractRelic.h"
#include "src/core/Queries.h"

class OddMushroomRelic final : public AbstractRelic {
public:
    OddMushroomRelic() : AbstractRelic(RelicId::ODD_MUSHROOM) {}

    void onQuery(VulnerableMultiplierQuery& query) override {
        if (query.target == owner) {
            query.multiplier = kOddMushroomParams.vulnerableMultiplier;
        }
    }
};

std::shared_ptr<AbstractRelic> makeRelic_ODD_MUSHROOM() {
    return std::make_shared<OddMushroomRelic>();
}
