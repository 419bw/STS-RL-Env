#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class SearingBlowCard final : public CloneableCard<SearingBlowCard> {
public:
    SearingBlowCard() : CloneableCard(CardId::SEARING_BLOW) {}

    bool canUpgrade() const override { return true; }

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        int n = upgradeCount;
        int dmg = getCardDef(cardId).base.damage + n * (n + 7) / 2;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, target, dmg, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_SEARING_BLOW() {
    return std::make_shared<SearingBlowCard>();
}
