N ?=0 

ifneq ($(MAKECMDGOALS), clean)
	ifeq ($(strip $(N)), 0)
    	$(error Error: Did not specify N? eg. make build N=1)
	endif
endif

VERILOG_FILES := top$(N).sv senddatabb.sv senddata.sv gendata8.sv heartbeat.sv synchronizer.sv go.sv fillfifo.sv gendata16.sv my_fifo.sv constraints$(N).lpf

OUTPUT := bitstream$(N)
PACKAGE := CABGA256

all: debug

%.json: ${VERILOG_FILES}
	rm -f ${OUTPUT}.bit ${OUTPUT}.config ${OUTPUT}.json
	yosys -p 'synth_lattice -family ecp5 -top top$(N) -json $@' $<

%.config: %.json constraints$(N).lpf
	nextpnr-ecp5 --25k --package ${PACKAGE} --lpf constraints$(N).lpf --json $< --textcfg $@ # 2> log.txt
	# cat log.txt | grep Device -A 28

%.bit: %.config
	ecppack --compress $< $@

build: ${OUTPUT}.bit

debug: build
	openFPGALoader -b icepi-zero ${OUTPUT}.bit

clean:
	rm -f *.bit *.config *.json

.PHONY: build clean install sim lint help
