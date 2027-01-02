#include "src/power/AbstractPower.h"
#include "src/core/Queries.h"

class BarricadePower final : public AbstractPower {
public:
    explicit BarricadePower(int amount) : AbstractPower(PowerId::BARRICADE, amount) {}

    void onQuery(BlockDecayQuery& query) override {
        if (query.target == getOwner().get()) {
            query.nextBlock = query.currentBlock;
        }
    }
};

std::shared_ptr<AbstractPower> makePower_BARRICADE(int amount) {
    return std::make_shared<BarricadePower>(amount);
}
