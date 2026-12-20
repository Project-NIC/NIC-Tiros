# NIC-Tiros — Ham's firmware: an nRF Connect SDK project on Zephyr around Ham's plain-C core,
# built with sysbuild for the nRF54LM20-DK's devicetree and Ham's overlay (ham/FIRMWARE.md):
#
#     west build -b nrf54lm20dk/nrf54lm20a/cpuapp --sysbuild ham/zephyr
#
# NIC-SDK checked out beside NIC-Tiros.
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(ham LANGUAGES C)

set(HERE ${CMAKE_CURRENT_LIST_DIR})
set(TIROS ${HERE}/../../firmware/common)
set(CORE ${HERE}/../core)
set(DRIVERS ${HERE}/../../hamilton/drivers)
set(NIC_SDK ${HERE}/../../../NIC-SDK CACHE PATH "NIC-SDK's checkout")

target_include_directories(app PRIVATE src ${CORE} ${TIROS} ${DRIVERS} ${NIC_SDK}/bootlog
  ${NIC_SDK}/nrf)
target_sources(app PRIVATE
  src/main.c src/radio.c src/store.c src/net.c src/usb.c src/web.c src/http.c src/httpmsg.c
  src/ble.c
  src/crypto.c
  ${CORE}/ham.c ${DRIVERS}/sx1262.c
  ${TIROS}/frames.c ${TIROS}/seal.c ${TIROS}/settings.c ${TIROS}/pieces.c ${TIROS}/smpfrag.c ${TIROS}/crc32.c
  ${TIROS}/bootnames.c ${TIROS}/listen.c
  ${NIC_SDK}/bootlog/bootlog.c ${NIC_SDK}/nrf/pmic.c)

# the page and the map's library carried in Ham, compressed: sent with Content-Encoding: gzip
set(GEN ${ZEPHYR_BINARY_DIR}/include/generated)
generate_inc_file_for_target(app ${HERE}/../page/index.html ${GEN}/index.html.gz.inc --gzip)
generate_inc_file_for_target(app ${HERE}/../page/leaflet/leaflet.js ${GEN}/leaflet.js.gz.inc --gzip)
generate_inc_file_for_target(app ${HERE}/../page/leaflet/leaflet.css ${GEN}/leaflet.css.gz.inc
  --gzip)
