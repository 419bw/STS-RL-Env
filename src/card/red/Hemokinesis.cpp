#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class HemokinesisCard final : public CloneableCard<HemokinesisCard> {
public:
    HemokinesisCard() : CloneableCard(CardId::HEMOKINESIS) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, stats().magic, player));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_HEMOKINESIS() {
    return std::make_shared<HemokinesisCard>();
}
