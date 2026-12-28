#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class CarnageCard final : public CloneableCard<CarnageCard> {
public:
    CarnageCard() : CloneableCard(CardId::CARNAGE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        if (!target) return;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_CARNAGE() {
    return std::make_shared<CarnageCard>();
}
