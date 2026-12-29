#include "src/relic/AbstractRelic.h"
#include "src/core/Queries.h"
#include <algorithm>

class CalipersRelic final : public AbstractRelic {
public:
    CalipersRelic() : AbstractRelic(RelicId::CALIPERS) {}

    void onQuery(BlockDecayQuery& query) override {
        if (query.target == owner) {
            query.nextBlock = std::max(0, query.currentBlock - kCalipersParams.blockLoss);
        }
    }
};

std::shared_ptr<AbstractRelic> makeRelic_CALIPERS() {
    return std::make_shared<CalipersRelic>();
}
