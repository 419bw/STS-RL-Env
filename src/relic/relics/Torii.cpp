#include "src/relic/AbstractRelic.h"

class ToriiRelic final : public AbstractRelic {
public:
    ToriiRelic() : AbstractRelic(RelicId::TORII) {}

    int onActualHpLoss(int hpLoss, DamageType type) override {
        if (type != DamageType::ATTACK) {
            return hpLoss;
        }
        if (hpLoss > 0 && hpLoss <= kToriiParams.maxHpLoss) {
            return kToriiParams.overrideHpLoss;
        }
        return hpLoss;
    }
};

std::shared_ptr<AbstractRelic> makeRelic_TORII() {
    return std::make_shared<ToriiRelic>();
}
