#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class TwinStrikeCard final : public CloneableCard<TwinStrikeCard> {
public:
    TwinStrikeCard() : CloneableCard(CardId::TWIN_STRIKE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        for (int i = 0; i < stats().magic; ++i) {
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                combat.player, target, stats().damage, DamageType::ATTACK));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_TWIN_STRIKE() {
    return std::make_shared<TwinStrikeCard>();
}
