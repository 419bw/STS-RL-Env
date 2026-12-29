#include "src/relic/AbstractRelic.h"
#include "src/core/Queries.h"

class PaperFrogRelic final : public AbstractRelic {
public:
    PaperFrogRelic() : AbstractRelic(RelicId::PAPER_FROG) {}

    void onQuery(VulnerableMultiplierQuery& query) override {
        if (query.source == owner && query.target != owner) {
            query.multiplier = kPaperFrogParams.vulnerableMultiplier;
        }
    }
};

std::shared_ptr<AbstractRelic> makeRelic_PAPER_FROG() {
    return std::make_shared<PaperFrogRelic>();
}
