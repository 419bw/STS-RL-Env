#include "src/potion/AbstractPotion.h"
#include <random>
#include "src/action/DeckActions.h"
#include "src/action/LambdaAction.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"

class SneckoOilPotion final : public AbstractPotion {
public:
    SneckoOilPotion() : AbstractPotion(PotionId::SNECKO_OIL) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(kSneckoOilParams.draw));
        engine.actionManager.addAction(LambdaAction::make(
            engine.combatState->player, [](GameEngine& eng, Character*) {
                auto& combat = *eng.combatState;
                std::uniform_int_distribution<int> dist(0, 3);
                for (auto& card : combat.hand) {
                    if (card && card->cost >= 0) {
                        int newCost = dist(combat.combatRng.cardRandomRng);
                        if (card->cost != newCost) {
                            card->cost = newCost;
                            card->costForTurn = newCost;
                        }
                    }
                }
            }));
    }
};

std::shared_ptr<AbstractPotion> makePotion_SNECKO_OIL() {
    return std::make_shared<SneckoOilPotion>();
}
