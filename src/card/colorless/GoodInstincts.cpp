#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class GoodInstinctsCard final : public CloneableCard<GoodInstinctsCard> {
public:
    GoodInstinctsCard() : CloneableCard(CardId::GOOD_INSTINCTS) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(GainBlockAction::fromCard(combat.player, stats().block));
    }
};

std::shared_ptr<AbstractCard> makeCard_GOOD_INSTINCTS() {
    return std::make_shared<GoodInstinctsCard>();
}
