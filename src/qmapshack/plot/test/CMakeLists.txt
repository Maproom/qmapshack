# Unit tests of the plot classes (plot). Enable with -DBUILD_TESTING=ON, run with ctest.

add_executable(test_CPlotAxis test_CPlotAxis.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotAxis.cpp)
target_include_directories(test_CPlotAxis PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
target_link_libraries(test_CPlotAxis PRIVATE qms_options Qt6::Core Qt6::Test)
add_test(NAME test_CPlotAxis COMMAND test_CPlotAxis)
