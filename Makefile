# Имена итоговых файлов
KERNEL := kernel.elf
ISO    := plexos.iso

CC := gcc
LD := ld

# Флаги компилятора для ядра: без стандартной библиотеки, без SSE/MMX,
# без красной зоны стека, с адресами ядра в верхней части памяти.
CFLAGS := -std=gnu11 -O2 -g -Wall -Wextra \
          -m64 -mcmodel=kernel -ffreestanding \
          -mno-red-zone -mno-sse -mno-sse2 -mno-mmx -mno-80387 \
          -fno-stack-protector -fno-pic -fno-pie \
          -fno-tree-loop-distribute-patterns \
          -MMD -MP -Ikernel

LDFLAGS := -nostdlib -T linker.ld -z max-page-size=0x1000

SRCS := $(wildcard kernel/*.c) $(wildcard lib/*.c)
OBJS := $(SRCS:.c=.o)

.PHONY: all iso run clean

# По умолчанию собираем только ядро
all: $(KERNEL)

$(KERNEL): $(OBJS) linker.ld
	$(LD) $(OBJS) $(LDFLAGS) -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# ISO-образ: ядро и загрузчик Limine
iso: $(KERNEL)
	mkdir -p iso_root/boot/limine
	cp $(KERNEL) iso_root/boot/
	cp limine.conf iso_root/boot/limine/
	cp limine/limine-bios.sys limine/limine-bios-cd.bin limine/limine-uefi-cd.bin iso_root/boot/limine/
	xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin \
		-no-emul-boot -boot-load-size 4 -boot-info-table \
		--efi-boot boot/limine/limine-uefi-cd.bin \
		-efi-boot-part --efi-boot-image --protective-msdos-label \
		iso_root -o $(ISO)
	limine/limine bios-install $(ISO)

# Собрать ISO и запустить в QEMU: вывод serial-порта появится в терминале
run: iso
	qemu-system-x86_64 -M q35 -m 256M -cdrom $(ISO) -boot d -serial stdio

clean:
	rm -rf $(OBJS) $(OBJS:.o=.d) $(KERNEL) $(ISO) iso_root

# Подключаем зависимости от заголовков, созданные флагом -MMD
-include $(OBJS:.o=.d)
