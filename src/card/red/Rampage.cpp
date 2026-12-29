#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class RampageCard final : public CloneableCard<RampageCard> {
    int bonusDamage_ = 0;

public:
    RampageCard() : CloneableCard(CardId::RAMPAGE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, target, stats().damage + bonusDamage_, DamageType::ATTACK));
        bonusDamage_ += stats().magic;
    }
};

std::shared_ptr<AbstractCard> makeCard_RAMPAGE() {
    return std::make_shared<RampageCard>();
}
