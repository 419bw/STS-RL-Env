#include "src/relic/AbstractRelic.h"

class SpiritPoopRelic final : public AbstractRelic {
public:
    SpiritPoopRelic() : AbstractRelic(RelicId::SPIRIT_POOP) {}
};

std::shared_ptr<AbstractRelic> makeRelic_SPIRIT_POOP() {
    return std::make_shared<SpiritPoopRelic>();
}
