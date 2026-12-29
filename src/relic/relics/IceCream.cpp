#include "src/relic/AbstractRelic.h"
#include "src/core/Queries.h"

class IceCreamRelic final : public AbstractRelic {
public:
    IceCreamRelic() : AbstractRelic(RelicId::ICE_CREAM) {}

    void onQuery(EnergyRechargeQuery& query) override {
        query.nextEnergy = query.currentEnergy + query.maxEnergy;
    }
};

std::shared_ptr<AbstractRelic> makeRelic_ICE_CREAM() {
    return std::make_shared<IceCreamRelic>();
}
