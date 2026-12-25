#pragma once

/**
 * @brief Decides how long to wait for input before drawing the next frame.
 *
 * Shortly after something happened frames follow each other without waiting.
 * Otherwise a few per second are enough for timers, such as autosave.
 */
class FramePacer
{
public:
    void NoteActivity(double now) { m_activeUntil = now + kActiveSeconds; }

    /** Longest time to wait for input, in seconds. */
    double WaitTime(double now, bool minimized) const
    {
        return minimized || now >= m_activeUntil ? kIdleWaitSeconds : 0.0;
    }

private:
    static constexpr double kActiveSeconds = 0.5;
    static constexpr double kIdleWaitSeconds = 0.1;

    double m_activeUntil = 0.0;
};
