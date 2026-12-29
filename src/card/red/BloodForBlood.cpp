#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/state/CombatState.h"
#include <algorithm>

class BloodForBloodCard final : public CloneableCard<BloodForBloodCard> {
public:
    BloodForBloodCard() : CloneableCard(CardId::BLOOD_FOR_BLOOD) {}

    int resolveBaseCost(const CombatState& combat) const override {
        if (costForTurn != -99) {
            return costForTurn;
        }
        return std::max(0, cost - combat.playerHpLossCount);
    }

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_BLOOD_FOR_BLOOD() {
    return std::make_shared<BloodForBloodCard>();
}
