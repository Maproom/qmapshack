#!/bin/sh

########################################################################
# Run this script as "sh build-QMS.sh"
########################################################################
# build QMapShack

source $QMSDEVDIR/qmapshack/MacOSX/config.sh   # check for important parameters
echo "${ATTN}Building QMS ...${NC}"
echo "${ATTN}----------------${NC}"

if [ -d $BUILD_QMAPSHACK_DIR ]; then
  rm -rf $BUILD_QMAPSHACK_DIR
fi
mkdir -p $BUILD_QMAPSHACK_DIR
cd $BUILD_QMAPSHACK_DIR

# CMake parameters
CMAKE_PAR="-DCMAKE_BUILD_TYPE=$BUILD_TYPE -DCMAKE_MACOSX_RPATH=ON -DCMAKE_OSX_DEPLOYMENT_TARGET=$OSX_DEPLOYMENT_TARGET -DCMAKE_VERBOSE_MAKEFILE:BOOL=ON"

# Qt
CMAKE_PAR+=" -DQT_DEV_PATH=$QT_DEV_PATH"
# GDAL
CMAKE_PAR+=" -DGDAL_DEV_PATH= -DGDAL_INCLUDE_DIR=$GDAL_DEV_PATH/include -DGDAL_LIBRARY=$GDAL_DEV_PATH/lib/libgdal.dylib"
# PROJ
CMAKE_PAR+=" -DPROJ_DEV_PATH=$PROJ_DEV_PATH"
# Routino
CMAKE_PAR+=" -DROUTINO_DEV_PATH= -DROUTINO_INCLUDE_DIR=$ROUTINO_DEV_PATH/include -DROUTINO_LIBRARY=$ROUTINO_DEV_PATH/lib/libroutino.dylib -DROUTINO_XML_PATH=$ROUTINO_DEV_PATH/xml"

# Dependencies
if [ -z "$MACPORTS_BUILD" ]
then
  # Use homebrew packages
  TIFF=$(brew --prefix libtiff 2>/dev/null)
  CURL=$(brew --prefix curl 2>/dev/null)
  SQLITE3=$(brew --prefix sqlite 2>/dev/null)
  CMAKE_PREFIX_PATH="$TIFF;$CURL;$SQLITE3;"
fi
CMAKE_PREFIX_PATH+="$PROJ_DEV_PATH;$PACKAGES_PATH"
CMAKE_PAR+=" -DCMAKE_PREFIX_PATH=$CMAKE_PREFIX_PATH"

echo "${INFO} cmake $QMS_SRC_DIR ${CMAKE_PAR}${NC}"

$PACKAGES_PATH/bin/cmake $QMS_SRC_DIR $CMAKE_PAR
# building QMapShack
echo "${INFO}Building QMapShack - can take very long ...${NC}"
make -j$(sysctl -n hw.ncpu)
rc=$?
echo "${INFO}Building QMapShack - finished, rc=$rc${NC}"

cd $QMSDEVDIR
exit $rc
