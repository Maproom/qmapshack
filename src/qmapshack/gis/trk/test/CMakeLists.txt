# Unit test of CTrackData (gis/trk). Enable with -DBUILD_TESTING=ON, run with ctest.

add_executable(test_CTrackData test_CTrackData.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CTrackData.cpp)
target_include_directories(test_CTrackData PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../.. ${CMAKE_CURRENT_SOURCE_DIR}/../../../../common)
target_link_libraries(test_CTrackData PRIVATE qms_options Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Xml Qt6::Test PROJ::proj)
add_test(NAME test_CTrackData COMMAND test_CTrackData)
