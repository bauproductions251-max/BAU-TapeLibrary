juce_add_console_app(dsp_tests PRODUCT_NAME "dsp_tests")

file(GLOB BAU_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)

target_sources(dsp_tests PRIVATE main.cpp ${BAU_TEST_SOURCES})

target_include_directories(dsp_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(dsp_tests PRIVATE bau_core)

set_target_properties(dsp_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)
