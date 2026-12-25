#include "setlist_history.h"

#include <utility>

SetlistHistory::SetlistHistory(SetlistManager &manager) : m_manager(manager)
{
    Reset();
}

void SetlistHistory::Reset()
{
    m_undo.clear();
    m_redo.clear();
    m_current = m_manager.TakeSnapshot();
}

void SetlistHistory::Commit(const std::string &label)
{
    m_undo.push_back({label, std::move(m_current)});
    if (m_undo.size() > kMaxSteps)
        m_undo.pop_front();
    m_redo.clear();
    m_current = m_manager.TakeSnapshot();
}

void SetlistHistory::Amend() { m_current = m_manager.TakeSnapshot(); }

void SetlistHistory::Revert() { m_manager.RestoreSnapshot(m_current); }

std::string SetlistHistory::Undo() { return Travel(m_undo, m_redo); }

std::string SetlistHistory::Redo() { return Travel(m_redo, m_undo); }

std::string SetlistHistory::Travel(std::deque<Step> &from, std::deque<Step> &to)
{
    if (from.empty())
        return "";
    Step step = std::move(from.back());
    from.pop_back();
    to.push_back({step.label, std::move(m_current)});
    m_manager.RestoreSnapshot(step.snapshot);
    m_current = m_manager.TakeSnapshot();
    return step.label;
}
