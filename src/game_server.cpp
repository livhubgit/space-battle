// game_server: игровой сервер. Отдельная программа (свой .exe), которая запускается
// и работает, пока её не остановят по Ctrl+C.
//
// Что делает: принимает приказы агентов из Kafka и выполняет их в играх.
//
// Запуск:   game_server
// Брокер:   переменная окружения KAFKA_BOOTSTRAP_SERVERS (по умолчанию localhost:9092)
// Секрет:   переменная окружения JWT_SECRET (обязательна, та же, что у auth_service)
// Остановка: Ctrl+C
//
// Здесь нет логики, только СБОРКА готовых деталей в рабочий сервер.

#include <any>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "Ioc/Ioc.h"
#include "auth/JwtService.h"
#include "scope/InitCommand.h"
#include "commands/Command.h"
#include "commands/HardStopCommand.h"
#include "commands/StartCommand.h"
#include "message_endpoint/Endpoint.h"
#include "message_endpoint/GameRegistry.h"
#include "message_endpoint/KafkaConsumerAdapter.h"
#include "threads/BlockingQueue.h"
#include "threads/ServerThread.h"

namespace
{
    using Args = std::vector<std::any>;

    // Флаг ctrl+c - остановка по нему
    std::atomic<bool> g_stop{false};
    void OnSignal(int) { g_stop = true; }

    // команда тест - печатает в консоль
    class PrintCommand : public Command
    {
        std::string m_text;

    public:
        explicit PrintCommand(std::string text) : m_text(std::move(text)) {}
        void execute() override { std::cout << "[game] " << m_text << std::endl; }
    };

    void Register(const std::string &key, DependencyStratgey f)
    {
        Ioc::Resolve<CommandPtr>("IoC.Register", Args{key, f})->execute();
    }
}

int main()
{
    // Ctrl+C не убивает программу сразу, а ставит флаг g_stop
    std::signal(SIGINT, OnSignal);

    const char *env = std::getenv("KAFKA_BOOTSTRAP_SERVERS");
    const std::string brokers = env ? env : "localhost:9092";
    // запуск из UCRT64
    // cd ......./space-battle/build
    // KAFKA_BOOTSTRAP_SERVERS=192.168.1.155:9092 ./game_server.exe

    const char *secret = std::getenv("JWT_SECRET");
    if (!secret || !*secret)
    {
        std::cerr << "Set the JWT_SECRET environment variable\n";
        return 1;
    }

    // настройка Ioc
    InitCommand().execute();
    auto scope = Ioc::Resolve<std::shared_ptr<Scope>>("IoC.Scope.Create", Args{});
    Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Set", Args{scope})->execute();

    // Создаёт команду, которая печатает имя игры и args   из сообщения от кафки.
    Register("Operations.Print", [](Args args) -> std::any
             {
             auto game = std::static_pointer_cast<std::string>(std::any_cast<std::shared_ptr<void>>(args[0]));
             auto params = std::any_cast<nlohmann::json>(args[1]);
             return std::any(CommandPtr(std::make_shared<PrintCommand>("game " + *game + ": " + params.dump()))); });

    GameRegistry games;                                 // таблица "id игры -> очередь"
    std::vector<std::shared_ptr<BlockingQueue>> queues; // очереди (нужны для остановки)
    std::vector<std::shared_ptr<ServerThread>> threads; // потоки игр

    for (const std::string id : {"1", "2"}) // две игры для демонстрации
    {
        auto queue = std::make_shared<BlockingQueue>();
        auto thread = std::make_shared<ServerThread>(queue);

        // scoupe у каждой игры свой (можно было и один общий для теста)
        auto gameScope = Ioc::Resolve<std::shared_ptr<Scope>>("IoC.Scope.Create", Args{scope});

        // регистрируем то, что есть только у этой игры. "IoC.Register" пишет в ТЕКУЩУЮ
        // область потока, поэтому сначала делаем текущей область игры, потом возвращаем общую.
        Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Set", Args{gameScope})->execute();
        Register("GameObject", [id](Args) -> std::any
                 { return std::any(std::shared_ptr<void>(std::make_shared<std::string>(id))); });
        Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Set", Args{scope})->execute();

        // Поток игры включает именно свою область
        thread->SetBefore([gameScope]
                          { Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Set", Args{gameScope})->execute(); });

        games.Add(id, queue);            // Endpoint найдёт очередь по id игры
        StartCommand(*thread).execute(); // запускаем поток игры
        queues.push_back(queue);
        threads.push_back(thread);
    }

    // Endpoint разбирает сообщения и раскладывает по играм.
    // KafkaConsumerAdapter читает топик и передаёт каждое сообщение в Endpoint.
    JwtService jwt(secret); // проверяет токены из входящих сообщений
    Endpoint endpoint(games, jwt);
    KafkaConsumerAdapter kafka(brokers, "game.commands", "space-battle-server", endpoint);
    kafka.Start(); // с этого момента сообщения идут в игры
    std::cout << "Server started, Kafka: " << brokers << ", topic: game.commands\n";

    // поток просто ждёт Ctrl+C, работа в потоках Kafka и потоках игр.
    while (!g_stop)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

    std::cout << "Stopping...\n";
    kafka.Stop(); // сначала перестаём принимать новые сообщения

    for (size_t i = 0; i < threads.size(); ++i)
    {
        // Остановку отправляем командой в очередь игры
        queues[i]->push(std::make_shared<HardStopCommand>(*threads[i]));
        threads[i]->Join(); // ждём, пока поток игры завершится
    }
    return 0;
}