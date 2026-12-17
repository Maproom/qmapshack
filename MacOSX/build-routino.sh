#!/bin/sh

source $QMSDEVDIR/qmapshack/MacOSX/config.sh   # check for important parameters

########################################################################
# build Routino
echo "${ATTN}Building Routino ...${NC}"
echo "${ATTN}--------------------${NC}"
cd $QMSDEVDIR

# Check for local ROUTINO repo
if [ ! -d routino ] || [ ! -e routino/routino-$ROUTINO_RELEASE.txt ]
then
    rm -rf routino 2>/dev/null
    rm -f $ROUTINO_DEV_PATH/lib/libroutino*.dylib 2>/dev/null
    mkdir routino
    cd routino
    echo "${GREEN}Fetching Routino ${ROUTINO_RELEASE} ...${NC}"
    curl -L https://routino.org/download/routino-${ROUTINO_RELEASE}.tgz \
	| tar xzf - --strip-components=1
    if [ $? -ne 0 ]
    then
        echo "${ATTN}Fetching Routino failed${NC}"
        exit 1
    fi
    touch routino-$ROUTINO_RELEASE.txt

    # Patch Makefile.conf for macOS
    # inspired by macports version
    # https://github.com/macports/macports-ports/blob/master/gis/routino/files/patch-Makefile_conf.diff

    echo "${GREEN}Patching Makefile.conf for macOS ...${NC}"
    sed -i.bak \
	-e 's|^CC=gcc|#CC=gcc|' \
	-e 's|^CXX=g++|#CXX=g++|' \
	-e 's|^LD=gcc|#LD=gcc|' \
	-e 's|^CFLAGS=-std=c99|#CFLAGS=-std=c99|' \
	-e 's|^LDFLAGS_LIB=-shared|LDFLAGS_LIB=-dynamiclib -install_name $(libdir)/$@|' \
	-e 's|-Wl,-soname=[^ ]*||g' \
	-e 's|-Wl,-R.|-Wl,-rpath,.|g' \
	Makefile.conf
fi

cd $QMSDEVDIR/routino
echo "${GREEN}Building Routino ...${NC}"

# The following paths are needed by cmake/Modules/FindROUTINO.cmake. So do not change!
ROUTINO_LIB_DIR=$ROUTINO_DEV_PATH/lib
ROUTINO_INCLUDE_DIR=$ROUTINO_DEV_PATH/include
ROUTINO_SHARE_DIR=$ROUTINO_DEV_PATH/xml
ROUTINO_BIN_DIR=$ROUTINO_DEV_PATH/bin

#make clean
make CLANG=1 LDFLAGS_SONAME=""

echo "${GREEN}Copy Routino build files to install directory ...${NC}"
mkdir -p $ROUTINO_SHARE_DIR
cp -f src/libroutino.so.0.0.0       $ROUTINO_LIB_DIR/libroutino.dylib
cp -f src/routino.h                 $ROUTINO_INCLUDE_DIR
cp -f xml/routino-profiles.xml      $ROUTINO_SHARE_DIR/profiles.xml
cp -f xml/routino-tagging.xml       $ROUTINO_SHARE_DIR/tagging.xml
cp -f xml/routino-translations.xml  $ROUTINO_SHARE_DIR/translations.xml
cp -f src/planetsplitter            $ROUTINO_BIN_DIR
cp -f src/router                    $ROUTINO_BIN_DIR

echo "${GREEN}Adjust Routino linking libs ...${NC}"
install_name_tool -id $ROUTINO_LIB_DIR/libroutino.dylib $ROUTINO_LIB_DIR/libroutino.dylib

cd $QMSDEVDIR
