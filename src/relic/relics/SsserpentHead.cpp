#include "src/relic/AbstractRelic.h"
#include "src/action/RunActions.h"

class SsserpentHeadRelic final : public AbstractRelic {
public:
    SsserpentHeadRelic() : AbstractRelic(RelicId::SSSERPENT_HEAD) {}

    void onEnterEventRoom(GameEngine& engine) override {
        RunActions::gainGold(engine, kSsserpentHeadParams.gold);
    }
};

std::shared_ptr<AbstractRelic> makeRelic_SSSERPENT_HEAD() {
    return std::make_shared<SsserpentHeadRelic>();
}
