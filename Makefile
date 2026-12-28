CC      ?= gcc
CFLAGS  := -O3 -std=c11 -Wall -Wextra -Werror -Isrc -Ibuild
MODFLAGS := -O3 -std=c11 -Wall -Wextra -Werror -fPIC -ffreestanding -nostdlib -no-pie -fno-plt -fno-stack-protector -fno-asynchronous-unwind-tables -Wl,--build-id=none
BUILD   := build

.PHONY: all test bench demo static iso clean

all: $(BUILD)/teste_tbl $(BUILD)/gerador $(BUILD)/carregador $(BUILD)/motor \
     $(BUILD)/libop.so $(BUILD)/mod_real.qos $(BUILD)/bench_suite $(BUILD)/qcos-demo

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/teste_tbl: src/jrq_motor_tbl.c src/jrq_motor_tbl.h bench/teste_tbl.c | $(BUILD)
	$(CC) $(CFLAGS) src/jrq_motor_tbl.c bench/teste_tbl.c -o $@

$(BUILD)/gerador: bench/gerador.c src/jrq_motor_tbl.h | $(BUILD)
	$(CC) $(CFLAGS) bench/gerador.c -o $@

$(BUILD)/carregador: bench/carregador.c src/jrq_motor_tbl.h | $(BUILD)
	$(CC) $(CFLAGS) bench/carregador.c -o $@

$(BUILD)/motor: bench/motor.c | $(BUILD)
	$(CC) $(CFLAGS) bench/motor.c -o $@

$(BUILD)/libop.so: bench/libop.c | $(BUILD)
	$(CC) -O3 -std=c11 -Wall -Wextra -Werror -shared -fPIC bench/libop.c -o $@

$(BUILD)/mod_real.elf: examples/mod_real.c examples/qcos_mod.ld | $(BUILD)
	$(CC) $(MODFLAGS) -T examples/qcos_mod.ld examples/mod_real.c -o $@

$(BUILD)/mod_real.qos: $(BUILD)/mod_real.elf tools/elf2qos.py | $(BUILD)
	python3 tools/elf2qos.py $(BUILD)/mod_real.elf $@

$(BUILD)/mod_real_qos.h: $(BUILD)/mod_real.qos tools/qos2hdr.py | $(BUILD)
	python3 tools/qos2hdr.py $(BUILD)/mod_real.qos $@

$(BUILD)/bench_suite: bench/bench_suite.c src/jrq_motor_tbl.h | $(BUILD)
	$(CC) $(CFLAGS) bench/bench_suite.c -o $@ -ldl

$(BUILD)/qcos-demo: tools/qcos_demo.c src/jrq_motor_tbl.c src/jrq_motor_tbl.h $(BUILD)/mod_real_qos.h | $(BUILD)
	$(CC) $(CFLAGS) src/jrq_motor_tbl.c tools/qcos_demo.c -o $@

static: $(BUILD)/mod_real_qos.h src/jrq_motor_tbl.c tools/qcos_demo.c | $(BUILD)
	$(CC) $(CFLAGS) -static src/jrq_motor_tbl.c tools/qcos_demo.c -o $(BUILD)/qcos-demo-static
	strip --strip-unneeded $(BUILD)/qcos-demo-static 2>/dev/null || true
	ls -lh $(BUILD)/qcos-demo-static

test: all
	./$(BUILD)/teste_tbl
	./$(BUILD)/gerador $(BUILD)/sistema.qos
	./$(BUILD)/carregador $(BUILD)/sistema.qos
	./$(BUILD)/carregador $(BUILD)/mod_real.qos
	python3 tools/elf2qos.py /bin/true $(BUILD)/true.qos
	./$(BUILD)/qcos-demo --all

bench: all
	./$(BUILD)/bench_suite --so $(BUILD)/libop.so --qos $(BUILD)/mod_real.qos

demo: $(BUILD)/qcos-demo
	./$(BUILD)/qcos-demo

iso: static
	bash scripts/build_iso.sh

clean:
	rm -rf $(BUILD)
