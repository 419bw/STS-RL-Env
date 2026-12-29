#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class SeverSoulCard final : public CloneableCard<SeverSoulCard> {
public:
    SeverSoulCard() : CloneableCard(CardId::SEVER_SOUL) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        auto snapshot = combat.hand;
        for (const auto& c : snapshot) {
            if (c->type != CardType::ATTACK) {
                engine.actionManager.addAction(std::make_unique<SpecificCardExhaustAction>(c));
            }
        }
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_SEVER_SOUL() {
    return std::make_shared<SeverSoulCard>();
}
