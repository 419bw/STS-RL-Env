#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class SecondWindCard final : public CloneableCard<SecondWindCard> {
public:
    SecondWindCard() : CloneableCard(CardId::SECOND_WIND) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        auto snapshot = combat.hand;
        for (const auto& c : snapshot) {
            if (c->type != CardType::ATTACK) {
                engine.actionManager.addAction(std::make_unique<SpecificCardExhaustAction>(c));
                engine.actionManager.addAction(GainBlockAction::fromCard(
                    combat.player, stats().block));
            }
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_SECOND_WIND() {
    return std::make_shared<SecondWindCard>();
}
