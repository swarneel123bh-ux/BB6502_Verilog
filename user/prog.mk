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
EXIT_TEST_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_exit_test.o
DISKTEST_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_disktest.o
REGTEST_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_regtest.o
FAULTTEST_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_faulttest.o
IDLE_OBJS := $(PROG_COMMON) $(BUILD_DIR)/prog_idle.o
.PHONY: all syslib clean
# Isolation-test programs (src/test_<name>.c -> build/test_<name>.bbx). tests/run_tests.sh
# writes them to the disk at the LBAs in each tests/<name>.test file.
TEST_NAMES := test_shm_writer test_shm_reader test_shm_roonly test_wnoread test_io_write test_io_read test_fgets test_api test_string test_spawn
TEST_BBX_ALL := $(addprefix $(BUILD_DIR)/,$(addsuffix .bbx,$(TEST_NAMES)))

all: $(PROG_BBX) $(PROG2_BBX) $(PROG3_BBX) $(REG_BBX) $(FAULT_BBX) $(IDLE_BBX) $(EXIT_BBX) $(TEST_BBX_ALL)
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
$(IDLE_BBX): $(IDLE_OBJS) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(BUILD_DIR)/idle.dbg -o $@ $(IDLE_OBJS) none.lib
$(EXIT_BBX): $(EXIT_TEST_OBJS) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(EXIT_DBG) -o $@ $(EXIT_TEST_OBJS) none.lib
# string.c (strcmp, strtok) is linked only into the programs that use it, because
# every program is spawned with a fixed number of sectors (see docs/syscalls.md).
STRING_OBJ := $(BUILD_DIR)/prog_string.o
$(BUILD_DIR)/test_string.bbx: $(BUILD_DIR)/prog_test_string.o $(PROG_COMMON) $(STRING_OBJ) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(BUILD_DIR)/test_string.dbg -o $@ $< $(PROG_COMMON) $(STRING_OBJ) none.lib

# Generic rule for the isolation-test programs: build/test_<name>.bbx from prog_test_<name>.o
$(BUILD_DIR)/test_%.bbx: $(BUILD_DIR)/prog_test_%.o $(PROG_COMMON) $(PROG_CFG)
	$(LD65) -C $(PROG_CFG) $(LD65_PROG_FLAGS) --dbgfile $(BUILD_DIR)/test_$*.dbg -o $@ $< $(PROG_COMMON) none.lib

$(BUILD_DIR):
	mkdir -p $@
clean:
	rm -f $(PROG_COMMON) \
	      $(BUILD_DIR)/prog_hello.o $(BUILD_DIR)/prog_hello2.o $(BUILD_DIR)/prog_disktest.o \
	      $(BUILD_DIR)/prog_regtest.o $(BUILD_DIR)/prog_exit_test.o $(EXIT_BBX) $(PROG_BBX) $(PROG2_BBX) $(PROG3_BBX) $(REG_BBX)
