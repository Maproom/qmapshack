set(APPLICATION_NAME qmt_map2img)

# without Qt: GDAL and PROJ only
set(SRCS
    main.cpp
    CFileGmp.cpp
    CFileImg.cpp
    CFileTre.cpp
    CFileLbl.cpp
    CFileRgn.cpp
    CGarminEncoder.cpp
    headers/IHdrSubfile.cpp
    headers/CHdrGmapsupp.cpp
    headers/CHdrGmp.cpp
    headers/CHdrTre.cpp
    headers/CHdrRgn.cpp
    headers/CHdrLbl.cpp
    helpers/COutline.cpp
    helpers/CImgGeometry.cpp
    helpers/CRaster.cpp
    helpers/CTempDir.cpp
    helpers/CTreKey.cpp
    helpers/cp1252.cpp
    helpers/md4.cpp
    items/CPolyline.cpp
    items/CTile.cpp
    items/IItem.cpp
    sections/CSection.cpp
    sections/CLbl1.cpp
    sections/CLbl12.cpp
    sections/CLbl28.cpp
    sections/CLbl29.cpp
    sections/CRgn2.cpp
    sections/CRgn3.cpp
    sections/CRgn4.cpp
    sections/CTre1.cpp
    sections/CTre2.cpp
    sections/CTre3.cpp
    sections/CTre7.cpp
    sections/CTre8.cpp
    sections/ISection.cpp
    types/CFatBlock.cpp
    types/CMapLevel.cpp
    types/CSubdiv.cpp
)

set(HDRS
    version.h
    CException.h
    CFileGmp.h
    CFileImg.h
    CFileTre.h
    CFileLbl.h
    CFileRgn.h
    CGarminEncoder.h
    headers/CHdrGmapsupp.h
    headers/CHdrGmp.h
    headers/CHdrTre.h
    headers/CHdrRgn.h
    headers/CHdrLbl.h
    headers/IHdrSubfile.h
    helpers/bytes.h
    helpers/COutline.h
    helpers/CImgGeometry.h
    helpers/CRaster.h
    helpers/CTempDir.h
    helpers/CTreKey.h
    helpers/cp1252.h
    helpers/md4.h
    helpers/strings.h
    helpers/timestamp.h
    items/CPolyline.h
    items/CTile.h
    items/IItem.h
    sections/CSection.h
    sections/CLbl1.h
    sections/CLbl12.h
    sections/CLbl28.h
    sections/CLbl29.h
    sections/CRgn2.h
    sections/CRgn3.h
    sections/CRgn4.h
    sections/CTre1.h
    sections/CTre2.h
    sections/CTre3.h
    sections/CTre7.h
    sections/CTre8.h
    sections/ISection.h
    types/CFatBlock.h
    types/CMapLevel.h
    types/CSubdiv.h
    types/coords.h
    point.h
)

add_executable(${APPLICATION_NAME} ${SRCS} ${HDRS})

# sources include headers relative to this folder, e.g. "helpers/bytes.h"
target_include_directories(${APPLICATION_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(${APPLICATION_NAME} PRIVATE
    VER_MAJOR=${PROJECT_VERSION_MAJOR}
    VER_MINOR=${PROJECT_VERSION_MINOR}
    VER_STEP=${PROJECT_VERSION_PATCH}
    APPLICATION_NAME=${APPLICATION_NAME}
)

target_link_libraries(${APPLICATION_NAME} PRIVATE
    qms_options
    GDAL::GDAL
    PROJ::proj
)

install(
    TARGETS ${APPLICATION_NAME} RUNTIME DESTINATION ${BIN_INSTALL_DIR}
)
