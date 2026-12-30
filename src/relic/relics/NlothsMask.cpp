#include "src/relic/AbstractRelic.h"
#include "src/state/RunState.h"

class NlothsMaskRelic final : public AbstractRelic {
public:
    NlothsMaskRelic() : AbstractRelic(RelicId::NLOTHS_MASK) {
        counter = 1;
    }

    void onChestOpenAfter(RewardContext& reward) override {
        if (counter > 0) {
            counter = -2;  // 对齐原版耗尽标记
            reward.relic = RelicId::NONE;
        }
    }
};

std::shared_ptr<AbstractRelic> makeRelic_NLOTHS_MASK() {
    return std::make_shared<NlothsMaskRelic>();
}
