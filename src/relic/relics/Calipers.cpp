#include "src/relic/AbstractRelic.h"
#include "src/core/Queries.h"
#include <algorithm>

class CalipersRelic final : public AbstractRelic {
public:
    CalipersRelic() : AbstractRelic(RelicId::CALIPERS) {}

    void onQuery(BlockDecayQuery& query) override {
        if (query.target == owner) {
            // 与 Barricade/Blur 等保留全甲的 Power 取较大值，避免遗物查询后跑覆盖全额保留
            query.nextBlock = std::max(query.nextBlock, query.currentBlock - kCalipersParams.blockLoss);
        }
    }
};

std::shared_ptr<AbstractRelic> makeRelic_CALIPERS() {
    return std::make_shared<CalipersRelic>();
}
