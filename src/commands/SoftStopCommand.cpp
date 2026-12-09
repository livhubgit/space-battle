#include "SoftStopCommand.h"

SoftStopCommand::SoftStopCommand(ServerThread &st, std::shared_ptr<BlockingQueue> q) : m_st(st), m_q(q) {}

void SoftStopCommand::execute()
{
    auto old = m_st.GetBehaviour();
    ServerThread *st = &m_st;
    auto q = m_q;

    m_st.ChangeBehaviour([old, st, q]()
                         {
    if (!q->empty())
        old();
    else
        st->Stop(); });
}