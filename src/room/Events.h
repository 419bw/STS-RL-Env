#pragma once

#include <memory>
#include "src/generated/EventData.gen.h"

class AbstractEvent;

std::shared_ptr<AbstractEvent> createEvent(EventId id);
