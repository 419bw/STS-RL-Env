#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class AngerCard final : public CloneableCard<AngerCard> {
public:
    AngerCard() : CloneableCard(CardId::ANGER) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
            clone(), PileType::DISCARD_PILE, 1));
    }
};

std::shared_ptr<AbstractCard> makeCard_ANGER() {
    return std::make_shared<AngerCard>();
}
