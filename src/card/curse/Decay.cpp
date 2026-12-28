#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"
#include "src/system/DeckSystem.h"

class DecayCard final : public CloneableCard<DecayCard> {
public:
    DecayCard() : CloneableCard(CardId::DECAY) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}

    void onEndOfTurnInHand(GameEngine& engine, const std::shared_ptr<AbstractCard>& self) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            player, player, stats().magic, DamageType::THORNS));
        // 对齐原版 dontTriggerOnUseCard 自动结算：不发 ON_CARD_PLAYED / ON_CARD_DISCARDED
        engine.actionManager.addAction(LambdaAction::make(
            player, [self](GameEngine& eng, Character*) {
                DeckSystem::moveToDiscardSilent(eng, self);
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_DECAY() {
    return std::make_shared<DecayCard>();
}
