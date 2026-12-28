#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class BludgeonCard final : public CloneableCard<BludgeonCard> {
public:
    BludgeonCard() : CloneableCard(CardId::BLUDGEON) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        if (!target) return;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_BLUDGEON() {
    return std::make_shared<BludgeonCard>();
}
