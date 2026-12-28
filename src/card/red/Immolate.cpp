#include "src/card/AbstractCard.h"
#include "src/card/Cards.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class ImmolateCard final : public CloneableCard<ImmolateCard> {
public:
    ImmolateCard() : CloneableCard(CardId::IMMOLATE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        for (const auto& m : combat.monsters) {
            if (!m->isDead()) {
                engine.actionManager.addAction(std::make_unique<DamageAction>(
                    combat.player, m, stats().damage, DamageType::ATTACK));
            }
        }
        engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
            createCard(CardId::BURN), PileType::DISCARD_PILE, 1));
    }
};

std::shared_ptr<AbstractCard> makeCard_IMMOLATE() {
    return std::make_shared<ImmolateCard>();
}
