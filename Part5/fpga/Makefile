VERILOG_FILES := top.sv constraints.lpf

OUTPUT := bitstream
PACKAGE := CABGA256

all: debug

%.json: ${VERILOG_FILES}
	rm -f ${OUTPUT}.bit ${OUTPUT}.config ${OUTPUT}.json
	yosys -p 'synth_lattice -family ecp5 -top top -json $@' $<

%.config: %.json constraints.lpf
	nextpnr-ecp5 --25k --package ${PACKAGE} --lpf constraints.lpf --json $< --textcfg $@ # 2> log.txt
	# cat log.txt | grep Device -A 28

%.bit: %.config
	ecppack --compress $< $@

build: ${OUTPUT}.bit

debug: build
	openFPGALoader -b icepi-zero ${OUTPUT}.bit

clean:
	rm -f *.bit *.config *.json

.PHONY: build clean install sim lint help
