#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class SwordBoomerangCard final : public CloneableCard<SwordBoomerangCard> {
public:
    SwordBoomerangCard() : CloneableCard(CardId::SWORD_BOOMERANG) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        for (int i = 0; i < stats().magic; ++i) {
            engine.actionManager.addAction(std::make_unique<RandomDamageAction>(
                combat.player, stats().damage, DamageType::ATTACK));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_SWORD_BOOMERANG() {
    return std::make_shared<SwordBoomerangCard>();
}
