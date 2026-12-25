#pragma once

#include <cstddef>
#include <deque>
#include <string>

#include "setlist_gen.h"

/**
 * @brief Undo and redo for everything saved with the setlists.
 *
 * Make a change through SetlistManager, then call Commit(). Which song is open
 * is not part of the history; it follows its song through undo and redo.
 */
class SetlistHistory
{
public:
    static constexpr size_t kMaxSteps = 50;

    explicit SetlistHistory(SetlistManager &manager);

    /** Forget all steps, e.g. after loading a file. */
    void Reset();
    /** Record a finished edit as one step. */
    void Commit(const std::string &label);
    /** Accept a change that should not be a step of its own. */
    void Amend();
    /** Drop changes made since the last step. */
    void Revert();

    bool CanUndo() const { return !m_undo.empty(); }
    bool CanRedo() const { return !m_redo.empty(); }
    /** Label of the step undone or redone, or "" if there was none. */
    std::string Undo();
    std::string Redo();

private:
    struct Step
    {
        std::string label;
        SetlistSnapshot snapshot;
    };
    std::string Travel(std::deque<Step> &from, std::deque<Step> &to);

    SetlistManager &m_manager;
    SetlistSnapshot m_current;
    std::deque<Step> m_undo;
    std::deque<Step> m_redo;
};
