# Makefile para libxenon + libSDLXenon (baseado no Makefile do sdlquake-libxenon)
# Gera zumbitsunami.elf32 na raiz do projeto.
.SUFFIXES:

ifeq ($(strip $(DEVKITXENON)),)
$(error "Defina DEVKITXENON, ex.: export DEVKITXENON=/usr/local/xenon")
endif

include $(DEVKITXENON)/rules

TARGET   := zumbitsunami
BUILD    := build
SOURCES  := .
DATA     :=
INCLUDES :=
SDLINC   := $(DEVKITXENON)/usr/include/SDL/

CFLAGS   = -ffunction-sections -fdata-sections -mno-altivec -mhard-float -mcpu=cell -mtune=cell -m32 -fno-pic -mpowerpc64 -g -O2 -Wall -DXENON $(MACHDEP) $(INCLUDE)
CXXFLAGS = $(CFLAGS)
LDFLAGS  = -g $(MACHDEP) -Wl,--gc-sections -Wl,-Map,$(notdir $@).map
LIBS     := -lSDL -lxenon -lm -lz
LIBDIRS  :=

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH  := $(CURDIR)
export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES := $(notdir $(wildcard $(CURDIR)/*.c))
export LD := $(CC)
export OFILES := $(CFILES:.c=.o)

export INCLUDE := -I$(CURDIR)/$(BUILD) -I$(LIBXENON_INC) -I$(SDLINC)
export LIBPATHS := -L$(LIBXENON_LIB)

.PHONY: $(BUILD) clean

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@make --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(OUTPUT).elf $(OUTPUT).elf32

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).elf32: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif
