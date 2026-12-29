#include "src/card/AbstractCard.h"
#include "src/action/LambdaAction.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"
#include "src/system/DeckSystem.h"

class ShameCard final : public CloneableCard<ShameCard> {
public:
    ShameCard() : CloneableCard(CardId::SHAME) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}

    void onEndOfTurnInHand(GameEngine& engine, const std::shared_ptr<AbstractCard>& self) override {
        auto player = engine.combatState->player;
        // 回合末以 nullptr 为来源施加，让 ApplyPowerAction 在 !isPlayerTurn 下激活 justApplied，避免本轮结束即掉光
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            nullptr, player, createPower(PowerId::FRAIL, stats().magic)));
        // 对齐原版 dontTriggerOnUseCard 自动结算：不发 ON_CARD_PLAYED / ON_CARD_DISCARDED
        engine.actionManager.addAction(LambdaAction::make(
            player, [self](GameEngine& eng, Character*) {
                DeckSystem::moveToDiscardSilent(eng, self);
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_SHAME() {
    return std::make_shared<ShameCard>();
}
