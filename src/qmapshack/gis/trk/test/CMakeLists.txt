# Unit test of CTrackData (gis/trk). Enable with -DBUILD_TESTING=ON, run with ctest.

add_executable(test_CTrackData test_CTrackData.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CTrackData.cpp)
target_include_directories(test_CTrackData PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../.. ${CMAKE_CURRENT_SOURCE_DIR}/../../../../common)
target_link_libraries(test_CTrackData PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Xml Qt6::Test PROJ::proj)
add_test(NAME test_CTrackData COMMAND test_CTrackData)

add_executable(test_CTrkReadout test_CTrkReadout.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CTrkReadout.cpp)
target_include_directories(test_CTrkReadout PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
target_link_libraries(test_CTrkReadout PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
add_test(NAME test_CTrkReadout COMMAND test_CTrkReadout)
set_tests_properties(test_CTrkReadout PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

add_executable(test_CTrkScenario test_CTrkScenario.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CTrkScenario.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../plot/CPlotSetup.cpp)
target_include_directories(test_CTrkScenario PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
target_link_libraries(test_CTrkScenario PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME test_CTrkScenario COMMAND test_CTrkScenario)

add_executable(test_CTrkScenarioStore test_CTrkScenarioStore.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CTrkScenarioStore.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../CTrkScenario.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../../../plot/CPlotSetup.cpp)
qt_add_resources(test_CTrkScenarioStore "scenarios" PREFIX "/" BASE ${CMAKE_CURRENT_SOURCE_DIR}/../../..
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/../../../scenarios/standard.json)
target_include_directories(test_CTrkScenarioStore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
target_link_libraries(test_CTrkScenarioStore PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME test_CTrkScenarioStore COMMAND test_CTrkScenarioStore)
