#include "src/potion/AbstractPotion.h"
#include "src/generated/CharacterData.gen.h"
#include "src/potion/potions/DiscoveryHelper.h"

class AttackPotion final : public AbstractPotion {
public:
    AttackPotion() : AbstractPotion(PotionId::ATTACK_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        CardColor color = getCharacterDef(engine.runState->characterId).color;
        queueDiscoveryPotionSelection(engine, color, CardType::ATTACK);
    }
};

std::shared_ptr<AbstractPotion> makePotion_ATTACK_POTION() {
    return std::make_shared<AttackPotion>();
}
