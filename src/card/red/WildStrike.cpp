#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/card/Cards.h"

class WildStrikeCard final : public CloneableCard<WildStrikeCard> {
public:
    WildStrikeCard() : CloneableCard(CardId::WILD_STRIKE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
            createCard(CardId::WOUND), PileType::DRAW_PILE, 1));
    }
};

std::shared_ptr<AbstractCard> makeCard_WILD_STRIKE() {
    return std::make_shared<WildStrikeCard>();
}
