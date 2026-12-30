#include "src/card/AbstractCard.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"

class EnlightenmentCard final : public CloneableCard<EnlightenmentCard> {
public:
    EnlightenmentCard() : CloneableCard(CardId::ENLIGHTENMENT) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        bool forCombat = upgraded;
        engine.actionManager.addAction(LambdaAction::make(
            combat.player, [forCombat](GameEngine& eng, Character*) {
                for (const auto& c : eng.combatState->hand) {
                    if (!c) continue;
                    if (c->getEffectiveCost() > 1) {
                        c->setCostForTurn(1);
                    }
                    if (forCombat && c->cost > 1) {
                        c->cost = 1;
                    }
                }
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_ENLIGHTENMENT() {
    return std::make_shared<EnlightenmentCard>();
}
