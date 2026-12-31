CROSS = mipsel-linux-gnu-
BUILDER ?= ../vendor/FreePSXBoot/builder/builder
CFLAGS = -ffunction-sections -fdata-sections -march=r3000 -mabi=32 -msoft-float -mno-abicalls -fno-pic -G0 \
         -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -nostdlib -Wall -Wextra
FAST = world.o model.o gpu.o
SMALL = main.o view.o race.o snd.o pad.o save.o skin.o input.o track.o

Kart82K.mcd: kart-packed.exe card.py
	$(BUILDER) -bios 4.0-19970818-I -fastload -slot 1 -in kart-packed.exe -out $@ >/dev/null
	python3 card.py $@ kart-packed.exe

release: Kart82K.mcd images.py
	python3 images.py $(BUILDER) ../release

kart-packed.exe: kart.bin unpack.c stub.s stub.ld pack.py
	python3 pack.py kart.bin $@

kart.bin: crt0.o data.o $(FAST) $(SMALL) link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -Wl,--build-id=none -Wl,--gc-sections crt0.o data.o $(FAST) $(SMALL) -o kart.elf -lgcc
	$(CROSS)objcopy -O binary kart.elf $@

$(FAST): %.o: %.c game.h psx.h gte.h art.h
	$(CROSS)gcc $(CFLAGS) -O2 -c $< -o $@

$(SMALL): %.o: %.c game.h psx.h gte.h art.h sound.h
	$(CROSS)gcc $(CFLAGS) -Os -c $< -o $@

%.o: %.s
	$(CROSS)gcc -march=r3000 -mabi=32 -msoft-float -mno-abicalls -c $< -o $@

data.o: art.bin sound.bin

art.h art.bin &: art.py
	python3 art.py

sound.h sound.bin &: sound.py
	python3 sound.py

clean:
	rm -f *.o *.elf kart.bin stub.bin game.lzma kart-packed.exe Kart82K.mcd

.PHONY: clean release
