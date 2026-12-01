set(APPLICATION_NAME qmt_map2jnx)

# without Qt: GDAL, PROJ and libjpeg only
set(SRCS main.cpp argv.cpp)
set(HDRS argv.h)

add_executable(${APPLICATION_NAME} ${SRCS} ${HDRS})

target_include_directories(${APPLICATION_NAME} SYSTEM PRIVATE
    ${PROJECT_BINARY_DIR}
)

target_compile_definitions(${APPLICATION_NAME} PRIVATE
    VER_MAJOR=${PROJECT_VERSION_MAJOR}
    VER_MINOR=${PROJECT_VERSION_MINOR}
    VER_STEP=${PROJECT_VERSION_PATCH}
    APPLICATION_NAME=${APPLICATION_NAME}
    $<$<PLATFORM_ID:Windows>:_CRT_SECURE_NO_DEPRECATE>
)

target_link_libraries(${APPLICATION_NAME} PRIVATE
    qms_options
    GDAL::GDAL
    PROJ::proj
    JPEG::JPEG
)

install(
    TARGETS ${APPLICATION_NAME} RUNTIME DESTINATION ${BIN_INSTALL_DIR}
)
