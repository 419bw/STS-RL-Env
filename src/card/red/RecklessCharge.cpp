#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"

class RecklessChargeCard final : public CloneableCard<RecklessChargeCard> {
public:
    RecklessChargeCard() : CloneableCard(CardId::RECKLESS_CHARGE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
            createCard(CardId::DAZED), PileType::DRAW_PILE, 1));
    }
};

std::shared_ptr<AbstractCard> makeCard_RECKLESS_CHARGE() {
    return std::make_shared<RecklessChargeCard>();
}
