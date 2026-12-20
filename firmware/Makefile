# NIC-Tiros — the plain-C core built and tested on the host: make test
# SDK: a checkout of Project-NIC/NIC-SDK, 0.5.2 or later — the boot log's record and its line
SDK ?= ../../NIC-SDK
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -I$(SDK)/bootlog
SRC = common/crc32.c common/frames.c common/settings.c common/hamilton.c common/bootnames.c $(SDK)/bootlog/bootlog.c common/airtime.c common/lastfix.c common/pieces.c common/smpfrag.c common/recfile.c common/seal.c common/listen.c

test: tests/test_host.c $(SRC)
	$(CC) $(CFLAGS) -o tests/test_host tests/test_host.c tests/ccm_openssl.c $(SRC) -lm -lcrypto
	./tests/test_host

clean:
	rm -f tests/test_host
