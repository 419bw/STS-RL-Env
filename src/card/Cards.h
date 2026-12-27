#pragma once

#include <memory>
#include "src/card/AbstractCard.h"

std::shared_ptr<AbstractCard> createCard(CardId id);
