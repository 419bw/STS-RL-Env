#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/action/LambdaAction.h"
#include "src/system/DeckSystem.h"

class BurnCard final : public CloneableCard<BurnCard> {
public:
    BurnCard() : CloneableCard(CardId::BURN) {}

    void use(GameEngine&, std::shared_ptr<Character>) override {}

    void onEndOfTurnInHand(GameEngine& engine, const std::shared_ptr<AbstractCard>& self) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, combat.player, stats().magic, DamageType::THORNS));
        // 对齐原版 dontTriggerOnUseCard 自动结算：不发 ON_CARD_PLAYED / ON_CARD_DISCARDED
        engine.actionManager.addAction(LambdaAction::make(
            combat.player,
            [self](GameEngine& eng, Character*) {
                DeckSystem::moveToDiscardSilent(eng, self);
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_BURN() {
    return std::make_shared<BurnCard>();
}
