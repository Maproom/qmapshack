# Unit tests of the plot classes (plot). Enable with -DBUILD_TESTING=ON, run with ctest.

add_executable(test_CPlotAxis test_CPlotAxis.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotAxis.cpp)
target_include_directories(test_CPlotAxis PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
target_link_libraries(test_CPlotAxis PRIVATE qms_options Qt6::Core Qt6::Test)
add_test(NAME test_CPlotAxis COMMAND test_CPlotAxis)

add_executable(test_CPlotData test_CPlotData.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotData.cpp)
target_include_directories(test_CPlotData PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
target_link_libraries(test_CPlotData PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME test_CPlotData COMMAND test_CPlotData)

add_executable(test_CPlotRenderer test_CPlotRenderer.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotRenderer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotStyle.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotData.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotAxis.cpp)
target_include_directories(test_CPlotRenderer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../.. ${CMAKE_CURRENT_SOURCE_DIR}/../../../common)
target_link_libraries(test_CPlotRenderer PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME test_CPlotRenderer COMMAND test_CPlotRenderer)
set_tests_properties(test_CPlotRenderer PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

add_executable(test_CPlotWidget test_CPlotWidget.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotWidget.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotRenderer.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotStyle.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotData.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotAxis.cpp)
target_include_directories(test_CPlotWidget PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../.. ${CMAKE_CURRENT_SOURCE_DIR}/../../../common)
target_link_libraries(test_CPlotWidget PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
add_test(NAME test_CPlotWidget COMMAND test_CPlotWidget)
set_tests_properties(test_CPlotWidget PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

add_executable(test_CPlotSetup test_CPlotSetup.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CPlotSetup.cpp)
target_include_directories(test_CPlotSetup PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
target_link_libraries(test_CPlotSetup PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME test_CPlotSetup COMMAND test_CPlotSetup)
