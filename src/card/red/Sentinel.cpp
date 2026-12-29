#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class SentinelCard final : public CloneableCard<SentinelCard> {
public:
    SentinelCard() : CloneableCard(CardId::SENTINEL) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(GainBlockAction::fromCard(
            engine.combatState->player, stats().block));
    }

    void onExhaust(GameEngine& engine, const std::shared_ptr<AbstractCard>&) override {
        engine.actionManager.addActionToFront(std::make_unique<GainEnergyAction>(
            engine.combatState->player, stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_SENTINEL() {
    return std::make_shared<SentinelCard>();
}
