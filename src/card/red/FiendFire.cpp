#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class FiendFireCard final : public CloneableCard<FiendFireCard> {
public:
    FiendFireCard() : CloneableCard(CardId::FIEND_FIRE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        auto toExhaust = combat.hand;
        for (const auto& c : toExhaust) {
            engine.actionManager.addAction(std::make_unique<SpecificCardExhaustAction>(c));
        }
        for (size_t i = 0; i < toExhaust.size(); ++i) {
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                combat.player, target, stats().damage, DamageType::ATTACK));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_FIEND_FIRE() {
    return std::make_shared<FiendFireCard>();
}
