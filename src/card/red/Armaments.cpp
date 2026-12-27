#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class ArmamentsCard final : public CloneableCard<ArmamentsCard> {
public:
    ArmamentsCard() : CloneableCard(CardId::ARMAMENTS) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            combat.player, stats().block));
        if (upgraded) {
            for (const auto& c : combat.hand) {
                if (!c->upgraded && c->type != CardType::STATUS && c->type != CardType::CURSE) {
                    engine.actionManager.addAction(std::make_unique<UpgradeCardAction>(c));
                }
            }
        } else {
            engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
                PileType::HAND, SelectionPurpose::UPGRADE_IN_HAND, 1, 1));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_ARMAMENTS() {
    return std::make_shared<ArmamentsCard>();
}
