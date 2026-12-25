add_executable(setlist_tests
    test_main.cpp
    setlist_persistence_tests.cpp
    setlist_editing_tests.cpp
    setlist_playback_tests.cpp
    setlist_history_tests.cpp
    song_search_tests.cpp
    page_spread_tests.cpp
    frame_pacer_tests.cpp
    path_tests.cpp
)
target_link_libraries(setlist_tests PRIVATE pdf_core)
add_test(NAME setlist_tests COMMAND setlist_tests)

# PdfViewer is compiled against a fake PDFium and OpenGL.
add_executable(pdf_viewer_tests
    test_main.cpp
    pdf_viewer_tests.cpp
    ../src/pdf_viewer.cpp
)
target_include_directories(pdf_viewer_tests BEFORE PRIVATE
    fakes ${CMAKE_SOURCE_DIR}/vendor/pdfium/include)
# Without this the PDFium headers expect a DLL on Windows.
target_compile_definitions(pdf_viewer_tests PRIVATE FPDF_IMPLEMENTATION)
target_link_libraries(pdf_viewer_tests PRIVATE pdf_core)
add_test(NAME pdf_viewer_tests COMMAND pdf_viewer_tests)
