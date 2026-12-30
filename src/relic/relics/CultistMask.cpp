#include "src/relic/AbstractRelic.h"

class CultistMaskRelic final : public AbstractRelic {
public:
    CultistMaskRelic() : AbstractRelic(RelicId::CULTIST_MASK) {}
};

std::shared_ptr<AbstractRelic> makeRelic_CULTIST_MASK() {
    return std::make_shared<CultistMaskRelic>();
}
