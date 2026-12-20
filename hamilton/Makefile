# NIC-Tiros — Hamilton's drivers and the unit's logic, tested on the host: make test
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2
# TIROS: NIC-Tiros's firmware, whose common core the units' logic stands on.
TIROS ?= ../firmware
# SDK: NIC-SDK, whose boot log's record and line every unit shares.
SDK ?= $(TIROS)/../../NIC-SDK
DRV = drivers/lsm6dsv320x.c drivers/bmp585.c drivers/mmc5983ma.c drivers/sht45.c drivers/ubx.c drivers/sx1262.c

test: tests/test_drivers.c tests/test_sx1262.c $(DRV)
	$(CC) $(CFLAGS) -o tests/test_drivers tests/test_drivers.c $(DRV)
	./tests/test_drivers
	$(CC) $(CFLAGS) -I$(TIROS)/common -o tests/test_sx1262 tests/test_sx1262.c drivers/sx1262.c $(TIROS)/common/airtime.c -lm
	./tests/test_sx1262
	$(CC) $(CFLAGS) -Iunit -I$(TIROS)/common -I$(SDK)/bootlog -I../ham/core -o tests/test_unit tests/test_unit.c unit/unit.c ../ham/core/ham.c $(TIROS)/tests/ccm_openssl.c \
		$(addprefix $(TIROS)/common/,frames.c seal.c settings.c pieces.c crc32.c bootnames.c listen.c hamilton.c airtime.c lastfix.c recfile.c smpfrag.c) \
		$(SDK)/bootlog/bootlog.c -lm -lcrypto
	./tests/test_unit
	$(CC) $(CFLAGS) -Iunit -o tests/test_timeline tests/test_timeline.c unit/timeline.c -lm
	./tests/test_timeline
	$(CC) $(CFLAGS) -Iunit -I$(TIROS)/common -I$(SDK)/bootlog -o tests/test_bootrun tests/test_bootrun.c unit/bootrun.c \
		$(TIROS)/common/bootnames.c $(TIROS)/common/crc32.c $(SDK)/bootlog/bootlog.c
	./tests/test_bootrun

clean:
	rm -f tests/test_drivers tests/test_sx1262 tests/test_unit tests/test_timeline tests/test_bootrun

.PHONY: test clean
