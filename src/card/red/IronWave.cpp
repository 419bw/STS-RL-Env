#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class IronWaveCard final : public CloneableCard<IronWaveCard> {
public:
    IronWaveCard() : CloneableCard(CardId::IRON_WAVE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            combat.player, stats().block));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_IRON_WAVE() {
    return std::make_shared<IronWaveCard>();
}
