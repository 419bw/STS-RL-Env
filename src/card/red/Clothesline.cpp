#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"

class ClotheslineCard final : public CloneableCard<ClotheslineCard> {
public:
    ClotheslineCard() : CloneableCard(CardId::CLOTHESLINE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, target, createPower(PowerId::WEAK, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_CLOTHESLINE() {
    return std::make_shared<ClotheslineCard>();
}
