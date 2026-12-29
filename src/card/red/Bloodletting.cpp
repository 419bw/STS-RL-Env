#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class BloodlettingCard final : public CloneableCard<BloodlettingCard> {
public:
    BloodlettingCard() : CloneableCard(CardId::BLOODLETTING) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 3, player));
        engine.actionManager.addAction(std::make_unique<GainEnergyAction>(player, stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_BLOODLETTING() {
    return std::make_shared<BloodlettingCard>();
}
