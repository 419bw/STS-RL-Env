#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class ClashCard final : public CloneableCard<ClashCard> {
public:
    ClashCard() : CloneableCard(CardId::CLASH) {}

    bool canUse(GameEngine& engine, const std::shared_ptr<Character>&) const override {
        for (const auto& c : engine.combatState->hand) {
            if (c->type != CardType::ATTACK) return false;
        }
        return true;
    }

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_CLASH() {
    return std::make_shared<ClashCard>();
}
