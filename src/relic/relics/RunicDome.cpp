#include "src/relic/AbstractRelic.h"

class RunicDomeRelic final : public AbstractRelic {
public:
    RunicDomeRelic() : AbstractRelic(RelicId::RUNIC_DOME) {}

    bool canSeeEnemyIntents() const override { return false; }
};

std::shared_ptr<AbstractRelic> makeRelic_RUNIC_DOME() {
    return std::make_shared<RunicDomeRelic>();
}
