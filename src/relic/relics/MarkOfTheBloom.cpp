#include "src/relic/AbstractRelic.h"
#include "src/core/Queries.h"

class MarkOfTheBloomRelic final : public AbstractRelic {
public:
    MarkOfTheBloomRelic() : AbstractRelic(RelicId::MARK_OF_THE_BLOOM) {}

    void onQuery(HealAmountQuery& query) override {
        if (query.target == owner) {
            query.amount = 0;
        }
    }
};

std::shared_ptr<AbstractRelic> makeRelic_MARK_OF_THE_BLOOM() {
    return std::make_shared<MarkOfTheBloomRelic>();
}
