add_executable(setlist_tests
    test_main.cpp
    setlist_persistence_tests.cpp
    setlist_editing_tests.cpp
    setlist_playback_tests.cpp
)
target_link_libraries(setlist_tests PRIVATE pdf_core)
add_test(NAME setlist_tests COMMAND setlist_tests)
