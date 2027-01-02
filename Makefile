CC := clang
LLD_LINK := lld-link
LD_ELF := ld.lld
EFI_OUT := build/EFI/BOOT/BOOTX64.EFI
ISO_OUT := build/lolipop.iso
ESP_IMG := build/esp.img

EFI_CFLAGS := -target x86_64-unknown-windows -ffreestanding -fno-stack-protector -mno-red-zone -fshort-wchar -O3 -flto -march=x86-64 -mtune=generic -Wall -Wextra
APP_CFLAGS := -target x86_64-unknown-elf -ffreestanding -fno-stack-protector -fPIC -nostdlib -mno-red-zone -O3 -march=x86-64 -mtune=generic -Wall -Wextra

KSRCS := kernel/main.c kernel/exo.c kernel/drivers.c kernel/fat32.c kernel/elf64.c kernel/shell.c
KOBJS := $(patsubst kernel/%.c,build/kernel/%.o,$(KSRCS))

APPS := dir cd cat clear mkdir pwd whoami echo edit rm fetch fdisk mount stat reboot shutdown help clock snake
APP_ELFS := $(patsubst %,build/PROGRAMS/%.ELF,$(APPS))

.PHONY: all efi apps iso clean

all: efi apps

efi: $(EFI_OUT)

apps: $(APP_ELFS)

build/kernel/%.o: kernel/%.c
	@mkdir -p build/kernel
	$(CC) $(EFI_CFLAGS) -c $< -o $@

$(EFI_OUT): $(KOBJS)
	@mkdir -p build/EFI/BOOT
	$(LLD_LINK) /subsystem:efi_application /entry:efi_main /nodefaultlib /opt:ref /opt:icf /out:$@ $(KOBJS)

build/PROGRAMS/%.ELF: apps/%.c apps/app.ld apps/crt.h
	@mkdir -p build/PROGRAMS
	$(CC) $(APP_CFLAGS) -c $< -o build/PROGRAMS/$*.o
	$(LD_ELF) -T apps/app.ld -nostdlib --gc-sections -o $@ build/PROGRAMS/$*.o

iso: all
	@mkdir -p build/iso/EFI/BOOT build/iso/PROGRAMS build/iso/boot
	cp $(EFI_OUT) build/iso/EFI/BOOT/BOOTX64.EFI
	cp $(APP_ELFS) build/iso/PROGRAMS/
	dd if=/dev/zero of=$(ESP_IMG) bs=1M count=64
	mkfs.vfat -F 32 -n LOLIPOP -s 1 $(ESP_IMG)
	mmd -i $(ESP_IMG) ::/EFI ::/EFI/BOOT ::/PROGRAMS ::/SETTINGS
	mcopy -i $(ESP_IMG) $(EFI_OUT) ::/EFI/BOOT/BOOTX64.EFI
	mcopy -i $(ESP_IMG) $(APP_ELFS) ::/PROGRAMS/
	cp $(ESP_IMG) build/iso/boot/esp.img
	xorriso -as mkisofs \
		-V LOLIPOP \
		-r -J -joliet-long \
		-c boot/boot.cat \
		-eltorito-alt-boot \
		-e boot/esp.img \
		-no-emul-boot \
		-isohybrid-gpt-basdat \
		-append_partition 2 0xef $(ESP_IMG) \
		-o $(ISO_OUT) build/iso

clean:
	rm -rf build
