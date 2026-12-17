#include "adapters/RegisterAdapters.h"

#include <any>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Ioc/Ioc.h"
#include "scope/InitCommand.h"
#include "commands/Command.h"

#include "Movable.h"
#include "Rotable.h"
#include "FuelConsumable.h"
#include "VelocityChangeable.h"

#include "adapters/MovableAdapter.h"
#include "adapters/RotableAdapter.h"
#include "adapters/FuelConsumableAdapter.h"
#include "adapters/VelocityChangeableAdapter.h"
#include "Finishable.h"
#include "adapters/FinishableAdapter.h"

namespace
{
    using Args = std::vector<std::any>;
    using Factory = std::function<std::any(std::shared_ptr<void>)>;

    // Одна запись таблицы: интерфейс -> как создать его адаптер
    template <typename Interface, typename Adapter>
    std::pair<const std::type_index, Factory> entry()
    {
        return {std::type_index(typeid(Interface)),
                [](std::shared_ptr<void> obj) -> std::any
                {
                    return std::shared_ptr<Interface>(
                        std::make_shared<Adapter>(std::move(obj)));
                }};
    }

// ---- Таблица интерфейс -> адаптер.
// При новом интерфейсе: дописать include выше и одну строку entry<> здесь.
// Сам адаптер генерируется скриптом (список ADAPTER_INTERFACES в CMake).
    const std::unordered_map<std::type_index, Factory> &factories()
    {
        static const std::unordered_map<std::type_index, Factory> table = {
            entry<Movable, MovableAdapter>(),
            entry<Rotable, RotableAdapter>(),
            entry<FuelConsumable, FuelConsumableAdapter>(),
            entry<VelocityChangeable, VelocityChangeableAdapter>(),
            entry<Finishable, FinishableAdapter>(),
        };
        return table;
    }
}

void RegisterAdapters()
{
    Ioc::Resolve<CommandPtr>("IoC.Register", Args{
        std::string("Adapter"),
        DependencyStratgey([](Args args) -> std::any
        {
            auto type = std::any_cast<std::type_index>(args[0]);
            auto obj = std::any_cast<std::shared_ptr<void>>(args[1]);

            auto it = factories().find(type);
            if (it == factories().end())
                throw std::invalid_argument("Unknown adapter type");
            return it->second(std::move(obj));
        })
    })->execute();
}