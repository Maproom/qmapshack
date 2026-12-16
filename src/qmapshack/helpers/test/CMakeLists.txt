# Unit tests of CLimitShared, CLimit and CLimitSet (helpers). Enable with -DBUILD_TESTING=ON, run with ctest.

add_executable(test_CLimitShared test_CLimitShared.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CLimitShared.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../ILimitStore.h)
target_include_directories(test_CLimitShared PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
target_link_libraries(test_CLimitShared PRIVATE qms_options Qt6::Core Qt6::Test)
add_test(NAME test_CLimitShared COMMAND test_CLimitShared)

add_executable(test_CLimit test_CLimit.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CLimit.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CLimitShared.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../ILimitStore.h)
target_include_directories(test_CLimit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
target_link_libraries(test_CLimit PRIVATE qms_options Qt6::Core Qt6::Test)
add_test(NAME test_CLimit COMMAND test_CLimit)

add_executable(test_CLimitSet test_CLimitSet.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CLimitSet.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CLimit.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../CLimitShared.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../ILimitStore.h)
target_include_directories(test_CLimitSet PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
target_link_libraries(test_CLimitSet PRIVATE qms_options Qt6::Core Qt6::Test)
add_test(NAME test_CLimitSet COMMAND test_CLimitSet)
