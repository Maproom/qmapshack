#!/bin/sh

source $QMSDEVDIR/qmapshack/MacOSX/config.sh   # check for important parameters

########################################################################
# build GDAL (using cmake)
echo "${ATTN}Building GDAL ...${NC}"
echo "${ATTN}-----------------${NC}"
cd $QMSDEVDIR

# Check for local GDAL repo
if [ ! -d gdal ] || [ ! -e gdal/gdal-$GDAL_RELEASE.txt ]
then
    rm -rf gdal 2>/dev/null
    rm -f $GDAL_DEV_PATH/lib/libgdal*.dylib 2>/dev/null
    mkdir gdal
    cd gdal
    echo "${GREEN}Fetching GDAL ${GDAL_RELEASE} ...${NC}"
    URL_ROOT=https://download.osgeo.org
    #URL_ROOT=https://ftp2.osuosl.org/pub/osgeo/download
    curl -L $URL_ROOT/gdal/${GDAL_RELEASE}/gdal-${GDAL_RELEASE}.tar.gz \
	| tar xzf - --strip-components=1
    if [ $? -ne 0 ]
    then
        echo "${ATTN}Fetching GDAL failed${NC}"
        exit 1
    fi
    touch gdal-$GDAL_RELEASE.txt
fi

cd $QMSDEVDIR/gdal
echo "${GREEN}Building GDAL ${GDAL_RELEASE} ...${NC}"

mkdir build
cd build

if [ -z "$MACPORTS_BUILD" ]
then
    # Use homebrew packages
    TIFF=$(brew --prefix libtiff 2>/dev/null)
    CURL=$(brew --prefix curl 2>/dev/null)
    SQLITE3=$(brew --prefix sqlite 2>/dev/null)
    CMAKE_PREFIX_PATH="$TIFF;$CURL;$SQLITE3;"
fi
CMAKE_PREFIX_PATH+="$PROJ_DEV_PATH;$PACKAGES_PATH"

$PACKAGES_PATH/bin/cmake .. \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_PREFIX_PATH="$CMAKE_PREFIX_PATH" \
	-DCMAKE_INSTALL_PREFIX=$GDAL_DEV_PATH \
	-DCMAKE_DISABLE_FIND_PACKAGE_Arrow=ON \
	-DGDAL_SET_INSTALL_RELATIVE_RPATH=ON \
	-DGDAL_USE_INTERNAL_LIBS=ON \
	-DGDAL_USE_EXTERNAL_LIBS=OFF \
	-DGDAL_ENABLE_DRIVER_WMS:BOOL=ON \
	-DGDAL_ENABLE_DRIVER_WCS:BOOL=ON \
	-DGDAL_USE_CURL=ON \
	-DGDAL_USE_EXPAT=ON \
	-DGDAL_USE_GEOS=ON \
	-DGDAL_USE_HEIF=ON \
	-DGDAL_USE_ICONV=ON \
	-DGDAL_USE_DEFLATE=ON \
	-DGDAL_USE_LIBKML=ON \
	-DGDAL_USE_LIBLZMA=ON \
	-DGDAL_USE_LIBXML2=ON \
	-DGDAL_USE_LZ4=ON \
	-DGDAL_USE_ODBC=ON \
	-DGDAL_USE_OPENJPEG=ON \
	-DGDAL_USE_OPENSSL=ON \
	-DGDAL_USE_PCRE2=ON \
	-DGDAL_USE_POPPLER=ON \
	-DGDAL_USE_SQLITE3=ON \
	-DGDAL_USE_WEBP=OFF \
	-DGDAL_USE_ZSTD=ON \
	-DBUILD_PYTHON_BINDINGS=OFF \
	-DBUILD_TESTING=OFF \
	-Wno-author

$PACKAGES_PATH/bin/cmake --build . -j"$(sysctl -n hw.ncpu)"
$PACKAGES_PATH/bin/cmake --build . --target install

cd $QMSDEVDIR
