#!/bin/sh

source $QMSDEVDIR/qmapshack/MacOSX/config.sh   # check for important parameters

########################################################################
# build PROJ
echo "${ATTN}Building PROJ ...${NC}"
echo "${ATTN}-----------------${NC}"
cd $QMSDEVDIR

# Check for local PROJ repo
if [ ! -d proj ] || [ ! -e proj/proj-$PROJ_RELEASE.txt ]
then
    rm -rf proj 2>/dev/null
    rm -f $PROJ_DEV_PATH/lib/libproj*.dylib 2>/dev/null
    mkdir proj
    cd proj
    echo "${GREEN}Fetching PROJ ${PROJ_RELEASE} ...${NC}"
    URL_ROOT=https://download.osgeo.org
    #URL_ROOT=https://ftp2.osuosl.org/pub/osgeo/download
    curl -L $URL_ROOT/proj/proj-${PROJ_RELEASE}.tar.gz \
	| tar xzf - --strip-components=1
    if [ $? -ne 0 ]
    then
        echo "${ATTN}Fetching PROJ failed${NC}"
        exit 1
    fi
    touch proj-$PROJ_RELEASE.txt
fi

cd $QMSDEVDIR/proj
echo "${GREEN}Building PROJ ${PROJ_RELEASE} ...${NC}"

mkdir build
cd build

if [ -z "$MACPORTS_BUILD" ]
then
    # Prefer homebrew packages
    TIFF=$(brew --prefix libtiff 2>/dev/null)
    CURL=$(brew --prefix curl 2>/dev/null)
    SQLITE3=$(brew --prefix sqlite 2>/dev/null)
    PROJ_CMAKE_PREFIX_PATH="$TIFF;$CURL;$SQLITE3;$CMAKE_PREFIX_PATH"
fi

$PACKAGES_PATH/bin/cmake .. \
	-DCMAKE_PREFIX_PATH="$PROJ_CMAKE_PREFIX_PATH" \
	-DCMAKE_INSTALL_PREFIX=$PROJ_DEV_PATH \
	-DBUILD_TESTING=OFF

$PACKAGES_PATH/bin/cmake --build . -j4
$PACKAGES_PATH/bin/cmake --build . --target install

PROJ_DATA=proj-data-$PROJ_DATA_RELEASE

cd $PROJ_DEV_PATH/share/proj
if [ ! -e $PROJ_DATA.txt ]
then
    echo "----Installing PROJ DATA -----------"
    URL_ROOT=https://download.osgeo.org
    #URL_ROOT=https://ftp2.osuosl.org/pub/osgeo/download
    curl -L $URL_ROOT/proj/$PROJ_DATA.tar.gz | tar xzf -
    if [ $? -ne 0 ]
    then
        echo "${ATTN}Fetching PROJ DATA failed${NC}"
        exit 1
    fi
    touch $PROJ_DATA.txt
fi

cd $QMSDEVDIR
