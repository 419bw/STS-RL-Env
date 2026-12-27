#pragma once

#include <memory>
#include "src/potion/AbstractPotion.h"

std::shared_ptr<AbstractPotion> createPotion(PotionId id);
