#include "src/power/AbstractPower.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/action/PowerActions.h"

class ArtifactPower final : public AbstractPower {
public:
    explicit ArtifactPower(int amount) : AbstractPower(PowerId::ARTIFACT, amount) {}

    void onQuery(PowerApplyQuery& query) override {
        if (!query.power || query.power->type != PowerType::DEBUFF || getAmount() <= 0) {
            return;
        }

        query.cancelled = true;
        if (getAmount() == 1) {
            query.engine.actionManager.addActionToFront(
                std::make_unique<RemoveSpecificPowerAction>(getOwner(), shared_from_this()));
        } else {
            query.engine.actionManager.addActionToFront(
                std::make_unique<ReducePowerAction>(getOwner(), shared_from_this(), 1));
        }
    }
};

std::shared_ptr<AbstractPower> makePower_ARTIFACT(int amount) {
    return std::make_shared<ArtifactPower>(amount);
}
