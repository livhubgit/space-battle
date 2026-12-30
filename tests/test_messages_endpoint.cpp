#include <gtest/gtest.h>
#include <librdkafka/rdkafkacpp.h>
#include <gmock/gmock.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

#include <any>
#include <atomic>
#include <mutex>
#include <thread>

#include "Ioc/Ioc.h"
#include "scope/InitCommand.h"
#include "commands/Command.h"
#include "message_endpoint/Endpoint.h"
#include "message_endpoint/GameRegistry.h"
#include "message_endpoint/IncomingMessage.h"
#include "message_endpoint/InterpretCommand.h"
#include "threads/BlockingQueue.h"

using ::testing::Return;

using ::testing::_;
using ::testing::Throw;

namespace
{

    // Уникальный идентификатор на каждый запуск — по времени.
    // Используем для имени топика и group.id, чтобы прогоны не мешали друг другу.
    std::string uniqueId()
    {
        return std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
    }

} // namespace

// Тест связи с Kafka: отправляем сообщение и читаем его обратно.
//
// Здесь три сущности:
//   1) Producer  — "писатель" в Kafka (мы им отправляем).
//   2) Topic     — именованный поток сообщений ("папка", куда пишем).
//   3) Consumer  — "читатель" из Kafka.
// Подключаются все трое к брокеру по bootstrap.servers.
TEST(KafkaConnectionTest, ProduceAndConsumeRoundTrip)
{
    const char *env = std::getenv("KAFKA_BOOTSTRAP_SERVERS");
    if (!env)
        GTEST_SKIP() << "KAFKA_BOOTSTRAP_SERVERS не задана, тест с Kafka пропущен";
    const std::string brokers = env;

    //для запуска из терминала 
   //KAFKA_BOOTSTRAP_SERVERS=192.168.1.155:9092 ./space_battle_tests --gtest_filter=KafkaConnectionTest.* 

    // Уникальный топик на каждый запуск — чтобы не наткнуться на старые
    // сообщения от прошлых прогонов. Kafka создаст топик при первом produce().
    const std::string topic = "space-battle-connection-test-" + uniqueId();
    const std::string payload = "ping from gtest " + uniqueId();

    std::string errstr;

    // ---------- ШАГ 1: PRODUCER — отправляем сообщение ----------
    //
    // Conf — объект настроек клиента. CONF_GLOBAL значит "глобальные" настройки
    // (бывают ещё настройки на конкретный топик).
    std::unique_ptr<RdKafka::Conf> conf(RdKafka::Conf::create(RdKafka::Conf::CONF_GLOBAL));

    // Адрес брокера. Если неверный — все следующие операции упадут.
    ASSERT_EQ(RdKafka::Conf::CONF_OK, conf->set("bootstrap.servers", brokers, errstr))
        << "bootstrap.servers: " << errstr;

    // Если брокер недоступен дольше 10 секунд, produce() завершится ошибкой.
    // Без этого librdkafka будет ретраить бесконечно, и тест зависнет.
    ASSERT_EQ(RdKafka::Conf::CONF_OK, conf->set("message.timeout.ms", "10000", errstr))
        << errstr;

    // Создаём продюсера.
    std::unique_ptr<RdKafka::Producer> producer(RdKafka::Producer::create(conf.get(), errstr));
    ASSERT_NE(producer, nullptr) << "Producer::create: " << errstr;

    // produce() кладёт сообщение во внутреннюю очередь продюсера.
    // В librdkafka 2.x у перегрузки с именем топика 9 аргументов:
    // topic, partition, msgflags, payload, len,
    // key, key_len, timestamp, msg_opaque.
    //   RK_MSG_COPY  — librdkafka копирует payload к себе;
    //   PARTITION_UA — партицию выбирает сама librdkafka;
    //   key=nullptr, key_len=0 — без ключа;
    //   timestamp=0 — подставить текущее время;
    //   msg_opaque=nullptr — без пользовательского контекста.
    RdKafka::ErrorCode resp = producer->produce(
        topic,
        RdKafka::Topic::PARTITION_UA,
        RdKafka::Producer::RK_MSG_COPY,
        const_cast<char *>(payload.data()),
        payload.size(),
        /*key=*/nullptr,
        /*key_len=*/0,
        /*timestamp=*/0,
        /*msg_opaque=*/nullptr);
    ASSERT_EQ(RdKafka::ERR_NO_ERROR, resp)
        << "produce(): " << RdKafka::err2str(resp);

    // flush ждёт, пока все буферизованные сообщения уйдут брокеру (или таймаут).
    // Это и есть подтверждение реальной доставки.
    ASSERT_EQ(RdKafka::ERR_NO_ERROR, producer->flush(10000))
        << "flush timeout — сообщение не ушло на брокер";

    producer.reset();

    // ---------- ШАГ 2: CONSUMER — читаем сообщение обратно ----------

    conf.reset(RdKafka::Conf::create(RdKafka::Conf::CONF_GLOBAL));
    ASSERT_EQ(RdKafka::Conf::CONF_OK, conf->set("bootstrap.servers", brokers, errstr))
        << errstr;

    // group.id — имя группы потребителей. Kafka помнит, до какого места в топике
    // группа дочитала. Уникальное имя группы + earliest = "чистый лист":
    // читаем с самого начала топика (а топик только что создан, там одно наше).
    ASSERT_EQ(RdKafka::Conf::CONF_OK, conf->set("group.id", "gtest-conn-" + uniqueId(), errstr))
        << errstr;
    ASSERT_EQ(RdKafka::Conf::CONF_OK, conf->set("auto.offset.reset", "earliest", errstr))
        << errstr;

    // Создаём консьюмера и подписываем его на топик.
    std::unique_ptr<RdKafka::KafkaConsumer> consumer(RdKafka::KafkaConsumer::create(conf.get(), errstr));
    ASSERT_NE(consumer, nullptr) << "Consumer::create: " << errstr;

    std::vector<std::string> topics = {topic};
    ASSERT_EQ(RdKafka::ERR_NO_ERROR, consumer->subscribe(topics))
        << "subscribe failed";

    // consume() блокируется, пока не придёт сообщение или не истечёт таймаут.
    // После создания топика брокеру нужно полсекунды-секунда, чтобы выбрать
    // лидера партиции. Поэтому крутим цикл, пока не получим своё сообщение
    // или не выйдем за 30-секундный дедлайн.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    std::string got;
    bool found = false;
    while (std::chrono::steady_clock::now() < deadline)
    {
        std::unique_ptr<RdKafka::Message> msg(consumer->consume(5000));
        if (msg->err() == RdKafka::ERR_NO_ERROR)
        {
            got.assign(static_cast<const char *>(msg->payload()), msg->len());
            if (got == payload)
            {
                found = true;
                break;
            }
            // Не наше — идём дальше (теоретически может остаться от прошлых запусков).
        }
        else if (msg->err() == RdKafka::ERR__TIMED_OUT)
        {
            // Ждём дальше.
        }
        else
        {
            FAIL() << "consume(): " << msg->errstr();
        }
    }

    consumer->close();
    consumer.reset();

    ASSERT_TRUE(found)
        << "Сообщение не получено за 30 секунд. "
        << "Ожидали: \"" << payload << "\", последнее прочитанное: \""
        << got << "\"";
}

namespace
{
    using Args = std::vector<std::any>;

    void Register(const std::string &key, DependencyStratgey f)
    {
        Ioc::Resolve<CommandPtr>("IoC.Register", Args{key, f})->execute();
    }

    // Команда прибавляет число к счётчику: по счётчику видно, что операция выполнилась
    class AddCommand : public Command
    {
        std::atomic<int> &m_counter;
        int m_value;

    public:
        AddCommand(std::atomic<int> &counter, int value) : m_counter(counter), m_value(value) {}
        void execute() override { m_counter += m_value; }
    };

    // Замена настоящей проверки токена: пропускает всех.
    // Эти тесты проверяют маршрутизацию, а не авторизацию.
    class AllowAllVerifier : public ITokenVerifier
    {
    public:
        bool Verify(const std::string &, const std::string &) const override { return true; }
    };

    // Собрать сообщение в виде строки JSON
    std::string Msg(const std::string &game, const std::string &op, int value = 0)
    {
        nlohmann::json j = {{"game_id", game},
                            {"object_id", "548"},
                            {"operation_id", op},
                            {"args", {{"value", value}}}};
        return j.dump();
    }
}

// ===========================================================================
// Формат сообщения (IncomingMessage)
// ===========================================================================

// Хорошее сообщение разбирается. args принимаются любые, лишние поля игнорируются:
// поэтому новые правила игры и новые поля не ломают разбор.
TEST(MessageFormatTest, ValidMessageIsParsed)
{
    auto msg = ParseMessage(
        R"({"game_id":"1","object_id":"548","operation_id":"Move","token":"abc",
            "args":{"velocity":2,"path":[1,2,3],"nested":{"a":"b"}}})");

    ASSERT_TRUE(msg.has_value());
    EXPECT_EQ(msg->gameId, "1");
    EXPECT_EQ(msg->objectId, "548");
    EXPECT_EQ(msg->operationId, "Move");
    EXPECT_EQ(msg->args["velocity"], 2);      // args пришли как есть
    EXPECT_EQ(msg->args["nested"]["a"], "b"); // любая структура внутри
}

// Плохие сообщения отвергаются, а не роняют сервер
TEST(MessageFormatTest, BrokenMessagesAreRejected)
{
    EXPECT_FALSE(ParseMessage("это не json").has_value());
    EXPECT_FALSE(ParseMessage("[1,2,3]").has_value());                                             // не объект
    EXPECT_FALSE(ParseMessage(R"({"object_id":"2","operation_id":"Move"})").has_value());          // нет game_id
    EXPECT_FALSE(ParseMessage(R"({"game_id":1,"object_id":"2","operation_id":"M"})").has_value()); // не строка
    EXPECT_FALSE(ParseMessage(R"({"game_id":"1","object_id":"2","operation_id":"M","args":5})").has_value());
}

// ===========================================================================
// Endpoint, InterpretCommand (нужен IoC, поэтому фикстура)
// Имя фикстуры уникальное, чтобы не конфликтовать с IocTest из других файлов.
// ===========================================================================
class EndpointTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        InitCommand().execute();
        auto scope = Ioc::Resolve<std::shared_ptr<Scope>>("IoC.Scope.Create", Args{});
        Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Set", Args{scope})->execute();

        // Игровой объект - пустышка
        Register("GameObject", [](Args) -> std::any
                 { return std::any(std::shared_ptr<void>(std::make_shared<int>(0))); });
    }
    void TearDown() override
    {
        Ioc::Resolve<CommandPtr>("IoC.Scope.Current.Clear", Args{})->execute();
        std::lock_guard<std::mutex> l(InitCommand::registryMutex);
        InitCommand::scopeRegistry.clear();
    }

    GameRegistry games;
    AllowAllVerifier verifier;
    std::atomic<int> counter{0};
};

// Endpoint кладёт команду в очередь именно той игры, которой адресовано сообщение,
// а чужую игру, неизвестную игру и мусор не трогает.
TEST_F(EndpointTest, EndpointRoutesByGameIdAndRejectsBadInput)
{
    auto queue1 = std::make_shared<BlockingQueue>();
    auto queue2 = std::make_shared<BlockingQueue>();
    games.Add("1", queue1);
    games.Add("2", queue2);
    Endpoint endpoint(games, verifier);

    EXPECT_EQ(endpoint.handle(Msg("2", "Add")), HandleResult::Accepted);
    EXPECT_TRUE(queue1->empty());                                              // чужая игра ничего не получила
    ASSERT_FALSE(queue2->empty());                                             // нужная получила
    EXPECT_NE(dynamic_cast<InterpretCommand *>(queue2->pop().get()), nullptr); // именно InterpretCommand

    EXPECT_EQ(endpoint.handle(Msg("999", "Add")), HandleResult::UnknownGame);
    EXPECT_EQ(endpoint.handle("мусор"), HandleResult::BadMessage);
    EXPECT_TRUE(queue1->empty()); // ничего лишнего не появилось
}

// InterpretCommand строит команду по operation_id и args и передаёт её дальше.
// Очередь здесь не нужна: "куда дальше" подменяется простым списком.
TEST_F(EndpointTest, InterpretCommandBuildsOperationFromMessage)
{
    // Операция "Add": создаёт команду, которая прибавит value из args
    Register("Operations.Add", [this](Args args) -> std::any
             {
                 auto params = std::any_cast<nlohmann::json>(args[1]);
                 return std::any(CommandPtr(
                     std::make_shared<AddCommand>(counter, params["value"].get<int>()))); });

    std::vector<CommandPtr> produced; // сюда InterpretCommand отдаёт готовые команды
    auto msg = ParseMessage(Msg("1", "Add", 5));
    ASSERT_TRUE(msg.has_value());

    InterpretCommand interpret(*msg, [&produced](CommandPtr cmd)
                               { produced.push_back(cmd); });
    interpret.execute();

    ASSERT_EQ(produced.size(), 1u);
    EXPECT_EQ(counter, 0); // команда создана, но ещё не выполнена
    produced[0]->execute();
    EXPECT_EQ(counter, 5); // выполнена с параметром из args
}

// Из сообщения можно вызвать только зарегистрированные операции "Operations.*",
// а не любой ключ IoC (защита от подмены команды)
TEST_F(EndpointTest, OnlyRegisteredOperationsCanBeCalled)
{
    // Ключ есть в IoC, но это не операция (нет префикса "Operations.")
    Register("Secret", [this](Args) -> std::any
             { return std::any(CommandPtr(std::make_shared<AddCommand>(counter, 100))); });

    std::vector<CommandPtr> produced;
    auto sink = [&produced](CommandPtr cmd)
    { produced.push_back(cmd); };

    InterpretCommand secret(*ParseMessage(Msg("1", "Secret")), sink);
    EXPECT_ANY_THROW(secret.execute()); // Secret вызвать нельзя

    InterpretCommand unknown(*ParseMessage(Msg("1", "NoSuchOperation")), sink);
    EXPECT_ANY_THROW(unknown.execute()); // неизвестная операция

    EXPECT_TRUE(produced.empty()); // ни одна команда не создана
    EXPECT_EQ(counter, 0);
}

// Много потоков одновременно вызывают handle(): ни одно сообщение не должно пропасть
TEST_F(EndpointTest, ConcurrentHandleLosesNothing)
{
    auto queue = std::make_shared<BlockingQueue>();
    games.Add("1", queue);
    Endpoint endpoint(games, verifier);

    const int threadsCount = 4;
    const int perThread = 250;

    std::vector<std::thread> workers;
    for (int t = 0; t < threadsCount; ++t)
        workers.emplace_back([&]
                             {
            for (int i = 0; i < perThread; ++i)
                endpoint.handle(Msg("1", "Add")); });
    for (auto &w : workers)
        w.join();

    int count = 0;
    while (!queue->empty())
    {
        queue->pop();
        ++count;
    }
    EXPECT_EQ(count, threadsCount * perThread);
}