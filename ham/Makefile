# NIC-Tiros — Ham's core built and tested on the host: make test
# TIROS: NIC-Tiros's firmware, whose frames.c and seal.c Ham shares with the units.
# SDK: NIC-SDK, whose boot log's record and line every unit shares, and whose muf_view the page carries.
TIROS ?= ../firmware
SDK ?= $(TIROS)/../../NIC-SDK
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -Icore -I$(TIROS)/common -I$(SDK)/bootlog
SRC = core/ham.c $(addprefix $(TIROS)/common/,frames.c seal.c settings.c pieces.c crc32.c bootnames.c listen.c smpfrag.c) \
	$(SDK)/bootlog/bootlog.c

test: tests/test_ham.c $(SRC)
	$(CC) $(CFLAGS) -o tests/test_ham tests/test_ham.c $(TIROS)/tests/ccm_openssl.c $(SRC) -lm -lcrypto
	./tests/test_ham
	$(CC) $(CFLAGS) -Izephyr/src -o tests/test_http tests/test_http.c zephyr/src/httpmsg.c
	./tests/test_http

clean:
	rm -f tests/test_ham tests/test_http tests/ham_sim tests/fly tests/states.jsonl tests/*.MUFT tests/muf_view.wasm

# NIC-SDK's muf_view built for the page and carried in it, base64 in MUF_VIEW: clang with WASI's
# libc (Debian's wasi-libc, libclang-rt-dev-wasm32).
comma := ,
VIEW = view_open view_heads view_start_s view_name view_unit view_count view_kind view_rate_hz view_steps \
	view_envelope view_lo view_hi
wasm: $(SDK)/muf/muf_view.c $(SDK)/muf/muf_read.c
	clang --target=wasm32-wasi --sysroot=/usr -std=c11 -Wall -Wextra -Werror -Oz -nostartfiles -Wl,--no-entry \
	  -Wl,--allow-undefined -Wl,--strip-all $(addprefix -Wl$(comma)--export=,$(VIEW)) -I$(SDK)/muf \
	  -o tests/muf_view.wasm $^
	python3 -c 'import base64, re, sys; p = "page/index.html"; t = open(p).read(); \
	  w = base64.b64encode(open("tests/muf_view.wasm", "rb").read()).decode(); \
	  open(p, "w").write(re.sub(r"const MUF_VIEW = \"[^\"]*\";", lambda m: "const MUF_VIEW = \"" + w + "\";", t))'

# The page against a made-up Ham: the real core replays a field, the page opened in Chromium.
page: tests/ham_sim.c $(SRC)
	$(CC) $(CFLAGS) -o tests/ham_sim tests/ham_sim.c $(TIROS)/tests/ccm_openssl.c $(SRC) -lm -lcrypto
	./tests/ham_sim > tests/states.jsonl
	$(CC) -std=c11 -O2 -I$(TIROS)/../../NIC-SDK/muf -o tests/fly $(TIROS)/tests/fly.c $(TIROS)/common/record.c $(TIROS)/common/hamilton.c $(TIROS)/common/settings.c $(TIROS)/common/crc32.c $(TIROS)/../../NIC-SDK/muf/muf.c -lm
	./tests/fly tests/S00042T01.MUFT
	./tests/fly tests/S00043T01.MUFT 1200
	node tests/test_page.js
	node tests/test_setup.js

.PHONY: test page clean wasm
