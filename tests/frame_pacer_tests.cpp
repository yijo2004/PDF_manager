#include "test_support.h"

#include "frame_pacer.h"

TEST(frames_slow_down_when_nothing_happens)
{
    FramePacer pacer;
    pacer.NoteActivity(10.0);
    CHECK_EQ(pacer.WaitTime(10.1, false), 0.0);
    CHECK(pacer.WaitTime(12.0, false) > 0.0);
    pacer.NoteActivity(12.0);
    CHECK_EQ(pacer.WaitTime(12.1, false), 0.0);
}

TEST(a_minimized_window_never_runs_at_full_speed)
{
    FramePacer pacer;
    pacer.NoteActivity(10.0);
    CHECK(pacer.WaitTime(10.1, true) > 0.0);
}
