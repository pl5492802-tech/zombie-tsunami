# Makefile MODELO para libxenon (Xbox 360 homebrew) + SDL 1.2
# Se voce ja tem um Makefile funcionando no projeto do JogoCoelho,
# use o SEU Makefile e apenas troque TARGET e a lista de fontes.
ifeq ($(strip $(DEVKITXENON)),)
$(error "Defina DEVKITXENON, ex.: export DEVKITXENON=/usr/local/xenon")
endif

include $(DEVKITXENON)/rules

TARGET  := zumbitsunami
SOURCES := main.c
CFLAGS  += -O2 -Wall -std=gnu99
LIBS    := -lSDL -lxenon -lm

all: $(TARGET).elf32

$(TARGET).elf32: $(SOURCES)
	$(CC) $(CFLAGS) $(SOURCES) $(LDFLAGS) $(LIBS) -o $(TARGET).elf
	$(OBJCOPY) -O elf32-powerpc --adjust-vma 0x80000000 $(TARGET).elf $(TARGET).elf32

clean:
	rm -f $(TARGET).elf $(TARGET).elf32 $(TARGET).xex
