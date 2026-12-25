#pragma once

#include <librdkafka/rdkafkacpp.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>



#include "message_endpoint/Endpoint.h"

// Читает сообщения из топика Kafka и передаёт каждое в Endpoint.
// Это единственное место, которое знает про Kafka.
class KafkaConsumerAdapter
{
public:
    KafkaConsumerAdapter(std::string brokers, std::string topic,
                         std::string groupId, Endpoint &endpoint);
    ~KafkaConsumerAdapter();

    // Подключиться к брокеру и запустить поток чтения.
    // При ошибке подключения бросает std::runtime_error.
    void Start();

    // Остановить чтение и отключиться
    void Stop();

private:
    void Run(); // цикл чтения (выполняется в отдельном потоке)

    std::string m_brokers;
    std::string m_topic;
    std::string m_groupId;
    Endpoint &m_endpoint;

    std::unique_ptr<RdKafka::KafkaConsumer> m_consumer;
    std::atomic<bool> m_stop{false};
    std::thread m_thread; 
};