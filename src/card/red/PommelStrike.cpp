#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class PommelStrikeCard final : public CloneableCard<PommelStrikeCard> {
public:
    PommelStrikeCard() : CloneableCard(CardId::POMMEL_STRIKE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_POMMEL_STRIKE() {
    return std::make_shared<PommelStrikeCard>();
}
