#include "src/potion/AbstractPotion.h"
#include "src/potion/potions/DiscoveryHelper.h"

class ColorlessPotion final : public AbstractPotion {
public:
    ColorlessPotion() : AbstractPotion(PotionId::COLORLESS_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        queueDiscoveryPotionSelection(engine, CardColor::COLORLESS, std::nullopt);
    }
};

std::shared_ptr<AbstractPotion> makePotion_COLORLESS_POTION() {
    return std::make_shared<ColorlessPotion>();
}
