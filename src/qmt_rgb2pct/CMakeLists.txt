set(APPLICATION_NAME qmt_rgb2pct)

# without Qt: GDAL only
set(SRCS
    main.cpp
    CApp.cpp
)

set(HDRS
    version.h
    CApp.h
)

add_executable(${APPLICATION_NAME} ${SRCS} ${HDRS})

target_compile_definitions(${APPLICATION_NAME} PRIVATE
    VER_MAJOR=${PROJECT_VERSION_MAJOR}
    VER_MINOR=${PROJECT_VERSION_MINOR}
    VER_STEP=${PROJECT_VERSION_PATCH}
    VER_TWEAK=${VERSION_SUFFIX}
    APPLICATION_NAME=${APPLICATION_NAME}
)

target_link_libraries(${APPLICATION_NAME} PRIVATE
    qms_options
    GDAL::GDAL
)

if(APPLE)
     target_link_libraries(${APPLICATION_NAME} PRIVATE
     ${Foundation_LIBRARY}
     ${DiskArbitration_LIBRARY}
    )
endif(APPLE)

install(TARGETS ${APPLICATION_NAME} RUNTIME DESTINATION ${BIN_INSTALL_DIR})
