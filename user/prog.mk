# Destination: user/prog.mk  (user programs: hello.bbx, hello2.bbx, disktest.bbx, regtest.bbx + syslib)
ROOT := ..
include $(ROOT)/common.mk
PROG_SRC   := ./src
PROG_CFG   := prog.cfg
PROG_CRT0  := $(PROG_SRC)/prog_crt0.s
# objects every program shares
PROG_COMMON := $(BUILD_DIR)/prog_crt0.o \
               $(BUILD_DIR)/prog_syslib.o
# per-program object sets
HELLO_OBJS  := $(PROG_COMMON) $(BUILD_DIR)/prog_hello.o
HELLO2_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_hello2.o
DISKTEST_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_disktest.o
REGTEST_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_regtest.o
FAULTTEST_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_faulttest.o
.PHONY: all syslib clean
all: $(PROG_BBX) $(PROG2_BBX) $(PROG3_BBX) $(REG_BBX) $(FAULT_BBX)
syslib: $(BUILD_DIR)/prog_syslib.o
$(BUILD_DIR)/prog_%.s: $(PROG_SRC)/%.c | $(BUILD_DIR)
	$(CC65) $(CC65_FLAGS) -o $@ $<
# regtest.c is compiled without -Oir: its inline-asm register loads would be dropped
$(BUILD_DIR)/prog_regtest.s: $(PROG_SRC)/regtest.c | $(BUILD_DIR)
	$(CC65) --cpu 65c02 -o $@ $<

$(BUILD_DIR)/prog_%.o: $(BUILD_DIR)/prog_%.s | $(BUILD_DIR)
	$(CA65) $(CA65_FLAGS) -o $@ $<
$(BUILD_DIR)/prog_syslib.o: $(PROG_SRC)/syslib.s | $(BUILD_DIR)
	$(CA65) $(CA65_FLAGS) -o $@ $<
$(BUILD_DIR)/prog_crt0.o: $(PROG_CRT0) | $(BUILD_DIR)
	$(CA65) $(CA65_FLAGS) -o $@ $<
$(PROG_BBX): $(HELLO_OBJS) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(PROG_DBG) -o $@ $(HELLO_OBJS) none.lib
$(PROG2_BBX): $(HELLO2_OBJS) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(PROG2_DBG) -o $@ $(HELLO2_OBJS) none.lib
$(PROG3_BBX): $(DISKTEST_OBJS) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(PROG3_DBG) -o $@ $(DISKTEST_OBJS) none.lib
$(REG_BBX): $(REGTEST_OBJS) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(REG_DBG) -o $@ $(REGTEST_OBJS) none.lib
$(FAULT_BBX): $(FAULTTEST_OBJS) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(FAULT_DBG) -o $@ $(FAULTTEST_OBJS) none.lib

$(BUILD_DIR):
	mkdir -p $@
clean:
	rm -f $(PROG_COMMON) \
	      $(BUILD_DIR)/prog_hello.o $(BUILD_DIR)/prog_hello2.o $(BUILD_DIR)/prog_disktest.o \
	      $(BUILD_DIR)/prog_regtest.o $(PROG_BBX) $(PROG2_BBX) $(PROG3_BBX) $(REG_BBX)
