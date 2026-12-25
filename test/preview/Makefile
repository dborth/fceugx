# The real menus of FCE Ultra GX on a PC. See host/preview.mk for usage.
ROOT := ../..
SOURCE_DIRS := source source/menu source/libgui source/widgets source/coverflow source/utils source/utils/sz source/drivers source/pocketnes source/pocketnes/minilzo
DATA := data/images_hd data/sounds data/fonts data/lang
DEFINES := -DHOST_EMULATOR -funsigned-char -fwrapv -DFCEUGX -DFORMAT_PAL8 -DFRAMESKIP -DPSS_STYLE=1 -DHAVE_ASPRINTF \
	-D_SZ_ONE_DIRECTORY -D_LZMA_IN_CB -D_LZMA_OUT_READ
# emulator core stand-ins
SOURCES_EXTRA := emulator.cpp
LIBS_EXTRA := -lmxml -lvorbisidec -logg
include host/preview.mk
