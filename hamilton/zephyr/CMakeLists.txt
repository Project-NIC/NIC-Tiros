# NIC-Tiros — Hamilton on the units: the nRF Connect SDK's project around the plain-C core.
# Build: west build -b nrf54lm20dk/nrf54lm20a/cpuapp --sysbuild (NIC-SDK beside the repository,
# its MCUboot patch applied: west patch apply, hamilton/FIRMWARE.md).
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(hamilton)

set(HERE ${CMAKE_CURRENT_LIST_DIR})
# the firmware's commit for the boot log, its first 8 hex digits; 0 when it is not to be had
execute_process(COMMAND git -C ${HERE} rev-parse HEAD OUTPUT_VARIABLE COMMIT ERROR_QUIET)
string(SUBSTRING "${COMMIT}00000000" 0 8 COMMIT)
target_compile_definitions(app PRIVATE FW_COMMIT=0x${COMMIT}u)
set(TIROS ${HERE}/../../firmware/common)
set(SDK ${HERE}/../../../NIC-SDK/muf)
set(SDK_BOOT ${HERE}/../../../NIC-SDK/bootlog)
set(SDK_NRF ${HERE}/../../../NIC-SDK/nrf)     # the PMIC, the light, the fuel gauge (NRF.md)

target_include_directories(app PRIVATE ${HERE}/src ${HERE}/../drivers ${HERE}/../unit ${TIROS} ${SDK} ${SDK_BOOT} ${SDK_NRF})
target_sources(app PRIVATE
  src/main.c src/boot.c src/power.c src/magnet.c src/bus_zephyr.c src/radio_zephyr.c src/gnss.c src/store.c src/files.c src/crypto.c src/smp_radio.c
  ../drivers/lsm6dsv320x.c ../drivers/bmp585.c ../drivers/mmc5983ma.c ../drivers/sht45.c ../drivers/ubx.c ../drivers/sx1262.c
  ../unit/unit.c ../unit/timeline.c ../unit/bootrun.c
  ${TIROS}/frames.c ${TIROS}/seal.c ${TIROS}/settings.c ${TIROS}/pieces.c ${TIROS}/smpfrag.c ${TIROS}/crc32.c ${TIROS}/bootnames.c
  ${TIROS}/listen.c ${TIROS}/hamilton.c ${TIROS}/airtime.c ${TIROS}/lastfix.c ${TIROS}/recfile.c ${TIROS}/record.c
  ${SDK}/muf.c ${SDK_BOOT}/bootlog.c ${SDK_NRF}/pmic.c ${SDK_NRF}/light.c ${SDK_NRF}/gauge.c)
# the fuel gauge's cell model, battery_model.inc: the SDK sample's, until the cell's own is made
target_include_directories(app PRIVATE ${ZEPHYR_NRF_MODULE_DIR}/samples/pmic/native/npm13xx_fuel_gauge/src)
