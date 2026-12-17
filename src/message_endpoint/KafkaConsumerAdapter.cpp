#include "message_endpoint/KafkaConsumerAdapter.h"

#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
    // Выставить одну настройку клиента Kafka.
    void SetOrThrow(RdKafka::Conf &conf, const std::string &key, const std::string &value)
    {
        std::string err;
        if (conf.set(key, value, err) != RdKafka::Conf::CONF_OK)
            throw std::runtime_error("Kafka config " + key + ": " + err);
    }
}

KafkaConsumerAdapter::KafkaConsumerAdapter(std::string brokers, std::string topic,
                                           std::string groupId, Endpoint &endpoint)
    : m_brokers(std::move(brokers)),
      m_topic(std::move(topic)),
      m_groupId(std::move(groupId)),
      m_endpoint(endpoint) {}

KafkaConsumerAdapter::~KafkaConsumerAdapter()
{
    Stop();
}


// Start(): подключиться к Kafka и запустить поток чтения
void KafkaConsumerAdapter::Start()
{
    // 1. Настройки клиента (глобальные = для всего клиента, а не для одного топика)
    std::unique_ptr<RdKafka::Conf> conf(RdKafka::Conf::create(RdKafka::Conf::CONF_GLOBAL));

    // Адрес брокера, с которого начинается подключение
    SetOrThrow(*conf, "bootstrap.servers", m_brokers);

    // Группа потребителей. Kafka запоминает для группы, до какого места в топике
    // она дочитала. Сервер перезапустили, и чтение продолжится с этого места.
    SetOrThrow(*conf, "group.id", m_groupId);

    // Если у группы ещё нет сохранённого места (первый запуск), начать с начала топика
    SetOrThrow(*conf, "auto.offset.reset", "earliest");

    // 2. Создаём потребителя. Если не получилось (например, неверные настройки),
    //    create() вернёт nullptr, а текст ошибки будет в err.
    std::string err;
    m_consumer.reset(RdKafka::KafkaConsumer::create(conf.get(), err));
    if (!m_consumer)
        throw std::runtime_error("Kafka consumer: " + err);

    // 3. Подписываемся на топик (можно на несколько сразу, поэтому вектор)
    std::vector<std::string> topics{m_topic};
    if (m_consumer->subscribe(topics) != RdKafka::ERR_NO_ERROR)
        throw std::runtime_error("Kafka subscribe failed");

    // 4. Запускаем отдельный поток, который будет читать сообщения.
    //    Без отдельного потока Start() не вернул бы управление: цикл чтения бесконечный.
    m_stop = false;
    m_thread = std::thread([this]
                           { Run(); });
}


// Run(): цикл чтения (выполняется в потоке, созданном в Start)
void KafkaConsumerAdapter::Run()
{
    while (!m_stop)
    {
        // consume() ждёт сообщение не дольше 100 мс.
        // Короткий таймаут позволяет каждые 100 мс проверять флаг остановки.
        std::unique_ptr<RdKafka::Message> msg(m_consumer->consume(100));

        if (msg->err() == RdKafka::ERR_NO_ERROR)
        {
            // Пришло настоящее сообщение: достаём тело как строку
            std::string payload(static_cast<const char *>(msg->payload()), msg->len());

            // Вся работа с сообщением в Endpoint. Адаптер про игры ничего не знает.
            HandleResult result = m_endpoint.handle(payload);

            // Принято -> ничего не пишем. Иначе печатаем причину отказа.
            if (result == HandleResult::BadMessage)
                std::cerr << "[kafka] bad message: " << payload << "\n";
            else if (result == HandleResult::UnknownGame)
                std::cerr << "[kafka] unknown game: " << payload << "\n";
        }
        else if (msg->err() != RdKafka::ERR__TIMED_OUT)
        {
            // ERR__TIMED_OUT значит "за 100 мс ничего не пришло", это нормально,
            // идём на следующий круг. Любая другая ошибка просто печатается.
            std::cerr << "[kafka] " << msg->errstr() << "\n";
        }
    }
}

// ---------------------------------------------------------------------------
// Stop(): остановить чтение и отключиться
// ---------------------------------------------------------------------------
void KafkaConsumerAdapter::Stop()
{
    // Просим поток выйти из цикла (он заметит флаг не позднее чем через 100 мс)
    m_stop = true;

    // Ждём, пока поток закончит. Без join объект мог бы уничтожиться раньше потока.
    if (m_thread.joinable())
        m_thread.join();

    // Корректно отключаемся от Kafka: сохраняем прочитанное место и выходим из группы
    if (m_consumer)
    {
        m_consumer->close();
        m_consumer.reset();
    }
}