#include "BlockingQueue.h"

void BlockingQueue::push(CommandPtr cmd)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.push(cmd);
    }
    m_cv.notify_one(); // разбудить поток, который спит в pop()
}

CommandPtr BlockingQueue::pop()
{
    std::unique_lock<std::mutex> lock(m_mutex);

    // Пока команд нет, спим. wait сам отпускает замок на время сна
    // и берёт его обратно, когда нас разбудили.
    while (m_queue.empty())
        m_cv.wait(lock);

    CommandPtr cmd = m_queue.front();
    m_queue.pop();
    return cmd;
}

bool BlockingQueue::empty() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_queue.empty();
}