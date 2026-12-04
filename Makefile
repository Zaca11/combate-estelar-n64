BUILD_DIR = build
include $(N64_INST)/include/n64.mk

src = combate_estelar_n64.c

all: combate_estelar_n64.z64

combate_estelar_n64.z64: N64_ROM_TITLE = "COMBATE ESTELAR 64"

$(BUILD_DIR)/combate_estelar_n64.elf: $(src:%.c=$(BUILD_DIR)/%.o)

clean:
  rm -rf $(BUILD_DIR) combate_estelar_n64.z64
