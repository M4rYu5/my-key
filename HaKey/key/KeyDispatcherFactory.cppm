module;

#include <memory>

export module KeyDispatcherFactory;

import KeyDispatcher;
import Layers;

namespace HaKey
{
    export KeyDispatcher MakeDefaultDispatcher()
    {
        return KeyDispatcher(
            std::make_unique<Layers::HomeRowNavigation>(),
            std::make_unique<Layers::_60KeyRemap>(),
            std::make_unique<Layers::StringReplaceLayer>());
    }
}
