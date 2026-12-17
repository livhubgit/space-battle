#include <gtest/gtest.h>

#include <any>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <vector>

#include "Ioc/Ioc.h"
#include "scope/InitCommand.h"
#include "commands/Command.h"
#include "Vector.h"
#include "Angle.h"

#include "Movable.h"
#include "Rotable.h"
#include "adapters/MovableAdapter.h"
#include "adapters/RotableAdapter.h"
#include "adapters/FuelConsumableAdapter.h"
#include "adapters/RegisterAdapters.h"

#include "adapters/FinishableAdapter.h"

namespace
{
    using Args = std::vector<std::any>;

    class LambdaCommand : public Command
    {
        std::function<void()> f_;

    public:
        explicit LambdaCommand(std::function<void()> f) : f_(std::move(f)) {}
        void execute() override { f_(); }
    };

    // Регистрация зависимости через Resolve (ключ "IoC.Register")
    void Register(const std::string &key, DependencyStratgey f)
    {
        Ioc::Resolve<CommandPtr>("IoC.Register", Args{key, f})->execute();
    }

    // Обёртка: сеттер = стратегия, возвращающая команду.
    // args[0] — объект, args[1] — новое значение (так их передаёт адаптер).
    CommandPtr MakeCommand(std::function<void()> f)
    {
        return std::make_shared<LambdaCommand>(std::move(f));
    }

    void SetCurrent(std::shared_ptr<Scope> s)
    {
        Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Set", Args{s})->execute();
    }

    void ClearCurrent()
    {
        Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Clear", Args{})->execute();
    }

    std::shared_ptr<Scope> NewScope()
    {
        return Ioc::Resolve<std::shared_ptr<Scope>>("IoC.Scope.Create", Args{});
    }

    // Игровые объекты для тестов
    struct MovableObject
    {
        Vector position{0, 0};
        Vector velocity{1, 1};
    };

    struct RotableObject
    {
        Angle angle{0};
        Angle angularVelocity{45};
    };

    // Регистрирует в IoC всё, что нужно MovableAdapter
    void RegisterMovable(const std::shared_ptr<MovableObject> &ship)
    {
        Register("Movable.position.get", [ship](Args args) -> std::any
                 {
                     // адаптер первым аргументом передаёт именно наш объект
                     EXPECT_EQ(std::any_cast<std::shared_ptr<void>>(args[0]), ship);
                     return std::any(ship->position); });
        Register("Movable.velocity.get", [ship](Args) -> std::any
                 { return std::any(ship->velocity); });
        Register("Movable.position.set", [ship](Args args) -> std::any
                 {
                     Vector v = std::any_cast<Vector>(args[1]);
                     return std::any(MakeCommand([ship, v]
                                                 { ship->position = v; })); });
    }

    void RegisterRotable(const std::shared_ptr<RotableObject> &ship)
    {
        Register("Rotable.angle.get", [ship](Args) -> std::any
                 { return std::any(ship->angle); });
        Register("Rotable.angularVelocity.get", [ship](Args) -> std::any
                 { return std::any(ship->angularVelocity); });
        Register("Rotable.angle.set", [ship](Args args) -> std::any
                 {
                     Angle a = std::any_cast<Angle>(args[1]);
                     return std::any(MakeCommand([ship, a]
                                                 { ship->angle = a; })); });
    }
}

// У каждого теста свой скоуп: корень не засоряется, состояние не течёт между тестами
class AdapterBridgeTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        InitCommand().execute();
        SetCurrent(NewScope());
    }
    void TearDown() override
    {
        ClearCurrent();
        std::lock_guard<std::mutex> l(InitCommand::registryMutex);
        InitCommand::scopeRegistry.clear();
    }
};

// ---------- Адаптеры напрямую ----------

TEST_F(AdapterBridgeTest, MovableAdapterDelegatesToIoc)
{
    auto ship = std::make_shared<MovableObject>();
    RegisterMovable(ship);

    MovableAdapter adapter(ship);

    EXPECT_EQ(adapter.getPosition().x, 0);
    EXPECT_EQ(adapter.getVelocity().x, 1);

    adapter.setPosition({10, 20});

    EXPECT_EQ(ship->position.x, 10);
    EXPECT_EQ(ship->position.y, 20);
    EXPECT_EQ(adapter.getPosition().x, 10);
}

TEST_F(AdapterBridgeTest, RotableAdapterDelegatesToIoc)
{
    auto ship = std::make_shared<RotableObject>();
    RegisterRotable(ship);

    RotableAdapter adapter(ship);

    EXPECT_EQ(adapter.getAngle().getDegrees(), 0);
    EXPECT_EQ(adapter.getAngularVelocity().getDegrees(), 45);

    adapter.setAngle(Angle{90});

    EXPECT_EQ(ship->angle.getDegrees(), 90);
}

// ---------- Стратегия "Adapter" ----------

TEST_F(AdapterBridgeTest, AdapterStrategyCreatesMovableAdapter)
{
    auto ship = std::make_shared<MovableObject>();
    RegisterMovable(ship);
    RegisterAdapters();

    auto movable = Ioc::Resolve<std::shared_ptr<Movable>>(
        "Adapter", Args{std::type_index(typeid(Movable)), std::shared_ptr<void>(ship)});

    EXPECT_EQ(movable->getPosition().x, 0);
    movable->setPosition({10, 20});
    EXPECT_EQ(ship->position.x, 10);
}

TEST_F(AdapterBridgeTest, AdapterStrategyCreatesRotableAdapter)
{
    auto ship = std::make_shared<RotableObject>();
    RegisterRotable(ship);
    RegisterAdapters();

    auto rotable = Ioc::Resolve<std::shared_ptr<Rotable>>(
        "Adapter", Args{std::type_index(typeid(Rotable)), std::shared_ptr<void>(ship)});

    rotable->setAngle(Angle{90});
    EXPECT_EQ(ship->angle.getDegrees(), 90);
}

TEST_F(AdapterBridgeTest, AdapterStrategyThrowsOnUnknownType)
{
    RegisterAdapters();

    EXPECT_THROW(
        Ioc::Resolve<std::shared_ptr<Movable>>(
            "Adapter", Args{std::type_index(typeid(int)), std::shared_ptr<void>()}),
        std::invalid_argument);
}

TEST_F(AdapterBridgeTest, VoidMethodWithoutArgsBecomesCommand)
{
    bool finished = false;
    Register("Finishable.finish", [&finished](Args) -> std::any
             { return std::any(MakeCommand([&finished]
                                           { finished = true; })); });

    FinishableAdapter adapter(std::make_shared<int>(0));
    adapter.finish();

    EXPECT_TRUE(finished);
}