#pragma once

#include <memory>
#include "src/character/Character.h"

std::shared_ptr<Monster> createMonster(MonsterId id, int ascensionLevel = 0);
